// Classificador de folhas (Parte 2): recebe uma imagem como parametro,
// executa o pipeline de catalogar.cpp / descritores.cpp e classifica cada folha
// com as funcoes de knn.cpp usando analise_folhas_descritores.csv como treino.
//
// Uso: Classificador <imagem> [--sem-janela] [--csv treino.csv]

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include "funcoes.h"
#include <opencv2/core.hpp>
#include <opencv2/core/utils/logger.hpp>
#include <opencv2/geometry.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/flann.hpp>

using namespace std;

// ======================== de catalogar.cpp / descritores.cpp ========================

// Mesmos parâmetros de catalogar.cpp: se mudarem lá, mudar aqui
const int METODO_SUAVIZACAO = 1;
const int TAM_SUAVIZACAO = 7;
const int TAM_EE = 5;
const int TAM_EE_extracao_borda = 3;
const float KB = 0.43f;
const float KG = 0.68f;
const float KR = 0.68f;
const size_t LIMIAR_MIN_PIXELS = 500;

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

// ==================================== de knn.cpp ====================================

// Parâmetros fixos (parametrosKNN.md): StandardScaler + KNeighborsClassifier
// com n_neighbors=4, weights='distance', metric='minkowski', p=2 (distancia euclidiana)
constexpr int K = 4;

struct Amostra {
    vector<double> atributos;
    int classe;
    string imagem;
};

vector<string> separar(const string& linha) {
    vector<string> campos;
    stringstream ss(linha);
    string campo;
    while (getline(ss, campo, ',')) {
        if (!campo.empty() && campo.back() == '\r') campo.pop_back();
        campos.push_back(campo);
    }
    return campos;
}

// Lê as colunas pedidas, ignorando o ruído (id 0)
vector<Amostra> carregar_csv(const string& arquivo, const vector<string>& atributos,
                             map<int, string>& nomes) {
    ifstream in(arquivo);
    string linha;
    if (!getline(in, linha)) throw runtime_error("nao foi possivel ler " + arquivo);

    const vector<string> cabecalho = separar(linha);
    auto coluna = [&](const string& nome) {
        const auto it = find(cabecalho.begin(), cabecalho.end(), nome);
        if (it == cabecalho.end()) throw runtime_error("coluna inexistente: " + nome);
        return it - cabecalho.begin();
    };

    const auto col_id = coluna("id_especie");
    const auto col_imagem = coluna("imagem");
    const auto col_nome = coluna("nome_especie");
    vector<Amostra> amostras;
    while (getline(in, linha)) {
        const vector<string> campos = separar(linha);
        if (campos.size() != cabecalho.size()) continue;

        Amostra a;
        a.classe = stoi(campos[col_id]);
        if (a.classe == 0) continue;
        a.imagem = campos[col_imagem];
        nomes[a.classe] = campos[col_nome];
        for (const string& nome : atributos) a.atributos.push_back(stod(campos[coluna(nome)]));
        amostras.push_back(a);
    }
    return amostras;
}

// Z-score com média e desvio calculados somente no treino
void normalizar(cv::Mat& treino, cv::Mat& teste) {
    for (int d = 0; d < treino.cols; d++) {
        cv::Scalar media, desvio;
        cv::meanStdDev(treino.col(d), media, desvio);
        const double s = desvio[0] == 0.0 ? 1.0 : desvio[0];

        treino.col(d).convertTo(treino.col(d), -1, 1.0 / s, -media[0] / s);
        teste.col(d).convertTo(teste.col(d), -1, 1.0 / s, -media[0] / s);
    }
}

// Voto dos K vizinhos mais próximos, ponderado por 1/distância euclidiana
// (busca exata via flann::LinearIndexParams, retorna distâncias L2 ao quadrado)
int prever(const cv::Mat& treino, const vector<int>& classes, const cv::Mat& teste) {
    cv::Mat amostras, consulta, indices, distancias; // distâncias ao quadrado
    treino.convertTo(amostras, CV_32F);
    teste.convertTo(consulta, CV_32F);

    cv::flann::Index idx(amostras, cv::flann::LinearIndexParams());
    const int k = min(K, amostras.rows);
    idx.knnSearch(consulta, indices, distancias, k);

    // Havendo distância zero, apenas as correspondências exatas votam
    const bool ha_exata = distancias.at<float>(0) == 0.0f;
    map<int, double> votos;
    for (int i = 0; i < k; i++) {
        const double dist = sqrt(distancias.at<float>(i));
        votos[classes[indices.at<int>(i)]] += ha_exata ? (dist == 0.0) : 1.0 / dist;
    }

    // Empate: vence o menor id de classe (como no scikit-learn)
    return max_element(votos.begin(), votos.end(), [](const auto& a, const auto& b) {
               return a.second < b.second;
           })->first;
}

// ======================================= main =======================================

int main(int argc, char** argv) {
    cv::utils::logging::setLogLevel(cv::utils::logging::LOG_LEVEL_WARNING);
    try {
        string caminho_imagem, arquivo = "analise_folhas_descritores.csv";
        bool janela = true;
        for (int i = 1; i < argc; i++) {
            const string arg = argv[i];
            if (arg == "--sem-janela") janela = false;
            else if (arg == "--csv" && i + 1 < argc) arquivo = argv[++i];
            else caminho_imagem = arg;
        }
        if (caminho_imagem.empty()) {
            cerr << "Uso: " << argv[0] << " <imagem> [--sem-janela] [--csv treino.csv]\n";
            return 1;
        }
        const cv::Mat img = cv::imread(caminho_imagem);
        if (img.empty()) throw runtime_error("nao foi possivel abrir a imagem: " + caminho_imagem);

        // --- Modelo (de knn.cpp): amostras do CSV de treino ---
        vector<string> atributos = {"pixels_borda", "media_r", "hu1", "hu2", "hu3",
                                    "hu4",          "hu5",     "hu6", "hu7"};
        map<int, string> nomes; // id -> nome da espécie
        const vector<Amostra> amostras = carregar_csv(arquivo, atributos, nomes);
        if (amostras.empty()) throw runtime_error("CSV de treino sem amostras");
        cv::Mat treino;
        vector<int> classes;
        for (const Amostra& a : amostras) {
            treino.push_back(cv::Mat(a.atributos).reshape(1, 1));
            classes.push_back(a.classe);
        }

        // --- Pipeline de descritores.cpp, aplicado à imagem recebida ---
        cout << "Processando " << caminho_imagem << endl;
        const vector<int> corFundo = estimarCorFundoBGR(img);
        const auto imagem = CV2vectorvector(img);
        const auto suavizada = suavizarBGR(imagem, METODO_SUAVIZACAO, TAM_SUAVIZACAO);
        const auto binaria = binarizarBGR(suavizada, corFundo, KB, KG, KR);
        const auto fechamento = erosao(dilatacao(binaria, TAM_EE), TAM_EE);
        auto bordas = subtrair(fechamento, erosao(fechamento, TAM_EE_extracao_borda));
        const vector<vector<ponto>> contornos = identificar_folhas(bordas);

        // --- Classificação de cada folha ---
        cv::Mat saida = img.clone();
        int n_folhas = 0;
        cout << "\nFolha | Pixels borda | Especie\n";
        for (size_t i = 0; i < contornos.size(); i++) {
            if (contornos[i].size() < LIMIAR_MIN_PIXELS) continue; // ruído (catalogar.cpp)
            n_folhas++;

            const Descritores d = calcularDescritores(img, contornos[i]);
            vector<double> valores = {static_cast<double>(contornos[i].size()), d.media_r};
            valores.insert(valores.end(), d.hu, d.hu + 7); // ordem de "atributos"

            // normalizar() altera o treino no lugar: usa uma cópia a cada folha
            cv::Mat treino_norm = treino.clone();
            cv::Mat atual = cv::Mat(valores, true).reshape(1, 1);
            normalizar(treino_norm, atual);
            const string nome = nomes.at(prever(treino_norm, classes, atual));

            cout << setw(5) << n_folhas << " | " << setw(12) << contornos[i].size() << " | " << nome << "\n";

            // Borda em vermelho (como catalogar.cpp) e nome da espécie na imagem
            for (const ponto& p : contornos[i]) saida.at<cv::Vec3b>(p.y, p.x) = cv::Vec3b(0, 0, 255);
            const cv::Point pos(contornos[i][0].x, max(contornos[i][0].y - 15, 40));
            cv::putText(saida, nome, pos, cv::FONT_HERSHEY_SIMPLEX, 1.8, cv::Scalar(255, 255, 255), 8);
            cv::putText(saida, nome, pos, cv::FONT_HERSHEY_SIMPLEX, 1.8, cv::Scalar(0, 0, 0), 3);
        }
        cout << "\nTotal de folhas: " << n_folhas << endl;

        filesystem::create_directories("output");
        cv::imwrite("output/classificacao.bmp", saida);
        cout << "Imagem salva em output/classificacao.bmp" << endl;

        if (janela) {
            cv::namedWindow("Classificacao", cv::WINDOW_NORMAL | cv::WINDOW_KEEPRATIO);
            cv::resizeWindow("Classificacao", 1200, 850);
            cv::imshow("Classificacao", saida);
            cout << "Pressione qualquer tecla na janela para encerrar." << endl;
            cv::waitKey(0);
            cv::destroyAllWindows();
        }
    } catch (const exception& e) {
        cerr << "Erro: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
