// K-Nearest Neighbors sobre o CSV de folhas, avaliado por leave-one-out.
//
// Compilar: g++ -std=c++17 -O2 -o knn src/knn.cpp
// Uso:      ./knn [k] [csv] [atributo...]
// Exemplo:  ./knn 5 analise_folhas_descritores.csv pixels_borda area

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

struct Amostra {
    vector<double> atributos;
    int classe;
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
vector<Amostra> carregar_csv(const string& arquivo, const vector<string>& atributos) {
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
    vector<Amostra> amostras;
    while (getline(in, linha)) {
        const vector<string> campos = separar(linha);
        if (campos.size() != cabecalho.size()) continue;

        Amostra a;
        a.classe = stoi(campos[col_id]);
        if (a.classe == 0) continue;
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

// Voto majoritário entre os k vizinhos mais próximos (distância euclidiana)
int prever(const vector<Amostra>& treino, const Amostra& teste, size_t k) {
    vector<pair<double, int>> vizinhos; // (distancia ao quadrado, classe)
    for (const Amostra& a : treino) {
        double soma = 0.0;
        for (size_t d = 0; d < a.atributos.size(); d++) {
            soma += pow(a.atributos[d] - teste.atributos[d], 2);
        }
        vizinhos.push_back({soma, a.classe});
    }
    sort(vizinhos.begin(), vizinhos.end());

    map<int, int> votos;
    for (size_t i = 0; i < min(k, vizinhos.size()); i++) votos[vizinhos[i].second]++;

    // Empate: vence a classe do vizinho mais próximo entre as empatadas
    int melhor = vizinhos[0].second;
    for (size_t i = 0; i < min(k, vizinhos.size()); i++) {
        if (votos[vizinhos[i].second] > votos[melhor]) melhor = vizinhos[i].second;
    }
    return melhor;
}

int main(int argc, char** argv) {
    try {
        const int k = argc > 1 ? stoi(argv[1]) : 5;
        if (k < 1) throw runtime_error("k deve ser >= 1");
        const string arquivo = argc > 2 ? argv[2] : "analise_folhas.csv";
        vector<string> atributos(argv + min(argc, 3), argv + argc);
        if (atributos.empty()) atributos = {"pixels_borda"};

        const vector<Amostra> amostras = carregar_csv(arquivo, atributos);
        if (amostras.size() < 2) throw runtime_error("sao necessarias ao menos 2 amostras");

        // Leave-one-out: cada amostra é classificada usando todas as outras
        map<int, map<int, int>> confusao; // [real][prevista]
        int acertos = 0;
        for (size_t i = 0; i < amostras.size(); i++) {
            vector<Amostra> treino = amostras;
            treino.erase(treino.begin() + i);
            Amostra teste = amostras[i];
            normalizar(treino, teste);

            const int prevista = prever(treino, teste, k);
            confusao[teste.classe][prevista]++;
            if (prevista == teste.classe) acertos++;
        }

        cout << fixed << setprecision(2) << "Acuracia: " << 100.0 * acertos / amostras.size()
             << "%\n\nMatriz de confusao (linha = real, coluna = prevista):\n    ";
        for (const auto& [classe, linha] : confusao) cout << setw(5) << classe;
        cout << "\n";
        for (auto& [real, linha] : confusao) {
            cout << setw(4) << real;
            for (const auto& [prevista, ignorado] : confusao) cout << setw(5) << linha[prevista];
            cout << "\n";
        }
    } catch (const exception& e) {
        cerr << "Erro: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
