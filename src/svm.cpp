// SVM (margem suave) parametrizável sobre os CSVs de folhas.
// Treino por SMO (par que mais viola as condições KKT), multiclasse um-contra-um.
// Usa apenas a biblioteca padrão (C++17).
//
// Compilar: g++ -std=c++17 -O2 -o svm src/svm.cpp
// Ajuda:    ./svm --ajuda

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

enum class Kernel { Linear, RBF };

struct Parametros {
    Kernel kernel = Kernel::RBF;
    double C = 1.0;     // penalidade dos erros de margem
    double gamma = 0.0; // RBF; 0 = 1 / número de atributos
    double tolerancia = 1e-3;
    int max_iteracoes = 100000;
};

struct Amostra {
    vector<double> atributos;
    int classe;
    string imagem;
};

double kernel(const vector<double>& a, const vector<double>& b, const Parametros& p) {
    double soma = 0.0;
    for (size_t d = 0; d < a.size(); d++) {
        soma += (p.kernel == Kernel::Linear) ? a[d] * b[d] : (a[d] - b[d]) * (a[d] - b[d]);
    }
    return (p.kernel == Kernel::Linear) ? soma : exp(-p.gamma * soma);
}

struct SVMBinario {
    vector<vector<double>> vetores; // vetores de suporte
    vector<double> coeficientes;    // alfa_i * y_i
    double b = 0.0;

    // y[i] deve valer +1 ou -1
    void treinar(const vector<vector<double>>& X, const vector<int>& y, const Parametros& p) {
        const size_t n = X.size();
        vector<vector<double>> K(n, vector<double>(n));
        for (size_t i = 0; i < n; i++) {
            for (size_t j = 0; j < n; j++) K[i][j] = kernel(X[i], X[j], p);
        }

        // Minimiza 1/2 a'Qa - soma(a), com 0 <= a <= C e soma(a*y) = 0
        vector<double> alfa(n, 0.0);
        vector<double> gradiente(n, -1.0);

        for (int iteracao = 0;; iteracao++) {
            double maior = -numeric_limits<double>::infinity();
            double menor = numeric_limits<double>::infinity();
            size_t i = 0, j = 0;
            for (size_t t = 0; t < n; t++) {
                const double v = -y[t] * gradiente[t];
                const bool pode_subir = (y[t] > 0) ? alfa[t] < p.C : alfa[t] > 0;
                const bool pode_descer = (y[t] > 0) ? alfa[t] > 0 : alfa[t] < p.C;
                if (pode_subir && v > maior) { maior = v; i = t; }
                if (pode_descer && v < menor) { menor = v; j = t; }
            }
            b = (maior + menor) / 2.0;
            if (maior - menor < p.tolerancia) break;
            if (iteracao >= p.max_iteracoes) {
                cerr << "Aviso: SMO atingiu o limite de iteracoes\n";
                break;
            }

            // Passo ótimo no par (i, j), limitado à caixa [0, C]
            const double curvatura = max(K[i][i] + K[j][j] - 2.0 * K[i][j], 1e-12);
            double passo = (maior - menor) / curvatura;
            passo = min(passo, (y[i] > 0) ? p.C - alfa[i] : alfa[i]);
            passo = min(passo, (y[j] > 0) ? alfa[j] : p.C - alfa[j]);

            alfa[i] += y[i] * passo;
            alfa[j] -= y[j] * passo;
            for (size_t t = 0; t < n; t++) {
                gradiente[t] += y[t] * passo * (K[t][i] - K[t][j]);
            }
        }

        vetores.clear();
        coeficientes.clear();
        for (size_t t = 0; t < n; t++) {
            if (alfa[t] > 1e-12) {
                vetores.push_back(X[t]);
                coeficientes.push_back(alfa[t] * y[t]);
            }
        }
    }

    double decidir(const vector<double>& x, const Parametros& p) const {
        double soma = b;
        for (size_t i = 0; i < vetores.size(); i++) {
            soma += coeficientes[i] * kernel(vetores[i], x, p);
        }
        return soma;
    }
};

class SVM {
public:
    explicit SVM(const Parametros& parametros) : params(parametros) {
        if (!(params.C > 0)) throw invalid_argument("C deve ser > 0");
        if (!(params.gamma >= 0)) throw invalid_argument("gamma deve ser >= 0");
    }

    void treinar(const vector<Amostra>& amostras) {
        if (amostras.empty()) throw invalid_argument("conjunto de treino vazio");
        const size_t dim = amostras[0].atributos.size();
        if (params.gamma == 0.0) params.gamma = 1.0 / dim;

        // Padronização (z-score) calculada somente com o treino
        media.assign(dim, 0.0);
        desvio.assign(dim, 0.0);
        for (const Amostra& a : amostras) {
            for (size_t d = 0; d < dim; d++) media[d] += a.atributos[d] / amostras.size();
        }
        for (const Amostra& a : amostras) {
            for (size_t d = 0; d < dim; d++) {
                desvio[d] += pow(a.atributos[d] - media[d], 2) / amostras.size();
            }
        }
        for (double& s : desvio) s = (s > 0) ? sqrt(s) : 1.0;

        map<int, vector<vector<double>>> por_classe;
        for (const Amostra& a : amostras) por_classe[a.classe].push_back(padronizar(a.atributos));

        classes.clear();
        for (const auto& par : por_classe) classes.push_back(par.first);

        // Um classificador para cada par de classes
        modelos.clear();
        for (size_t i = 0; i < classes.size(); i++) {
            for (size_t j = i + 1; j < classes.size(); j++) {
                vector<vector<double>> X = por_classe[classes[i]];
                vector<int> y(X.size(), 1);
                for (const auto& x : por_classe[classes[j]]) {
                    X.push_back(x);
                    y.push_back(-1);
                }
                SVMBinario modelo;
                modelo.treinar(X, y, params);
                modelos.push_back(modelo);
            }
        }
    }

    int prever(const vector<double>& atributos) const {
        if (classes.empty()) throw logic_error("chame treinar() antes de prever()");
        if (atributos.size() != media.size()) {
            throw invalid_argument("numero de atributos diferente do treino");
        }
        const vector<double> x = padronizar(atributos);

        // Votação; empate decidido pela soma das margens
        vector<int> votos(classes.size(), 0);
        vector<double> margem(classes.size(), 0.0);
        size_t m = 0;
        for (size_t i = 0; i < classes.size(); i++) {
            for (size_t j = i + 1; j < classes.size(); j++, m++) {
                const double f = modelos[m].decidir(x, params);
                votos[f >= 0 ? i : j]++;
                margem[i] += f;
                margem[j] -= f;
            }
        }

        size_t melhor = 0;
        for (size_t c = 1; c < classes.size(); c++) {
            if (votos[c] > votos[melhor] ||
                (votos[c] == votos[melhor] && margem[c] > margem[melhor])) {
                melhor = c;
            }
        }
        return classes[melhor];
    }

private:
    vector<double> padronizar(const vector<double>& atributos) const {
        vector<double> saida(atributos.size());
        for (size_t d = 0; d < atributos.size(); d++) {
            saida[d] = (atributos[d] - media[d]) / desvio[d];
        }
        return saida;
    }

    Parametros params;
    vector<double> media, desvio;
    vector<int> classes;
    vector<SVMBinario> modelos;
};

struct Opcoes {
    Parametros svm;
    string csv = "analise_folhas_descritores.csv";
    vector<string> atributos = {"area",     "razao_aspecto", "media_b",  "media_g",
                                "media_r",  "desvio_b",      "desvio_g", "desvio_r"};
    bool por_imagem = false; // deixa uma imagem inteira de fora
    bool grade = false;
    vector<double> consulta;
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

// Ruído (id 0) é ignorado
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

    const size_t col_imagem = coluna("imagem");
    const size_t col_id = coluna("id_especie");
    const size_t col_nome = coluna("nome_especie");
    vector<size_t> cols;
    for (const string& nome : op.atributos) cols.push_back(coluna(nome));

    vector<Amostra> amostras;
    while (getline(in, linha)) {
        if (linha.empty() || linha == "\r") continue;
        const vector<string> campos = separar(linha);
        if (campos.size() != cabecalho.size()) throw runtime_error("linha mal formada: " + linha);

        Amostra a;
        a.classe = static_cast<int>(para_numero(campos[col_id]));
        if (a.classe == 0) continue;
        a.imagem = campos[col_imagem];
        for (size_t c : cols) a.atributos.push_back(para_numero(campos[c]));
        nomes[a.classe] = campos[col_nome];
        amostras.push_back(a);
    }
    return amostras;
}

// Validação cruzada deixando de fora uma folha, ou todas as folhas de uma imagem
vector<int> validar(const vector<Amostra>& amostras, const Parametros& params, bool por_imagem) {
    map<string, vector<size_t>> grupos;
    for (size_t i = 0; i < amostras.size(); i++) {
        grupos[por_imagem ? amostras[i].imagem : to_string(i)].push_back(i);
    }

    vector<int> previstas(amostras.size());
    for (const auto& [chave, teste] : grupos) {
        const set<size_t> fora(teste.begin(), teste.end());
        vector<Amostra> treino;
        for (size_t i = 0; i < amostras.size(); i++) {
            if (!fora.count(i)) treino.push_back(amostras[i]);
        }
        SVM svm(params);
        svm.treinar(treino);
        for (size_t i : teste) previstas[i] = svm.prever(amostras[i].atributos);
    }
    return previstas;
}

double acuracia(const vector<Amostra>& amostras, const vector<int>& previstas) {
    int acertos = 0;
    for (size_t i = 0; i < amostras.size(); i++) acertos += amostras[i].classe == previstas[i];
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

    cout << "Acuracia: " << acuracia(amostras, previstas) << "%\n\n";
    cout << "Matriz de confusao (linha = real, coluna = prevista, pelo id):\n";
    cout << left << setw(16) << "" << right;
    for (const auto& par : nomes) cout << setw(5) << par.first;
    cout << "   acerto\n";
    for (const auto& [real, nome] : nomes) {
        cout << left << setw(16) << (to_string(real) + " " + nome) << right;
        for (const auto& par : nomes) cout << setw(5) << confusao[real][par.first];
        cout << setw(8) << 100.0 * confusao[real][real] / total[real] << "%\n";
    }
}

void ajuda() {
    cout << "Uso: svm [opcoes]\n"
            "  --csv ARQ          padrao: analise_folhas_descritores.csv\n"
            "  --atributos A,B    padrao: area, razao de aspecto, media e desvio da cor\n"
            "  --kernel K         rbf | linear (padrao: rbf)\n"
            "  --c V              penalidade C > 0 (padrao: 1)\n"
            "  --gamma V          gamma do RBF (padrao: 1 / numero de atributos)\n"
            "  --validacao T      folha | imagem (padrao: folha)\n"
            "  --grade            compara combinacoes de C e gamma\n"
            "  --prever V1,V2     classifica um vetor (um valor por atributo)\n";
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
        else if (arg == "--atributos") {
            op.atributos = separar(valor());
            if (op.atributos.empty()) throw invalid_argument("lista de atributos vazia");
        } else if (arg == "--kernel") {
            const string v = valor();
            if (v == "rbf") op.svm.kernel = Kernel::RBF;
            else if (v == "linear") op.svm.kernel = Kernel::Linear;
            else throw invalid_argument("kernel desconhecido: " + v);
        } else if (arg == "--c") op.svm.C = para_numero(valor());
        else if (arg == "--gamma") op.svm.gamma = para_numero(valor());
        else if (arg == "--validacao") {
            const string v = valor();
            if (v != "folha" && v != "imagem") throw invalid_argument("validacao desconhecida: " + v);
            op.por_imagem = v == "imagem";
        } else if (arg == "--grade") op.grade = true;
        else if (arg == "--prever") {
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
        if (nomes.size() < 2) throw runtime_error("sao necessarias ao menos 2 classes");

        SVM svm(op.svm); // Também valida C e gamma
        cout << "Amostras: " << amostras.size() << " | Classes: " << nomes.size() << "\n";
        cout << fixed << setprecision(2);

        if (!op.consulta.empty()) {
            svm.treinar(amostras);
            const int classe = svm.prever(op.consulta);
            cout << "Classe prevista: " << classe << " (" << nomes.at(classe) << ")\n";
        } else if (op.grade) {
            const bool linear = op.svm.kernel == Kernel::Linear;
            const vector<double> gammas =
                linear ? vector<double>{0.0} : vector<double>{0.01, 0.03, 0.1, 0.3, 1.0};
            cout << "       C   gamma   acuracia\n";
            Parametros p = op.svm;
            for (double C : {0.1, 1.0, 10.0, 100.0}) {
                for (double gamma : gammas) {
                    p.C = C;
                    p.gamma = gamma;
                    cout << setw(8) << C << setw(8);
                    if (linear) cout << "-";
                    else cout << gamma;
                    cout << setw(10) << acuracia(amostras, validar(amostras, p, op.por_imagem))
                         << "%\n";
                }
            }
        } else {
            relatorio(amostras, validar(amostras, op.svm, op.por_imagem), nomes);
        }
    } catch (const exception& e) {
        cerr << "Erro: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
