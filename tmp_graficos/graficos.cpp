// TEMPORARIO: gera 3 graficos de dispersao (um por par de descritores) a partir de
// analise_folhas_descritores.csv, colorindo cada folha pela especie (ruido ignorado).
// Uso: graficos [csv] [--mostrar]   Saida: graficos_pares/*.png
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/highgui.hpp>

using namespace std;

struct Folha {
    int especie;
    map<string, double> v;
};

static const map<int, pair<string, cv::Scalar>> ESPECIES = {  // cores em BGR
    {1, {"Folhado", cv::Scalar(180, 119, 31)}},
    {2, {"Araca", cv::Scalar(14, 127, 255)}},
    {3, {"Quaresmeira", cv::Scalar(44, 160, 44)}},
    {4, {"Pessegueiro", cv::Scalar(40, 39, 214)}},
    {5, {"Coleus", cv::Scalar(189, 103, 148)}},
    {6, {"Uva_do_mato", cv::Scalar(34, 189, 188)}},
};

static vector<string> dividir(const string& linha) {
    vector<string> c;
    stringstream ss(linha);
    string x;
    while (getline(ss, x, ',')) c.push_back(x);
    return c;
}

static vector<Folha> carregar(const string& arq) {
    ifstream in(arq);
    if (!in) throw runtime_error("nao abriu " + arq);
    string linha;
    getline(in, linha);
    if (!linha.empty() && linha.back() == '\r') linha.pop_back();
    const vector<string> cab = dividir(linha);
    vector<Folha> folhas;
    while (getline(in, linha)) {
        if (!linha.empty() && linha.back() == '\r') linha.pop_back();
        if (linha.empty()) continue;
        const vector<string> c = dividir(linha);
        if (c.size() != cab.size()) continue;
        Folha f{};
        for (size_t i = 0; i < cab.size(); i++) {
            if (cab[i] == "id_especie") f.especie = stoi(c[i]);
            else if (cab[i] != "imagem" && cab[i] != "nome_especie") f.v[cab[i]] = atof(c[i].c_str());
        }
        if (f.especie != 0) folhas.push_back(f);  // ignora ruido
    }
    return folhas;
}

static void grafico(const vector<Folha>& folhas, const string& cx, const string& cy,
                    const string& arquivo, bool mostrar) {
    const int W = 1100, H = 850, ML = 100, MR = 220, MT = 60, MB = 90;
    cv::Mat img(H, W, CV_8UC3, cv::Scalar(255, 255, 255));

    double x0 = 1e18, x1 = -1e18, y0 = 1e18, y1 = -1e18;
    for (const Folha& f : folhas) {
        x0 = min(x0, f.v.at(cx)); x1 = max(x1, f.v.at(cx));
        y0 = min(y0, f.v.at(cy)); y1 = max(y1, f.v.at(cy));
    }
    const double mx = (x1 - x0) * 0.05, my = (y1 - y0) * 0.05;
    x0 -= mx; x1 += mx; y0 -= my; y1 += my;

    auto px = [&](double x) { return ML + (int)((x - x0) / (x1 - x0) * (W - ML - MR)); };
    auto py = [&](double y) { return H - MB - (int)((y - y0) / (y1 - y0) * (H - MT - MB)); };

    // grade e marcas (6 por eixo)
    for (int i = 0; i <= 6; i++) {
        const double vx = x0 + (x1 - x0) * i / 6, vy = y0 + (y1 - y0) * i / 6;
        char b[32];
        cv::line(img, {px(vx), MT}, {px(vx), H - MB}, cv::Scalar(230, 230, 230), 1);
        cv::line(img, {ML, py(vy)}, {W - MR, py(vy)}, cv::Scalar(230, 230, 230), 1);
        snprintf(b, sizeof b, "%.4g", vx);
        cv::putText(img, b, {px(vx) - 20, H - MB + 25}, cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 0, 0), 1);
        snprintf(b, sizeof b, "%.4g", vy);
        cv::putText(img, b, {10, py(vy) + 5}, cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 0, 0), 1);
    }
    cv::rectangle(img, {ML, MT}, {W - MR, H - MB}, cv::Scalar(0, 0, 0), 1);

    for (const Folha& f : folhas) {
        const cv::Point p(px(f.v.at(cx)), py(f.v.at(cy)));
        cv::circle(img, p, 5, ESPECIES.at(f.especie).second, cv::FILLED, cv::LINE_AA);
        cv::circle(img, p, 5, cv::Scalar(0, 0, 0), 1, cv::LINE_AA);
    }

    cv::putText(img, cx + " (eixo x)  x  " + cy + " (eixo y)", {ML, 35},
                cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(0, 0, 0), 2);
    cv::putText(img, cx, {(ML + W - MR) / 2 - 40, H - 30}, cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(0, 0, 0), 2);
    cv::putText(img, cy, {ML, MT - 10}, cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(90, 90, 90), 1);

    int ly = MT + 10;  // legenda
    for (const auto& [id, nc] : ESPECIES) {
        cv::circle(img, {W - MR + 30, ly}, 7, nc.second, cv::FILLED, cv::LINE_AA);
        cv::circle(img, {W - MR + 30, ly}, 7, cv::Scalar(0, 0, 0), 1, cv::LINE_AA);
        cv::putText(img, nc.first, {W - MR + 48, ly + 5}, cv::FONT_HERSHEY_SIMPLEX, 0.55, cv::Scalar(0, 0, 0), 1);
        ly += 30;
    }

    cv::imwrite(arquivo, img);
    cout << "Salvo: " << arquivo << "\n";
    if (mostrar) {
        cv::imshow(arquivo, img);
    }
}

int main(int argc, char** argv) {
    try {
        string csv = "analise_folhas_descritores.csv";
        bool mostrar = false;
        for (int i = 1; i < argc; i++) {
            if (string(argv[i]) == "--mostrar") mostrar = true;
            else csv = argv[i];
        }
        const vector<Folha> folhas = carregar(csv);
        cout << folhas.size() << " folhas (ruido ignorado)\n";
        filesystem::create_directories("graficos_pares");
        grafico(folhas, "pixels_borda", "media_r", "graficos_pares/1_pixels_borda_x_media_r.png", mostrar);
        grafico(folhas, "pixels_borda", "hu1", "graficos_pares/2_pixels_borda_x_hu1.png", mostrar);
        grafico(folhas, "media_r", "hu1", "graficos_pares/3_media_r_x_hu1.png", mostrar);
        if (mostrar) cv::waitKey(0);
    } catch (const exception& e) {
        cerr << "Erro: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
