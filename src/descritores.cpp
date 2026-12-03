// Calcula os descritores de cada folha já catalogada e grava um novo CSV:
// média do canal vermelho e os 7 momentos de Hu. O descritor pixels_borda já
// vem do CSV de entrada.
//
// Lê analise_folhas.csv (rótulos de catalogar.cpp), refaz o mesmo pipeline e
// grava analise_folhas_descritores.csv. O CSV original não é alterado.
// Executar a partir da raiz do projeto.

#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include "funcoes.h"
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/geometry.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/core/utils/logger.hpp>

using namespace std;

// Mesmos parâmetros de catalogar.cpp: se mudarem lá, mudar aqui
const int METODO_SUAVIZACAO = 1;
const int TAM_SUAVIZACAO = 7;
const int TAM_EE = 5;
const int TAM_EE_extracao_borda = 3;
const float KB = 0.43f;
const float KG = 0.68f;
const float KR = 0.68f;

const string CSV_ENTRADA = "analise_folhas.csv";
const string CSV_SAIDA = "analise_folhas_descritores.csv";

struct Descritores {
    double media_r;         // média do canal vermelho na folha
    double hu[7];           // momentos de Hu da região, em escala log
};

// Máscara (255 = folha) da região delimitada pelo contorno, no retângulo
// envolvente: inunda o lado de fora e o que sobra é a folha
cv::Mat preencherRegiao(const vector<cv::Point>& contorno, const cv::Rect& caixa) {
    // Margem de 1 pixel garante que o lado de fora seja conexo
    cv::Mat marca = cv::Mat::zeros(caixa.height + 2, caixa.width + 2, CV_8U);
    for (const cv::Point& p : contorno) marca.at<uchar>(p - caixa.tl() + cv::Point(1, 1)) = 1;
    cv::floodFill(marca, cv::Point(0, 0), 2, nullptr, cv::Scalar(), cv::Scalar(), 4);

    return marca(cv::Rect(1, 1, caixa.width, caixa.height)) != 2;
}

// A cor é lida da imagem original (sem suavização)
Descritores calcularDescritores(const cv::Mat& imagem, const vector<ponto>& contorno) {
    vector<cv::Point> pontos;
    for (const ponto& p : contorno) pontos.emplace_back(p.x, p.y);
    const cv::Rect caixa = cv::boundingRect(pontos);
    const cv::Mat regiao = preencherRegiao(pontos, caixa);

    Descritores d{};
    d.media_r = cv::mean(imagem(caixa), regiao)[2]; // ordem B, G, R

    // Momentos de Hu da região binária, gravados como -sinal(h) * log10(|h|)
    // por variarem em ordens de grandeza
    cv::HuMoments(cv::moments(regiao, true), d.hu);
    for (double& h : d.hu) {
        if (h != 0.0) h = -copysign(1.0, h) * log10(fabs(h));
    }
    return d;
}

int main() {
    cv::utils::logging::setLogLevel(cv::utils::logging::LOG_LEVEL_WARNING);

    ifstream in(CSV_ENTRADA);
    if (!in) {
        cerr << "Erro: nao foi possivel abrir " << CSV_ENTRADA << endl;
        return 1;
    }

    string cabecalho;
    getline(in, cabecalho);
    if (!cabecalho.empty() && cabecalho.back() == '\r') cabecalho.pop_back();

    // Agrupa as linhas por imagem para processar cada uma só uma vez
    map<string, vector<string>> linhas_por_imagem;
    string linha;
    while (getline(in, linha)) {
        if (!linha.empty() && linha.back() == '\r') linha.pop_back();
        if (linha.empty()) continue;
        linhas_por_imagem[linha.substr(0, linha.find(','))].push_back(linha);
    }

    ostringstream saida;
    saida << cabecalho << ",media_r,hu1,hu2,hu3,hu4,hu5,hu6,hu7\n";

    size_t total = 0;
    for (const auto& [nome, linhas] : linhas_por_imagem) {
        const cv::Mat img = cv::imread("imagens/" + nome);
        if (img.empty()) {
            cerr << "Erro ao abrir: imagens/" << nome << endl;
            return 1;
        }
        cout << "Processando " << nome << endl;

        const vector<int> corFundo = estimarCorhFundoBGR(img);
        const auto imagem = CV2vectorvector(img);
        const auto suavizada = suavizarBGR(imagem, METODO_SUAVIZACAO, TAM_SUAVIZACAO);
        const auto binaria = binarizarBGR(suavizada, corFundo, KB, KG, KR);
        const auto fechamento = erosao(dilatacao(binaria, TAM_EE), TAM_EE);
        auto bordas = subtrair(fechamento, erosao(fechamento, TAM_EE_extracao_borda));
        const vector<vector<ponto>> contornos = identificar_folhas(bordas);

        for (const string& registro : linhas) {
            // imagem,idx_folha,id_especie,nome_especie,pixels_borda,y_inicial,x_inicial
            vector<string> campos;
            stringstream ss(registro);
            string campo;
            while (getline(ss, campo, ',')) campos.push_back(campo);
            if (campos.size() != 7) {
                cerr << "Erro: linha mal formada: " << registro << endl;
                return 1;
            }

            // O rótulo só vale se o contorno for o mesmo que foi catalogado
            const size_t i = stoul(campos[1]) - 1;
            if (i >= contornos.size() || contornos[i].size() != stoul(campos[4]) ||
                contornos[i][0].y != stoi(campos[5]) || contornos[i][0].x != stoi(campos[6])) {
                cerr << "Erro: contorno diferente do catalogado: " << registro << endl;
                return 1;
            }

            const Descritores d = calcularDescritores(img, contornos[i]);
            saida << registro << ',' << d.media_r;
            for (double h : d.hu) saida << ',' << h;
            saida << '\n';
            total++;
        }
    }

    // Só grava depois de conferir todas as linhas
    ofstream out(CSV_SAIDA);
    out << saida.str();
    if (!out) {
        cerr << "Erro ao gravar " << CSV_SAIDA << endl;
        return 1;
    }
    cout << total << " registros gravados em " << CSV_SAIDA << endl;
    return 0;
}
