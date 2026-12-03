// K-Nearest Neighbors parametrizável sobre o CSV gerado por catalogar.cpp.
// Usa apenas a biblioteca padrão (C++17).
//
// Compilar: g++ -std=c++17 -O2 -o knn src/knn.cpp
// Ajuda:    ./knn --ajuda

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

enum class Pesos { Uniforme, Distancia };
enum class Normalizacao { Nenhuma, MinMax, ZScore };

struct Parametros {
    int k = 5;
    double p = 2.0; // Ordem de Minkowski: 1 = Manhattan, 2 = Euclidiana
    Pesos pesos = Pesos::Uniforme;
    Normalizacao normalizacao = Normalizacao::Nenhuma;
};

struct Amostra {
    vector<double> atributos;
    int classe;
};

class KNN {
public:
    explicit KNN(const Parametros& parametros) : params(parametros) {
        if (params.k < 1) throw invalid_argument("k deve ser >= 1");
        if (!(params.p >= 1.0)) throw invalid_argument("p deve ser >= 1");
    }

    // "Treinar" no KNN é guardar as amostras e calcular a escala dos atributos
    void treinar(const vector<Amostra>& amostras) {
        if (amostras.empty()) throw invalid_argument("conjunto de treino vazio");

        const size_t dim = amostras[0].atributos.size();
        deslocamento.assign(dim, 0.0);
        escala.assign(dim, 1.0);

        for (size_t d = 0; d < dim; d++) {
            if (params.normalizacao == Normalizacao::MinMax) {
                double minimo = amostras[0].atributos[d];
                double maximo = minimo;
                for (const Amostra& a : amostras) {
                    minimo = min(minimo, a.atributos[d]);
                    maximo = max(maximo, a.atributos[d]);
                }
                deslocamento[d] = minimo;
                escala[d] = maximo - minimo;
            } else if (params.normalizacao == Normalizacao::ZScore) {
                double media = 0.0;
                for (const Amostra& a : amostras) media += a.atributos[d];
                media /= amostras.size();

                double variancia = 0.0;
                for (const Amostra& a : amostras) variancia += pow(a.atributos[d] - media, 2);
                variancia /= amostras.size();

                deslocamento[d] = media;
                escala[d] = sqrt(variancia);
            }
            if (escala[d] == 0.0) escala[d] = 1.0; // Atributo constante
        }

        treino = amostras;
        for (Amostra& a : treino) a.atributos = normalizar(a.atributos);
    }

    int prever(const vector<double>& atributos) const {
        if (treino.empty()) throw logic_error("chame treinar() antes de prever()");
        if (atributos.size() != deslocamento.size()) {
            throw invalid_argument("numero de atributos diferente do treino");
        }

        const vector<double> consulta = normalizar(atributos);

        vector<pair<double, int>> vizinhos; // (distancia, classe)
        vizinhos.reserve(treino.size());
        for (const Amostra& a : treino) {
            vizinhos.push_back({distancia(consulta, a.atributos), a.classe});
        }

        const size_t k = min(static_cast<size_t>(params.k), vizinhos.size());
        sort(vizinhos.begin(), vizinhos.end());

        // Vizinhos empatados com o k-ésimo também votam, para o resultado
        // não depender da ordem das amostras
        size_t n = k;
        while (n < vizinhos.size() && vizinhos[n].first == vizinhos[k - 1].first) n++;

        // Com peso por distância, correspondências exatas decidem sozinhas
        const bool ha_exata = vizinhos[0].first == 0.0;

        map<int, pair<double, double>> votos; // classe -> (peso total, soma das distancias)
        for (size_t i = 0; i < n; i++) {
            const double dist = vizinhos[i].first;
            double peso = 1.0;
            if (params.pesos == Pesos::Distancia) {
                if (ha_exata) peso = (dist == 0.0) ? 1.0 : 0.0;
                else peso = 1.0 / dist;
            }
            votos[vizinhos[i].second].first += peso;
            votos[vizinhos[i].second].second += dist;
        }

        // Desempate: menor distância média; persistindo, menor id de classe
        int melhor_classe = -1;
        double melhor_peso = -1.0;
        double melhor_media = 0.0;
        for (const auto& [classe, voto] : votos) {
            int quantidade = 0;
            for (size_t i = 0; i < n; i++) {
                if (vizinhos[i].second == classe) quantidade++;
            }
            const double media = voto.second / quantidade;
            if (voto.first > melhor_peso ||
                (voto.first == melhor_peso && media < melhor_media)) {
                melhor_classe = classe;
                melhor_peso = voto.first;
                melhor_media = media;
            }
        }
        return melhor_classe;
    }

private:
    vector<double> normalizar(const vector<double>& atributos) const {
        vector<double> saida(atributos.size());
        for (size_t d = 0; d < atributos.size(); d++) {
            saida[d] = (atributos[d] - deslocamento[d]) / escala[d];
        }
        return saida;
    }

    double distancia(const vector<double>& a, const vector<double>& b) const {
        double soma = 0.0;
        for (size_t d = 0; d < a.size(); d++) {
            soma += pow(fabs(a[d] - b[d]), params.p);
        }
        return pow(soma, 1.0 / params.p);
    }

    Parametros params;
    vector<Amostra> treino;
    vector<double> deslocamento;
    vector<double> escala;
};

struct Opcoes {
    Parametros knn;
    string csv = "analise_folhas.csv";
    vector<string> atributos = {"pixels_borda"};
    bool incluir_ruido = false;
    int k_max = 0;            // > 0: avalia k = 1..k_max
    vector<double> consulta;  // Não vazia: classifica este vetor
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

double para_numero(const string& texto) {
    size_t lidos = 0;
    double valor = 0.0;
    try {
        valor = stod(texto, &lidos);
    } catch (const exception&) {
        lidos = 0;
    }
    if (lidos == 0 || lidos != texto.size()) {
        throw invalid_argument("valor numerico invalido: '" + texto + "'");
    }
    return valor;
}

int para_inteiro(const string& texto) {
    const double valor = para_numero(texto);
    if (valor != floor(valor) || fabs(valor) > 1e9) {
        throw invalid_argument("valor inteiro invalido: '" + texto + "'");
    }
    return static_cast<int>(valor);
}

vector<Amostra> carregar_csv(const Opcoes& op, map<int, string>& nomes) {
    ifstream in(op.csv);
    if (!in) throw runtime_error("nao foi possivel abrir " + op.csv);

    string linha;
    if (!getline(in, linha)) throw runtime_error("CSV vazio");

    const vector<string> cabecalho = separar(linha);
    auto coluna = [&](const string& nome) {
        auto it = find(cabecalho.begin(), cabecalho.end(), nome);
        if (it == cabecalho.end()) throw runtime_error("coluna inexistente no CSV: " + nome);
        return static_cast<size_t>(it - cabecalho.begin());
    };

    const size_t col_id = coluna("id_especie");
    const size_t col_nome = coluna("nome_especie");
    vector<size_t> cols;
    for (const string& nome : op.atributos) cols.push_back(coluna(nome));

    vector<Amostra> amostras;
    while (getline(in, linha)) {
        if (linha.empty() || linha == "\r") continue;
        const vector<string> campos = separar(linha);
        if (campos.size() != cabecalho.size()) {
            throw runtime_error("linha mal formada: " + linha);
        }

        Amostra a;
        a.classe = para_inteiro(campos[col_id]);
        if (a.classe == 0 && !op.incluir_ruido) continue;
        for (size_t c : cols) a.atributos.push_back(para_numero(campos[c]));

        nomes[a.classe] = campos[col_nome];
        amostras.push_back(a);
    }
    return amostras;
}

// Leave-one-out: classifica cada amostra usando todas as outras
vector<int> leave_one_out(const vector<Amostra>& amostras, const Parametros& params) {
    vector<int> previstas;
    for (size_t i = 0; i < amostras.size(); i++) {
        vector<Amostra> treino = amostras;
        treino.erase(treino.begin() + static_cast<ptrdiff_t>(i));

        KNN knn(params);
        knn.treinar(treino); // Normalização calculada sem a amostra testada
        previstas.push_back(knn.prever(amostras[i].atributos));
    }
    return previstas;
}

double acuracia(const vector<Amostra>& amostras, const vector<int>& previstas) {
    int acertos = 0;
    for (size_t i = 0; i < amostras.size(); i++) {
        if (amostras[i].classe == previstas[i]) acertos++;
    }
    return 100.0 * acertos / amostras.size();
}

void relatorio(const vector<Amostra>& amostras, const vector<int>& previstas,
               const map<int, string>& nomes) {
    map<int, map<int, int>> confusao; // [real][prevista]
    map<int, int> total;
    for (size_t i = 0; i < amostras.size(); i++) {
        confusao[amostras[i].classe][previstas[i]]++;
        total[amostras[i].classe]++;
    }

    int maior_classe = 0;
    for (const auto& [classe, n] : total) maior_classe = max(maior_classe, n);

    cout << fixed << setprecision(2);
    cout << "Acuracia (leave-one-out): " << acuracia(amostras, previstas) << "%\n";
    cout << "Linha de base (classe mais frequente): "
         << 100.0 * maior_classe / amostras.size() << "%\n\n";

    cout << "Matriz de confusao (linha = real, coluna = prevista, pelo id):\n";
    cout << left << setw(16) << "" << right;
    for (const auto& [classe, nome] : nomes) cout << setw(5) << classe;
    cout << "   acerto\n";

    for (const auto& [real, nome] : nomes) {
        cout << left << setw(16) << (to_string(real) + " " + nome) << right;
        for (const auto& [prevista, ignorado] : nomes) {
            cout << setw(5) << confusao[real][prevista];
        }
        cout << setw(8) << 100.0 * confusao[real][real] / total[real] << "%\n";
    }
}

void ajuda() {
    cout << "Uso: knn [opcoes]\n"
            "  --csv ARQ         CSV de entrada (padrao: analise_folhas.csv)\n"
            "  --k N             numero de vizinhos (padrao: 5)\n"
            "  --metrica M       euclidiana | manhattan (padrao: euclidiana)\n"
            "  --p P             ordem de Minkowski, P >= 1\n"
            "  --pesos W         uniforme | distancia (padrao: uniforme)\n"
            "  --normalizar T    nenhuma | minmax | zscore (padrao: nenhuma)\n"
            "  --atributos A,B   colunas do CSV (padrao: pixels_borda)\n"
            "  --incluir-ruido   trata o ruido (id 0) como mais uma classe\n"
            "  --varrer-k N      compara a acuracia para k de 1 a N\n"
            "  --prever V1,V2    classifica um vetor (um valor por atributo)\n";
}

Opcoes ler_argumentos(int argc, char** argv) {
    Opcoes op;
    for (int i = 1; i < argc; i++) {
        const string arg = argv[i];
        auto valor = [&]() -> string {
            if (i + 1 >= argc) throw invalid_argument("falta o valor de " + arg);
            return argv[++i];
        };

        if (arg == "--csv") op.csv = valor();
        else if (arg == "--k") op.knn.k = para_inteiro(valor());
        else if (arg == "--p") op.knn.p = para_numero(valor());
        else if (arg == "--metrica") {
            const string v = valor();
            if (v == "euclidiana") op.knn.p = 2.0;
            else if (v == "manhattan") op.knn.p = 1.0;
            else throw invalid_argument("metrica desconhecida: " + v);
        } else if (arg == "--pesos") {
            const string v = valor();
            if (v == "uniforme") op.knn.pesos = Pesos::Uniforme;
            else if (v == "distancia") op.knn.pesos = Pesos::Distancia;
            else throw invalid_argument("peso desconhecido: " + v);
        } else if (arg == "--normalizar") {
            const string v = valor();
            if (v == "nenhuma") op.knn.normalizacao = Normalizacao::Nenhuma;
            else if (v == "minmax") op.knn.normalizacao = Normalizacao::MinMax;
            else if (v == "zscore") op.knn.normalizacao = Normalizacao::ZScore;
            else throw invalid_argument("normalizacao desconhecida: " + v);
        } else if (arg == "--atributos") {
            op.atributos = separar(valor());
            if (op.atributos.empty()) throw invalid_argument("lista de atributos vazia");
        } else if (arg == "--incluir-ruido") op.incluir_ruido = true;
        else if (arg == "--varrer-k") {
            op.k_max = para_inteiro(valor());
            if (op.k_max < 1) throw invalid_argument("--varrer-k deve ser >= 1");
        } else if (arg == "--prever") {
            for (const string& v : separar(valor())) op.consulta.push_back(para_numero(v));
            if (op.consulta.empty()) throw invalid_argument("--prever sem valores");
        } else throw invalid_argument("opcao desconhecida: " + arg);
    }
    return op;
}

int main(int argc, char** argv) {
    try {
        for (int i = 1; i < argc; i++) {
            if (string(argv[i]) == "--ajuda") {
                ajuda();
                return 0;
            }
        }

        const Opcoes op = ler_argumentos(argc, argv);
        map<int, string> nomes;
        const vector<Amostra> amostras = carregar_csv(op, nomes);
        if (amostras.size() < 2) throw runtime_error("sao necessarias ao menos 2 amostras");

        KNN knn(op.knn); // Também valida k e p
        cout << "Amostras: " << amostras.size() << " | Classes: " << nomes.size() << "\n";

        if (!op.consulta.empty()) {
            knn.treinar(amostras);
            const int classe = knn.prever(op.consulta);
            cout << "Classe prevista: " << classe << " (" << nomes.at(classe) << ")\n";
        } else if (op.k_max > 0) {
            cout << fixed << setprecision(2) << "  k   acuracia (leave-one-out)\n";
            Parametros params = op.knn;
            for (params.k = 1; params.k <= op.k_max; params.k++) {
                cout << setw(3) << params.k << "   "
                     << acuracia(amostras, leave_one_out(amostras, params)) << "%\n";
            }
        } else {
            relatorio(amostras, leave_one_out(amostras, op.knn), nomes);
        }
    } catch (const exception& e) {
        cerr << "Erro: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
