# PID 2026 – Trabalho 2 (Partes 01 e 02): Analisador e Classificador de Folhas

**Autores:** André Franco e Matheus Barros  
**Disciplina:** Processamento de Imagens Digitais (UNIOESTE Cascavel)  
**Professor:** Adair Santa Catarina

---

## Organização dos Arquivos

- `src/funcoes.h` / `src/funcoes.cpp`: Implementações manuais de PID (conversão para cinza, suavização Gaussiana/Média/Mediana, binarização, erosão, dilatação, extração de bordas, seguidor de fronteiras e identificação de folhas).
- `src/main.cpp`: Modo interativo (processa uma imagem escolhida pelo usuário, salva as etapas em `output/` e exibe a fronteira folha a folha).
- `src/main2.cpp`: Processamento em lote das 35 imagens, salvando as fronteiras destacadas em `output2/`.
- `src/catalogar.cpp`: Rotulagem manual da espécie de cada folha, gravada em `analise_folhas.csv`.
- `src/descritores.cpp`: Acrescenta às folhas catalogadas a média do canal vermelho e os 7 momentos de Hu (OpenCV), gerando `analise_folhas_descritores.csv`.
- `src/knn.cpp`: Avaliação do classificador KNN (`k = 4`, peso `1/distância`, busca exata via `cv::flann::Index`) com validação leave-one-out, gerando `matriz_confusao_knn.csv`.
- `src/classificador.cpp`: Pipeline completo da Parte 2 — recebe uma imagem por parâmetro, segmenta as folhas, extrai os descritores e classifica cada folha via KNN, salvando `output/classificacao.bmp`.
- `src/arvore.cpp` / `src/svm.cpp`: Testes comparativos de outros classificadores (Árvore de Decisão e SVM).
- `imagens/`: Banco de imagens `.bmp` de entrada.
- `parametrosKNN.md`: Parâmetros usados no KNN.
- `testesDeParametros.md`: Testes de descritores no KNN.

---

## Escolhendo qual código compilar

Não é preciso editar o `CMakeLists.txt`: cada programa é um alvo.

| Alvo | Arquivo principal |
|---|---|
| `ContadorFolhas` | `src/main.cpp` |
| `ContadorFolhasTudo` | `src/main2.cpp` |
| `Catalogador` | `src/catalogar.cpp` |
| `Descritores` | `src/descritores.cpp` |
| `Knn` | `src/knn.cpp` |
| `Classificador` | `src/classificador.cpp` |

Sem indicar um alvo, todos são compilados. Para compilar apenas um:

```bash
cmake --build build --target Knn
```

---

## Compilar e Executar (Windows - PowerShell / CMD)

O `CMakeLists.txt` está configurado para **Visual Studio 2022 (MSVC)** com OpenCV estático em `C:/Users/mathe/opencv/build` (OpenCV 5.0.0 com módulo `flann`). Ajuste `OpenCV_DIR` no `CMakeLists.txt` caso o OpenCV esteja em outro caminho.

### 1. Configurar o CMake (apenas na 1ª vez ou ao criar a pasta `build`)
```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
```

### 2. Compilar o projeto
```powershell
cmake --build build --config Release
```
Para compilar apenas um alvo (ex.: `Classificador`):
```powershell
cmake --build build --config Release --target Classificador
```

### 3. Executar (a partir da raiz do projeto)
```powershell
.\build\Release\ContadorFolhas.exe       # pede o caminho de uma imagem, ex.: imagens/IMG_20230504_091510.bmp
.\build\Release\ContadorFolhasTudo.exe   # processa todas as imagens
.\build\Release\Catalogador.exe          # rotula as imagens ainda não catalogadas
.\build\Release\Descritores.exe          # gera analise_folhas_descritores.csv
.\build\Release\Knn.exe                  # validação deixando uma folha de fora
.\build\Release\Knn.exe --imagem         # validação deixando uma imagem inteira de fora
.\build\Release\Classificador.exe imagens\IMG_20230504_090659.bmp  # classifica as folhas de uma imagem
```

- **`ContadorFolhas`:** `Enter` passa para a próxima folha, `Espaço` para a próxima imagem, `Esc` encerra e `sair` fecha o programa.
- **`Catalogador`:** teclas `1` a `6` indicam a espécie (Folhado, Araçá, Quaresmeira, Pessegueiro, Coleus, Uva do mato), `0` ou `R` indica ruído e `Esc` encerra.
- **`Knn`:** aceita outro CSV e outros atributos: `.\build\Release\Knn.exe [--imagem] [csv] [atributo...]`.
- **`Classificador`:** aceita `--sem-janela` (não abre janela) e `--csv <arquivo>` (outro CSV de treino; padrão `analise_folhas_descritores.csv`).

---

## Compilar e Executar (Linux)

Requer CMake e OpenCV com o módulo `flann` (usado pelo `Knn` e pelo `Classificador`). Estes comandos não foram testados em Linux.

### 1. Configurar e compilar
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build ./build
```

### 2. Executar (a partir da raiz do projeto)
```bash
./build/ContadorFolhas
./build/Knn --imagem
./build/Classificador imagens/IMG_20230504_090659.bmp
```

---

## Notas do Grid Search
Busca em grade dos descritores do KNN, com resultados em `gridsearch_knn_forma.csv`:

- Combinações avaliadas: 2047
- Itens combinados: 11 (`pixels_borda`, `area`, `razao_aspecto`, `circularidade`, médias e desvios de B, G e R, e os 7 momentos de Hu como um único item)
- Validação: deixa uma imagem inteira de fora (247 folhas)
- Combinações com 100% de acurácia: 85 (a menor tem 3 itens)
- Os 100% são otimistas, pois a combinação é escolhida nos próprios dados de avaliação.
- O script da busca não está versionado, e o `descritores.cpp` atual gera apenas `media_r` e os momentos de Hu (além de `pixels_borda`, já catalogado).
