# PID 2026 – Parte 01: Analisador de Fronteira de Folhas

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
- `src/knn.cpp`: Classificação das espécies por KNN (`k = 4`, peso `1/distância`) com validação leave-one-out, gerando `matriz_confusao_knn.csv`.
- `imagens/`: Banco de imagens `.bmp` de entrada.
- `comparacoes/`: Resultados das comparações entre métodos de classificação e de agrupamento.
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

Sem indicar um alvo, todos são compilados. Para compilar apenas um:

```bash
cmake --build build --target Knn
```

---

## Compilar e Executar (Windows - PowerShell / CMD)

Requisitos (MSYS2 UCRT64, testado com GCC 16.2.0 e OpenCV 5.0.0). No terminal **MSYS2 UCRT64**:

```bash
pacman -Syu
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-opencv mingw-w64-ucrt-x86_64-qt6-base mingw-w64-ucrt-x86_64-qt6-5compat
```

Adicione `C:\msys64\ucrt64\bin` ao `PATH`. Os pacotes do Qt6 são necessários para as janelas.

### 1. Configurar o CMake (apenas na 1ª vez ou ao criar a pasta `build`)
```powershell
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
```

### 2. Compilar o projeto
```powershell
cmake --build build
```

### 3. Executar (a partir da raiz do projeto)
```powershell
.\build\ContadorFolhas.exe       # pede o caminho de uma imagem, ex.: imagens/IMG_20230504_091510.bmp
.\build\ContadorFolhasTudo.exe   # processa todas as imagens
.\build\Catalogador.exe          # rotula as imagens ainda não catalogadas
.\build\Descritores.exe          # gera analise_folhas_descritores.csv
.\build\Knn.exe                  # validação deixando uma folha de fora
.\build\Knn.exe --imagem         # validação deixando uma imagem inteira de fora
```

- **`ContadorFolhas`:** `Enter` passa para a próxima folha, `Espaço` para a próxima imagem, `Esc` encerra e `sair` fecha o programa.
- **`Catalogador`:** teclas `1` a `6` indicam a espécie (Folhado, Araçá, Quaresmeira, Pessegueiro, Coleus, Uva do mato), `0` ou `R` indica ruído e `Esc` encerra.
- **`Knn`:** aceita outro CSV e outros atributos: `.\build\Knn.exe [--imagem] [csv] [atributo...]`.

---

## Compilar e Executar (Linux)

Requer CMake e OpenCV com o módulo `ml` (usado pelo `Knn`). Estes comandos não foram testados em Linux.

### 1. Configurar e compilar
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build ./build
```

### 2. Executar (a partir da raiz do projeto)
```bash
./build/ContadorFolhas
./build/Knn --imagem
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
