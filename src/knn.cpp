// K-Nearest Neighbors sobre o CSV de folhas, avaliado por leave-one-out.
//
// Compilar: g++ -std=c++17 -O2 -o knn src/knn.cpp
// Uso:      ./knn [--imagem] [csv] [atributo...]
// --imagem deixa uma foto inteira de fora (padrão: uma folha).
// A matriz de confusão é salva em matriz_confusao_knn.csv
// Sem argumentos usa analise_folhas_descritores.csv e o menor conjunto de
// descritores que acertou todas as folhas: pixels_borda, media_r e hu1 a hu7

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

// Parâmetros fixos (parametrosKNN.md): StandardScaler + KNeighborsClassifier
// com n_neighbors=4, weights='distance', metric='minkowski', p=2
constexpr size_t K = 4;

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
void normalizar(vector<Amostra>& treino, Amostra& teste) {
    for (size_t d = 0; d < teste.atributos.size(); d++) {
        double media = 0.0, variancia = 0.0;
        for (const Amostra& a : treino) media += a.atributos[d];
        media /= treino.size();
        for (const Amostra& a : treino) variancia += pow(a.atributos[d] - media, 2);

        double desvio = sqrt(variancia / treino.size());
        if (desvio == 0.0) desvio = 1.0;

        for (Amostra& a : treino) a.atributos[d] = (a.atributos[d] - media) / desvio;
        teste.atributos[d] = (teste.atributos[d] - media) / desvio;
    }
}

// Voto dos K vizinhos mais próximos, ponderado por 1/distância euclidiana
int prever(const vector<Amostra>& treino, const Amostra& teste) {
    vector<pair<double, int>> vizinhos; // (distancia, classe)
    for (const Amostra& a : treino) {
        double soma = 0.0;
        for (size_t d = 0; d < a.atributos.size(); d++) {
            soma += pow(a.atributos[d] - teste.atributos[d], 2);
        }
        vizinhos.push_back({sqrt(soma), a.classe});
    }
    sort(vizinhos.begin(), vizinhos.end());

    // Havendo distância zero, apenas as correspondências exatas votam
    const bool ha_exata = vizinhos[0].first == 0.0;
    map<int, double> votos;
    for (size_t i = 0; i < min(K, vizinhos.size()); i++) {
        const auto [dist, classe] = vizinhos[i];
        votos[classe] += ha_exata ? (dist == 0.0) : 1.0 / dist;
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
            vector<Amostra> treino;
            for (size_t j = 0; j < amostras.size(); j++) {
                const bool fora = por_imagem ? amostras[j].imagem == amostras[i].imagem : j == i;
                if (!fora) treino.push_back(amostras[j]);
            }
            if (treino.empty()) throw runtime_error("treino vazio");
            Amostra teste = amostras[i];
            normalizar(treino, teste);

            const int prevista = prever(treino, teste);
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
