// K-Nearest Neighbors sobre o CSV de folhas, avaliado por leave-one-out.
//
// Compilar: cmake -B build -G Ninja && cmake --build build --target Knn
// Uso:      ./knn [--imagem] [csv] [atributo...]
// --imagem deixa uma foto inteira de fora (padrão: uma folha).
// A matriz de confusão é salva em matriz_confusao_knn.csv
// Sem argumentos usa analise_folhas_descritores.csv e o menor conjunto de
// descritores que acertou todas as folhas: pixels_borda, media_r e hu1 a hu7

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include <opencv2/core.hpp>
#include <opencv2/ml.hpp>

using namespace std;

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
// (o KNearest da OpenCV não pondera pela distância, só encontra os vizinhos)
int prever(const cv::Mat& treino, const vector<int>& classes, const cv::Mat& teste) {
    cv::Mat amostras, respostas;
    treino.convertTo(amostras, CV_32F);
    cv::Mat(classes).convertTo(respostas, CV_32F);
    const auto knn = cv::ml::KNearest::create();
    knn->train(amostras, cv::ml::ROW_SAMPLE, respostas);

    cv::Mat consulta, resultado, vizinhos, distancias; // distâncias ao quadrado
    teste.convertTo(consulta, CV_32F);
    const int k = min(K, amostras.rows);
    knn->findNearest(consulta, k, resultado, vizinhos, distancias);

    // Havendo distância zero, apenas as correspondências exatas votam
    const bool ha_exata = distancias.at<float>(0) == 0.0f;
    map<int, double> votos;
    for (int i = 0; i < k; i++) {
        const double dist = sqrt(distancias.at<float>(i));
        votos[static_cast<int>(vizinhos.at<float>(i))] += ha_exata ? (dist == 0.0) : 1.0 / dist;
    }

    // Empate: vence o menor id de classe (como no scikit-learn)
    return max_element(votos.begin(), votos.end(), [](const auto& a, const auto& b) {
               return a.second < b.second;
           })->first;
}

int main(int argc, char** argv) {
    try {
        const bool por_imagem = argc > 1 && string(argv[1]) == "--imagem";
        if (por_imagem) {
            argv++;
            argc--;
        }
        const string arquivo = argc > 1 ? argv[1] : "analise_folhas_descritores.csv";
        vector<string> atributos(argv + min(argc, 2), argv + argc);
        if (atributos.empty()) {
            atributos = {"pixels_borda", "media_r", "hu1", "hu2", "hu3",
                         "hu4",          "hu5",     "hu6", "hu7"};
        }

        map<int, string> nomes; // id -> nome da espécie
        const vector<Amostra> amostras = carregar_csv(arquivo, atributos, nomes);
        if (amostras.size() < 2) throw runtime_error("sao necessarias ao menos 2 amostras");

        // Cada folha é classificada sem ela mesma (ou sem toda a sua imagem) no treino
        map<int, map<int, int>> confusao; // [real][prevista]
        int acertos = 0;
        for (size_t i = 0; i < amostras.size(); i++) {
            cv::Mat treino;
            vector<int> classes;
            for (size_t j = 0; j < amostras.size(); j++) {
                const bool fora = por_imagem ? amostras[j].imagem == amostras[i].imagem : j == i;
                if (fora) continue;
                treino.push_back(cv::Mat(amostras[j].atributos).reshape(1, 1));
                classes.push_back(amostras[j].classe);
            }
            if (treino.empty()) throw runtime_error("treino vazio");
            const Amostra& teste = amostras[i];
            cv::Mat atual = cv::Mat(teste.atributos, true).reshape(1, 1);
            normalizar(treino, atual);

            const int prevista = prever(treino, classes, atual);
            confusao[teste.classe][prevista]++;
            if (prevista == teste.classe) acertos++;
        }

        cout << fixed << setprecision(2) << "Acuracia: " << 100.0 * acertos / amostras.size()
             << "%\n\nMatriz de confusao (linha = real, coluna = prevista):\n" << setw(14) << "";
        for (const auto& [classe, linha] : confusao) cout << setw(14) << nomes[classe];
        cout << "\n";
        for (auto& [real, linha] : confusao) {
            cout << setw(14) << nomes[real];
            for (const auto& [prevista, ignorado] : confusao) cout << setw(14) << linha[prevista];
            cout << "\n";
        }

        ofstream out("matriz_confusao_knn.csv");
        out << "real/prevista";
        for (const auto& [classe, linha] : confusao) out << ',' << nomes[classe];
        out << '\n';
        for (auto& [real, linha] : confusao) {
            out << nomes[real];
            for (const auto& [prevista, ignorado] : confusao) out << ',' << linha[prevista];
            out << '\n';
        }
        if (!out) throw runtime_error("nao foi possivel salvar a matriz");
    } catch (const exception& e) {
        cerr << "Erro: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
