// Árvore de decisão (CART, impureza de Gini) e Bagging sobre os CSVs de folhas.
// Usa apenas a biblioteca padrão (C++17).
//
// Compilar: g++ -std=c++17 -O2 -o arvore src/arvore.cpp
// Ajuda:    ./arvore --ajuda

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace std;

struct Parametros {
    int profundidade_max = 0; // 0 = sem limite
    int min_folha = 1;        // mínimo de amostras em cada nó folha
    int arvores = 0;          // 0 = uma única árvore; > 0 = Bagging
    unsigned semente = 42;    // sorteios do Bagging
};

struct Amostra {
    vector<double> atributos;
    int classe;
    string imagem;
};

// Impureza de Gini de um conjunto descrito pela contagem de cada classe
double gini(const map<int, int>& contagem, size_t total) {
    double soma = 0.0;
    for (const auto& par : contagem) {
        const double f = static_cast<double>(par.second) / total;
        soma += f * f;
    }
    return 1.0 - soma;
}

class Arvore {
public:
    void treinar(const vector<Amostra>& amostras, const Parametros& params) {
        if (amostras.empty()) throw invalid_argument("conjunto de treino vazio");
        nos.clear();
        vector<const Amostra*> todas;
        for (const Amostra& a : amostras) todas.push_back(&a);
        construir(todas, params, 0);
    }

    // Aceita amostras repetidas (usado pelo Bagging)
    void treinar(const vector<const Amostra*>& amostras, const Parametros& params) {
        if (amostras.empty()) throw invalid_argument("conjunto de treino vazio");
        nos.clear();
        construir(amostras, params, 0);
    }

    int prever(const vector<double>& x) const {
        if (nos.empty()) throw logic_error("chame treinar() antes de prever()");
        int i = 0;
        while (nos[i].atributo >= 0) {
            i = (x[nos[i].atributo] <= nos[i].limiar) ? nos[i].esquerda : nos[i].direita;
        }
        return nos[i].classe;
    }

    // Mostra a árvore como regras legíveis
    void imprimir(const vector<string>& atributos, const map<int, string>& nomes,
                  int i = 0, int nivel = 0) const {
        const string recuo(2 * nivel, ' ');
        const No& no = nos[i];
        if (no.atributo < 0) {
            cout << recuo << "-> " << nomes.at(no.classe) << "\n";
            return;
        }
        cout << recuo << "se " << atributos[no.atributo] << " <= " << no.limiar << ":\n";
        imprimir(atributos, nomes, no.esquerda, nivel + 1);
        cout << recuo << "senao:\n";
        imprimir(atributos, nomes, no.direita, nivel + 1);
    }

private:
    struct No {
        int atributo = -1; // -1 indica nó folha
        double limiar = 0.0;
        int esquerda = -1;
        int direita = -1;
        int classe = 0;
    };

    // Devolve o índice do nó criado
    int construir(const vector<const Amostra*>& amostras, const Parametros& params,
                  int profundidade) {
        const size_t n = amostras.size();
        map<int, int> contagem;
        for (const Amostra* a : amostras) contagem[a->classe]++;

        // Classe majoritária; no empate, o menor id
        No no;
        int maior = 0;
        for (const auto& [classe, quantidade] : contagem) {
            if (quantidade > maior) {
                maior = quantidade;
                no.classe = classe;
            }
        }

        const int indice = static_cast<int>(nos.size());
        nos.push_back(no);

        const size_t minimo = static_cast<size_t>(params.min_folha);
        const bool no_limite =
            params.profundidade_max > 0 && profundidade >= params.profundidade_max;
        if (contagem.size() == 1 || no_limite || n < 2 * minimo) return indice;

        // Procura o par (atributo, limiar) com a menor impureza ponderada.
        // Cortes sem ganho imediato são aceitos, pois podem ajudar adiante.
        double melhor = 2.0;
        int melhor_atributo = -1;
        double melhor_limiar = 0.0;

        const size_t dim = amostras[0]->atributos.size();
        for (size_t d = 0; d < dim; d++) {
            vector<pair<double, int>> valores;
            for (const Amostra* a : amostras) valores.push_back({a->atributos[d], a->classe});
            sort(valores.begin(), valores.end());

            map<int, int> esquerda;
            map<int, int> direita = contagem;
            for (size_t i = 0; i + 1 < n; i++) {
                esquerda[valores[i].second]++;
                direita[valores[i].second]--;

                const size_t n_esq = i + 1;
                const size_t n_dir = n - n_esq;
                if (valores[i].first == valores[i + 1].first) continue;
                if (n_esq < minimo || n_dir < minimo) continue;

                const double impureza =
                    (n_esq * gini(esquerda, n_esq) + n_dir * gini(direita, n_dir)) / n;
                if (impureza < melhor - 1e-12) {
                    melhor = impureza;
                    melhor_atributo = static_cast<int>(d);
                    melhor_limiar = (valores[i].first + valores[i + 1].first) / 2.0;
                }
            }
        }
        if (melhor_atributo < 0) return indice; // Nenhum corte possível

        vector<const Amostra*> menores, maiores;
        for (const Amostra* a : amostras) {
            (a->atributos[melhor_atributo] <= melhor_limiar ? menores : maiores).push_back(a);
        }
        if (menores.empty() || maiores.empty()) return indice;

        // nos pode realocar durante a recursão: acessar sempre pelo índice
        const int filho_esq = construir(menores, params, profundidade + 1);
        const int filho_dir = construir(maiores, params, profundidade + 1);
        nos[indice].atributo = melhor_atributo;
        nos[indice].limiar = melhor_limiar;
        nos[indice].esquerda = filho_esq;
        nos[indice].direita = filho_dir;
        return indice;
    }

    vector<No> nos;
};

// Cada árvore treina com um sorteio com reposição; a classe sai por voto
class Bagging {
public:
    void treinar(const vector<Amostra>& amostras, const Parametros& params) {
        if (amostras.empty()) throw invalid_argument("conjunto de treino vazio");
        mt19937 gerador(params.semente);

        arvores.assign(params.arvores, Arvore());
        for (Arvore& arvore : arvores) {
            vector<const Amostra*> sorteio;
            for (size_t i = 0; i < amostras.size(); i++) {
                // O módulo mantém o mesmo sorteio em qualquer compilador
                sorteio.push_back(&amostras[gerador() % amostras.size()]);
            }
            arvore.treinar(sorteio, params);
        }
    }

    int prever(const vector<double>& x) const {
        map<int, int> votos;
        for (const Arvore& arvore : arvores) votos[arvore.prever(x)]++;

        int classe = 0, maior = 0;
        for (const auto& [c, v] : votos) {
            if (v > maior) {
                maior = v;
                classe = c;
            }
        }
        return classe;
    }

private:
    vector<Arvore> arvores;
};

struct Opcoes {
    Parametros modelo;
    string csv = "analise_folhas_descritores.csv";
    vector<string> atributos = {"area",     "razao_aspecto", "media_b",  "media_g",
                                "media_r",  "desvio_b",      "desvio_g", "desvio_r"};
    bool por_imagem = false; // deixa uma imagem inteira de fora
    bool mostrar = false;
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

int para_natural(const string& texto) {
    const double valor = para_numero(texto);
    if (!(valor >= 0 && valor <= 1e6) || valor != static_cast<int>(valor)) {
        throw invalid_argument("inteiro entre 0 e 1000000 esperado: '" + texto + "'");
    }
    return static_cast<int>(valor);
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
        a.classe = para_natural(campos[col_id]);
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

        if (params.arvores > 0) {
            Bagging modelo;
            modelo.treinar(treino, params);
            for (size_t i : teste) previstas[i] = modelo.prever(amostras[i].atributos);
        } else {
            Arvore modelo;
            modelo.treinar(treino, params);
            for (size_t i : teste) previstas[i] = modelo.prever(amostras[i].atributos);
        }
    }
    return previstas;
}

void relatorio(const vector<Amostra>& amostras, const vector<int>& previstas,
               const map<int, string>& nomes) {
    map<int, map<int, int>> confusao; // [real][prevista]
    map<int, int> total;
    int acertos = 0;
    for (size_t i = 0; i < amostras.size(); i++) {
        confusao[amostras[i].classe][previstas[i]]++;
        total[amostras[i].classe]++;
        acertos += amostras[i].classe == previstas[i];
    }

    cout << "Acuracia: " << 100.0 * acertos / amostras.size() << "%\n\n";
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
    cout << "Uso: arvore [opcoes]\n"
            "  --csv ARQ          padrao: analise_folhas_descritores.csv\n"
            "  --atributos A,B    padrao: area, razao de aspecto, media e desvio da cor\n"
            "  --bagging N        usa Bagging com N arvores (padrao: arvore unica)\n"
            "  --profundidade N   profundidade maxima; 0 = sem limite (padrao)\n"
            "  --min-folha N      minimo de amostras por no folha (padrao: 1)\n"
            "  --semente N        semente dos sorteios do Bagging (padrao: 42)\n"
            "  --validacao T      folha | imagem (padrao: folha)\n"
            "  --mostrar          imprime as regras da arvore treinada com tudo\n"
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
        } else if (arg == "--bagging") {
            op.modelo.arvores = para_natural(valor());
            if (op.modelo.arvores < 1) throw invalid_argument("--bagging deve ser >= 1");
        } else if (arg == "--profundidade") op.modelo.profundidade_max = para_natural(valor());
        else if (arg == "--min-folha") {
            op.modelo.min_folha = para_natural(valor());
            if (op.modelo.min_folha < 1) throw invalid_argument("--min-folha deve ser >= 1");
        } else if (arg == "--semente") op.modelo.semente = para_natural(valor());
        else if (arg == "--validacao") {
            const string v = valor();
            if (v != "folha" && v != "imagem") throw invalid_argument("validacao desconhecida: " + v);
            op.por_imagem = v == "imagem";
        } else if (arg == "--mostrar") op.mostrar = true;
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
        if (op.mostrar && op.modelo.arvores > 0) {
            throw invalid_argument("--mostrar vale apenas para a arvore unica");
        }
        map<int, string> nomes;
        const vector<Amostra> amostras = carregar_csv(op, nomes);
        if (nomes.size() < 2) throw runtime_error("sao necessarias ao menos 2 classes");

        cout << "Amostras: " << amostras.size() << " | Classes: " << nomes.size() << "\n";

        if (op.mostrar) {
            Arvore arvore;
            arvore.treinar(amostras, op.modelo);
            arvore.imprimir(op.atributos, nomes);
        } else if (!op.consulta.empty()) {
            if (op.consulta.size() != op.atributos.size()) {
                throw invalid_argument("numero de atributos diferente do treino");
            }
            int classe = 0;
            if (op.modelo.arvores > 0) {
                Bagging modelo;
                modelo.treinar(amostras, op.modelo);
                classe = modelo.prever(op.consulta);
            } else {
                Arvore modelo;
                modelo.treinar(amostras, op.modelo);
                classe = modelo.prever(op.consulta);
            }
            cout << "Classe prevista: " << classe << " (" << nomes.at(classe) << ")\n";
        } else {
            cout << fixed << setprecision(2);
            relatorio(amostras, validar(amostras, op.modelo, op.por_imagem), nomes);
        }
    } catch (const exception& e) {
        cerr << "Erro: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
