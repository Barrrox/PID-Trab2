// Calcula descritores de cada folha já catalogada e grava um novo CSV:
// área, razão de aspecto, média e desvio padrão da cor (B, G, R) e textura
// (contraste, homogeneidade e energia da GLCM) circularidade da borda e os 7 momentos de Hu.
//
// Lê analise_folhas.csv (rótulos de catalogar.cpp), refaz o mesmo pipeline e
// grava analise_folhas_descritores.csv. O CSV original não é alterado.
// Executar a partir da raiz do projeto.

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include "funcoes.h"
#include <opencv2/core.hpp>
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
const int NIVEIS_GLCM = 16;

const string CSV_ENTRADA = "analise_folhas.csv";
const string CSV_SAIDA = "analise_folhas_descritores.csv";

struct Descritores {
    size_t area;            // pixels dentro da fronteira, incluindo ela
    double razao_aspecto;   // eixo maior / eixo menor (>= 1)
    double media[3];        // B, G, R
    double desvio[3];       // B, G, R (populacional)
    double contraste;       // textura (GLCM)
    double homogeneidade;
    double energia;
    double circularidade;   // 4*pi*area / perimetro^2
    double hu[7];           // momentos de Hu da região, em escala log
};

// Preenche a região delimitada pelo contorno: inunda o lado de fora a partir
// da borda do retângulo envolvente (4-vizinhos); o que sobra é a folha.
vector<ponto> preencherRegiao(const vector<ponto>& contorno) {
    int y_min = contorno[0].y, y_max = contorno[0].y;
    int x_min = contorno[0].x, x_max = contorno[0].x;
    for (const ponto& p : contorno) {
        y_min = min(y_min, p.y);
        y_max = max(y_max, p.y);
        x_min = min(x_min, p.x);
        x_max = max(x_max, p.x);
    }

    // Margem de 1 pixel garante que o lado de fora seja conexo
    const int altura = y_max - y_min + 3;
    const int largura = x_max - x_min + 3;
    vector<vector<char>> marca(altura, vector<char>(largura, 0)); // 1 = contorno, 2 = fora
    for (const ponto& p : contorno) marca[p.y - y_min + 1][p.x - x_min + 1] = 1;

    vector<ponto> pilha = {{0, 0}};
    marca[0][0] = 2;
    const int dy[4] = {-1, 1, 0, 0};
    const int dx[4] = {0, 0, -1, 1};
    while (!pilha.empty()) {
        const ponto p = pilha.back();
        pilha.pop_back();
        for (int d = 0; d < 4; d++) {
            const int y = p.y + dy[d];
            const int x = p.x + dx[d];
            if (y < 0 || y >= altura || x < 0 || x >= largura || marca[y][x] != 0) continue;
            marca[y][x] = 2;
            pilha.push_back({y, x});
        }
    }

    vector<ponto> regiao;
    for (int y = 0; y < altura; y++) {
        for (int x = 0; x < largura; x++) {
            if (marca[y][x] != 2) regiao.push_back({y + y_min - 1, x + x_min - 1});
        }
    }
    return regiao;
}

// Comprimento / largura medidos nos eixos principais da região (momentos de
// 2ª ordem), para o valor não depender da rotação da folha
double razaoAspecto(const vector<ponto>& regiao) {
    double cy = 0.0, cx = 0.0;
    for (const ponto& p : regiao) {
        cy += p.y;
        cx += p.x;
    }
    cy /= regiao.size();
    cx /= regiao.size();

    double mxx = 0.0, myy = 0.0, mxy = 0.0;
    for (const ponto& p : regiao) {
        mxx += (p.x - cx) * (p.x - cx);
        myy += (p.y - cy) * (p.y - cy);
        mxy += (p.x - cx) * (p.y - cy);
    }

    const double angulo = 0.5 * atan2(2.0 * mxy, mxx - myy);
    const double c = cos(angulo);
    const double s = sin(angulo);

    // O centroide é a origem, então 0 está sempre dentro dos intervalos
    double u_min = 0.0, u_max = 0.0, v_min = 0.0, v_max = 0.0;
    for (const ponto& p : regiao) {
        const double u = (p.x - cx) * c + (p.y - cy) * s;
        const double v = -(p.x - cx) * s + (p.y - cy) * c;
        u_min = min(u_min, u);
        u_max = max(u_max, u);
        v_min = min(v_min, v);
        v_max = max(v_max, v);
    }

    const double lado_u = u_max - u_min + 1.0; // +1: largura do próprio pixel
    const double lado_v = v_max - v_min + 1.0;
    return max(lado_u, lado_v) / min(lado_u, lado_v);
}

// Matriz de coocorrência de tons de cinza, com vizinhos a 0°, 45°, 90° e 135°.
// Só contam os pares com os dois pixels dentro da folha. Cada descritor é a
// média das quatro direções.
void calcularTextura(const vector<vector<vector<int>>>& imagem, const vector<ponto>& regiao,
                     Descritores& d) {
    int y_min = regiao[0].y, y_max = regiao[0].y;
    int x_min = regiao[0].x, x_max = regiao[0].x;
    for (const ponto& p : regiao) {
        y_min = min(y_min, p.y);
        y_max = max(y_max, p.y);
        x_min = min(x_min, p.x);
        x_max = max(x_max, p.x);
    }

    // Tom quantizado de cada pixel da folha; -1 = fora. Margem de 1 pixel
    vector<vector<int>> tom(y_max - y_min + 3, vector<int>(x_max - x_min + 3, -1));
    for (const ponto& p : regiao) {
        const vector<int>& bgr = imagem[p.y][p.x];
        const int cinza = (114 * bgr[0] + 587 * bgr[1] + 299 * bgr[2]) / 1000;
        tom[p.y - y_min + 1][p.x - x_min + 1] = cinza * NIVEIS_GLCM / 256;
    }

    const int dy[4] = {0, -1, -1, -1};
    const int dx[4] = {1, 1, 0, -1};
    for (int direcao = 0; direcao < 4; direcao++) {
        vector<vector<double>> glcm(NIVEIS_GLCM, vector<double>(NIVEIS_GLCM, 0.0));
        double pares = 0.0;
        for (const ponto& p : regiao) {
            const int y = p.y - y_min + 1;
            const int x = p.x - x_min + 1;
            const int i = tom[y][x];
            const int j = tom[y + dy[direcao]][x + dx[direcao]];
            if (j < 0) continue;
            glcm[i][j]++; // matriz simétrica: conta o par nos dois sentidos
            glcm[j][i]++;
            pares += 2.0;
        }
        if (pares == 0.0) continue;

        for (int i = 0; i < NIVEIS_GLCM; i++) {
            for (int j = 0; j < NIVEIS_GLCM; j++) {
                const double prob = glcm[i][j] / pares;
                d.contraste += prob * (i - j) * (i - j) / 4.0;
                d.homogeneidade += prob / (1 + abs(i - j)) / 4.0;
                d.energia += prob * prob / 4.0;
            }
        }
    }
}

// Comprimento do contorno fechado: os pontos estão na ordem do seguidor de
// fronteiras, então basta somar a distância entre vizinhos (1 ou raiz de 2)
double perimetro(const vector<ponto>& contorno) {
    double total = 0.0;
    for (size_t i = 0; i < contorno.size(); i++) {
        const ponto& a = contorno[i];
        const ponto& b = contorno[(i + 1) % contorno.size()];
        total += hypot(a.y - b.y, a.x - b.x);
    }
    return total;
}

// Momentos invariantes de Hu (Gonzalez & Woods) da região preenchida,
// gravados como -sinal(h) * log10(|h|) por variarem em ordens de grandeza
void momentosHu(const vector<ponto>& regiao, double hu[7]) {
    double cy = 0.0, cx = 0.0;
    for (const ponto& p : regiao) {
        cy += p.y;
        cx += p.x;
    }
    cy /= regiao.size();
    cx /= regiao.size();

    double m[4][4] = {}; // momentos centrais mu[p][q]
    for (const ponto& ponto_atual : regiao) {
        const double x = ponto_atual.x - cx;
        const double y = ponto_atual.y - cy;
        double xp = 1.0;
        for (int p = 0; p <= 3; p++, xp *= x) {
            double yq = 1.0;
            for (int q = 0; p + q <= 3; q++, yq *= y) m[p][q] += xp * yq;
        }
    }
    // Normalização pela área: invariância à escala
    auto n = [&](int p, int q) { return m[p][q] / pow(m[0][0], 1.0 + (p + q) / 2.0); };
    const double n20 = n(2, 0), n02 = n(0, 2), n11 = n(1, 1);
    const double n30 = n(3, 0), n03 = n(0, 3), n21 = n(2, 1), n12 = n(1, 2);

    const double a = n30 + n12, b = n21 + n03;
    const double c = n30 - 3 * n12, d = 3 * n21 - n03;

    hu[0] = n20 + n02;
    hu[1] = (n20 - n02) * (n20 - n02) + 4 * n11 * n11;
    hu[2] = c * c + d * d;
    hu[3] = a * a + b * b;
    hu[4] = c * a * (a * a - 3 * b * b) + d * b * (3 * a * a - b * b);
    hu[5] = (n20 - n02) * (a * a - b * b) + 4 * n11 * a * b;
    hu[6] = d * a * (a * a - 3 * b * b) - c * b * (3 * a * a - b * b);

    for (int i = 0; i < 7; i++) {
        if (hu[i] != 0.0) hu[i] = -copysign(1.0, hu[i]) * log10(fabs(hu[i]));
    }
}

// A cor é lida da imagem original (sem suavização)
Descritores calcularDescritores(const vector<vector<vector<int>>>& imagem,
                                const vector<ponto>& contorno) {
    const vector<ponto> regiao = preencherRegiao(contorno);

    Descritores d{};
    d.area = regiao.size();
    d.razao_aspecto = razaoAspecto(regiao);

    for (int canal = 0; canal < 3; canal++) {
        double soma = 0.0, soma_quadrados = 0.0;
        for (const ponto& p : regiao) {
            const double valor = imagem[p.y][p.x][canal];
            soma += valor;
            soma_quadrados += valor * valor;
        }
        d.media[canal] = soma / regiao.size();
        const double variancia = soma_quadrados / regiao.size() - d.media[canal] * d.media[canal];
        d.desvio[canal] = sqrt(max(0.0, variancia));
    }
    calcularTextura(imagem, regiao, d);
    const double p = perimetro(contorno);
    d.circularidade = 4.0 * acos(-1.0) * d.area / (p * p);
    momentosHu(regiao, d.hu);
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
    saida << cabecalho
          << ",area,razao_aspecto,media_b,media_g,media_r,desvio_b,desvio_g,desvio_r"
          << ",contraste,homogeneidade,energia,circularidade,hu1,hu2,hu3,hu4,hu5,hu6,hu7\n";

    size_t total = 0;
    for (const auto& [nome, linhas] : linhas_por_imagem) {
        const cv::Mat img = cv::imread("imagens/" + nome);
        if (img.empty()) {
            cerr << "Erro ao abrir: imagens/" << nome << endl;
            return 1;
        }
        cout << "Processando " << nome << endl;

        const vector<int> corFundo = estimarCorFundoBGR(img);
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

            const Descritores d = calcularDescritores(imagem, contornos[i]);
            saida << registro << ',' << d.area << ',' << d.razao_aspecto;
            for (double m : d.media) saida << ',' << m;
            for (double s : d.desvio) saida << ',' << s;
            saida << ',' << d.contraste << ',' << d.homogeneidade << ',' << d.energia << ',' << d.circularidade;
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
