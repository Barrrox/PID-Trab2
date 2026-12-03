# Testes de descritores no KNN

## 1. Resumo

- O descritor do enunciado, `pixels_borda`, **não identifica a espécie sozinho**: 34,41% de acurácia.
- Tamanho e forma global (`pixels_borda`, `area`, `razao_aspecto`) chegam a 86,64%; com as médias de cor, a 93,93%.
- Os **momentos de Hu** foram a maior melhoria: 93,52% sozinhos e 99,19% somados aos nove descritores originais.
- A textura (GLCM) não trouxe ganho.
- Algumas combinações acertam 100%, mas foram escolhidas nos próprios dados de avaliação. A referência mais confiável é a **validação aninhada: 99,19%**, com as ressalvas da seção 9.

## 2. Método

| Item | Valor |
|---|---|
| Dados | 247 folhas de 6 espécies, em 35 imagens (ruído, id 0, excluído) |
| Classificador | KNN, `k = 4`, peso `1/distância`, distância euclidiana (`parametrosKNN.md`) |
| Normalização | z-score (`StandardScaler`), calculada só no treino |
| Validação por folha | deixa uma folha de fora |
| Validação por imagem | deixa de fora todas as folhas de uma foto |
| Validação aninhada | os descritores são escolhidos sem ver a imagem avaliada |

Os parâmetros do KNN ficaram fixos em todos os testes. Só os descritores variaram.

Folhas por espécie: Folhado 44, Araçá 43, Quaresmeira 47, Pessegueiro 34, Coleus 40, Uva do mato 39.

## 3. Descritores

| Grupo | Colunas | Sigla |
|---|---|---|
| Borda | `pixels_borda` | PB |
| Tamanho e forma global | `area`, `razao_aspecto` | A, RA |
| Média de cor | `media_b`, `media_g`, `media_r` | mB, mG, mR |
| Desvio de cor | `desvio_b`, `desvio_g`, `desvio_r` | dB, dG, dR |
| Textura (GLCM, 16 níveis, 4 direções) | `contraste`, `homogeneidade`, `energia` | |
| Forma da borda | `circularidade` = 4π·área / perímetro² | C |
| Momentos de Hu (região preenchida, escala log) | `hu1` a `hu7` | Hu |

"Nove originais" são PB, A, RA, as três médias e os três desvios.

## 4. Conjuntos testados individualmente

| Descritores | Por folha | Por imagem |
|---|---|---|
| **Um grupo por vez** | | |
| PB | 33,20% | 34,41% |
| três desvios | 50,20% | 52,23% |
| textura (3) | 53,04% | 55,47% |
| três médias | 56,68% | 57,89% |
| C | 60,32% | 60,32% |
| médias + desvios | 62,35% | 63,97% |
| Hu | 93,52% | 93,52% |
| **Originais** | | |
| PB, A, RA | 85,43% | 86,64% |
| PB, A, RA + desvios | 91,09% | 91,09% |
| PB, A, RA + médias | 93,12% | 93,93% |
| nove originais | 92,31% | 92,71% |
| **Retirando descritores dos nove** | | |
| sem A e RA | 73,68% | 73,28% |
| sem A | 91,90% | 91,90% |
| sem PB | 93,12% | 93,12% |
| sem PB e A | 90,28% | 90,69% |
| PB, A, RA, mG, mR (melhor do grid dos originais) | 94,74% | 95,14% |
| **Com textura** | | |
| nove + contraste | 91,90% | 92,71% |
| nove + textura | 91,09% | 91,50% |
| PB, A, RA, mG, mR + textura | 89,07% | 89,07% |
| **Com circularidade** | | |
| nove + C | 95,95% | 96,36% |
| PB, A, RA, mG, mR + C | 96,36% | 96,76% |
| PB, RA, mB, mG, dB, dG, C | 98,79% | 98,79% |
| **Com momentos de Hu** | | |
| Hu + C | 97,57% | 97,57% |
| Hu + PB | 91,09% | 91,09% |
| Hu + mR | 97,17% | 96,76% |
| Hu + PB + mR | 100,00% | 100,00% |
| Hu + dG | 99,60% | 99,60% |
| Hu + três médias | 98,79% | 98,79% |
| Hu + PB, A, RA, mG, mR | 98,38% | 98,38% |
| Hu + PB, A, RA, mG, mR + C | 98,38% | 98,38% |
| Hu + nove | 99,19% | 99,19% |
| Hu + nove + C | 99,19% | 99,19% |

## 5. Buscas em grade (validação por imagem)

| Busca | Combinações | Máximo | Empatadas no máximo | Arquivo |
|---|---|---|---|---|
| Nove originais | 511 | 95,14% (235) | 3 | `gridsearch_knn.csv` |
| Nove originais, C e Hu (Hu em bloco) | 2047 | 100% (247) | 85 | `gridsearch_knn_forma.csv` |
| Hu fixo + nove originais | 512 | 100% (247) | 37 | `gridsearch_knn_hu_fixo.csv` |
| Hu fixo + nove originais e C | 1024 | 100% (247) | 85 | `gridsearch_knn_hu_circularidade.csv` |

As duas últimas são recortes da segunda. **A textura não entrou em nenhuma busca.**

### Efeito de acrescentar um descritor (2047 combinações)

| Acrescentado | Comparações | Melhora | Igual | Piora |
|---|---|---|---|---|
| C | 1023 | 769 | 250 | 4 |
| Hu | 1023 | 1021 | 0 | 2 |

### Frequência nas 85 combinações com 100%

Todas as 85 contêm Hu.

| dG | RA | mR | PB | A | C | mG | mB | dR | dB |
|---|---|---|---|---|---|---|---|---|---|
| 75 | 56 | 55 | 54 | 51 | 48 | 44 | 31 | 15 | 0 |

A menor delas é Hu + PB + mR.

### As 85 combinações com 100%

247 de 247 folhas na validação por imagem. **Todas incluem também os 7 momentos de Hu**; a tabela mostra os demais descritores (siglas da seção 3). Elas foram escolhidas nos próprios dados de avaliação, portanto os 100% são otimistas (seção 6).

| Nº | Qtde. além de Hu | Descritores |
|---|---|---|
| 1 | 2 | PB, mR + Hu |
| 2 | 3 | PB, RA, dG + Hu |
| 3 | 3 | PB, mG, dG + Hu |
| 4 | 3 | PB, mR, dG + Hu |
| 5 | 3 | A, RA, dG + Hu |
| 6 | 3 | A, mG, dG + Hu |
| 7 | 3 | A, mR, dG + Hu |
| 8 | 3 | A, dG, C + Hu |
| 9 | 4 | PB, A, mG, dG + Hu |
| 10 | 4 | PB, RA, mB, dG + Hu |
| 11 | 4 | PB, RA, mG, dG + Hu |
| 12 | 4 | PB, RA, mR, dG + Hu |
| 13 | 4 | PB, RA, dG, C + Hu |
| 14 | 4 | PB, mG, mR, dG + Hu |
| 15 | 4 | PB, mG, dG, C + Hu |
| 16 | 4 | PB, mR, dG, dR + Hu |
| 17 | 4 | PB, mR, dG, C + Hu |
| 18 | 4 | A, RA, mG, dG + Hu |
| 19 | 4 | A, RA, mR, dG + Hu |
| 20 | 4 | A, RA, dG, dR + Hu |
| 21 | 4 | A, RA, dG, C + Hu |
| 22 | 4 | A, mG, mR, dG + Hu |
| 23 | 4 | A, mG, dG, C + Hu |
| 24 | 4 | A, mR, dG, dR + Hu |
| 25 | 4 | A, mR, dG, C + Hu |
| 26 | 5 | PB, A, RA, mG, dG + Hu |
| 27 | 5 | PB, A, RA, mR, dG + Hu |
| 28 | 5 | PB, A, mG, mR, dG + Hu |
| 29 | 5 | PB, A, mG, dG, C + Hu |
| 30 | 5 | PB, RA, mB, mG, mR + Hu |
| 31 | 5 | PB, RA, mB, mG, dG + Hu |
| 32 | 5 | PB, RA, mB, mR, dG + Hu |
| 33 | 5 | PB, RA, mB, dG, C + Hu |
| 34 | 5 | PB, RA, mG, mR, dG + Hu |
| 35 | 5 | PB, RA, mG, dG, C + Hu |
| 36 | 5 | PB, RA, mR, dG, dR + Hu |
| 37 | 5 | PB, RA, mR, dG, C + Hu |
| 38 | 5 | PB, RA, dG, dR, C + Hu |
| 39 | 5 | PB, mB, mG, mR, C + Hu |
| 40 | 5 | PB, mB, mG, dG, C + Hu |
| 41 | 5 | PB, mB, mR, dG, C + Hu |
| 42 | 5 | PB, mG, mR, dG, C + Hu |
| 43 | 5 | PB, mR, dG, dR, C + Hu |
| 44 | 5 | A, RA, mB, mG, mR + Hu |
| 45 | 5 | A, RA, mB, mR, dG + Hu |
| 46 | 5 | A, RA, mB, mR, C + Hu |
| 47 | 5 | A, RA, mB, dG, C + Hu |
| 48 | 5 | A, RA, mG, mR, dG + Hu |
| 49 | 5 | A, RA, mG, dG, C + Hu |
| 50 | 5 | A, RA, mR, dG, dR + Hu |
| 51 | 5 | A, RA, mR, dG, C + Hu |
| 52 | 5 | A, RA, dG, dR, C + Hu |
| 53 | 5 | A, mB, mG, mR, C + Hu |
| 54 | 5 | A, mB, mR, dG, C + Hu |
| 55 | 5 | A, mG, mR, dG, C + Hu |
| 56 | 5 | A, mR, dG, dR, C + Hu |
| 57 | 6 | PB, A, RA, mB, mG, mR + Hu |
| 58 | 6 | PB, A, RA, mB, mG, dG + Hu |
| 59 | 6 | PB, A, RA, mB, mR, dG + Hu |
| 60 | 6 | PB, A, RA, mG, mR, dG + Hu |
| 61 | 6 | PB, A, RA, mG, dG, C + Hu |
| 62 | 6 | PB, A, RA, mR, dG, dR + Hu |
| 63 | 6 | PB, A, RA, dG, dR, C + Hu |
| 64 | 6 | PB, A, mG, mR, dG, C + Hu |
| 65 | 6 | PB, A, mR, dG, dR, C + Hu |
| 66 | 6 | PB, RA, mB, mG, mR, dG + Hu |
| 67 | 6 | PB, RA, mB, mG, mR, C + Hu |
| 68 | 6 | PB, RA, mB, mG, dG, C + Hu |
| 69 | 6 | PB, RA, mB, mR, dG, C + Hu |
| 70 | 6 | PB, RA, mG, mR, dG, C + Hu |
| 71 | 6 | PB, RA, mR, dG, dR, C + Hu |
| 72 | 6 | PB, mB, mG, mR, dG, C + Hu |
| 73 | 6 | A, RA, mB, mG, mR, C + Hu |
| 74 | 6 | A, RA, mB, mG, dG, C + Hu |
| 75 | 6 | A, RA, mB, mR, dG, C + Hu |
| 76 | 6 | A, RA, mG, mR, dG, C + Hu |
| 77 | 6 | A, RA, mR, dG, dR, C + Hu |
| 78 | 7 | PB, A, RA, mB, mG, mR, dG + Hu |
| 79 | 7 | PB, A, RA, mB, mG, mR, C + Hu |
| 80 | 7 | PB, A, RA, mB, mG, dG, C + Hu |
| 81 | 7 | PB, A, RA, mG, mR, dG, C + Hu |
| 82 | 7 | PB, A, RA, mR, dG, dR, C + Hu |
| 83 | 7 | PB, RA, mB, mG, mR, dG, C + Hu |
| 84 | 7 | A, RA, mB, mG, mR, dG, C + Hu |
| 85 | 8 | PB, A, RA, mB, mG, mR, dG, C + Hu |

## 6. Validação aninhada

| Procedimento de escolha | Máximo na busca | Aninhada |
|---|---|---|
| Nove originais | 95,14% | **89,47%** (221 de 247) |
| Hu fixo + nove originais | 100% | **99,19%** (245 de 247) |

A diferença entre as duas colunas estima o otimismo de escolher a melhor entre centenas de combinações. A aninhada avalia o **procedimento de escolha**, não uma combinação específica. C não entrou nas validações aninhadas.

Em nenhum dos dois casos a busca superou o uso do conjunto completo sem escolha: 92,71% (nove originais) e 99,19% (nove + Hu).

## 7. Análise por espécie

Acertos por espécie na validação por imagem:

| Espécie | Total | Nove | PB, A, RA, mG, mR | Hu | Hu + três médias | Hu + PB + mR |
|---|---|---|---|---|---|---|
| Folhado | 44 | 42 | 41 | 44 | 44 | 44 |
| Araçá | 43 | 30 | 36 | 38 | 42 | 43 |
| Quaresmeira | 47 | 45 | 46 | 46 | 45 | 47 |
| Pessegueiro | 34 | 34 | 34 | 34 | 34 | 34 |
| Coleus | 40 | 40 | 39 | 30 | 40 | 40 |
| Uva do mato | 39 | 38 | 39 | 39 | 39 | 39 |

- **Araçá** é a espécie mais difícil com os descritores originais, confundida principalmente com Folhado (8 folhas com os nove).
- **Folhado × Araçá:** entre os nove originais, os que mais diferem são `desvio_b` (1,35 desvio padrão), `media_g` (0,88) e `desvio_r` (0,87). A área quase não difere (0,08).
- **Hu** elimina a confusão entre Folhado e Araçá, mas confunde Coleus com Araçá. A cor resolve essa confusão.
- **Pessegueiro** é o mais fácil: a circularidade sozinha acerta as 34 folhas.

## 8. Conclusões

1. A contagem de pixels de fronteira, sozinha, não permite identificar a espécie.
2. Descritores de forma são os mais informativos neste conjunto, e a cor os complementa.
3. Mais descritores nem sempre ajudam: acrescentar um descritor pode reduzir a acurácia.
4. A textura GLCM, como implementada, não melhorou os conjuntos em que foi testada.
5. A validação por imagem não ficou sistematicamente abaixo da validação por folha.
6. **Configuração sugerida:** nove originais + Hu (99,19%), por não depender de escolha entre combinações. Uma alternativa menor é Hu + três médias (98,79%).

Redação sugerida:

> "Com os momentos de Hu fixos, a seleção entre os nove descritores originais obteve 99,19% em validação cruzada aninhada. Os 100% observados na busca em grade são otimistas, pois a combinação foi escolhida nos próprios dados de avaliação."

## 9. Limitações

- Todas as 35 fotos são de um mesmo conjunto. Não há teste com fotos novas, outra iluminação ou outra câmera.
- Muitas combinações foram avaliadas nos mesmos dados. A decisão de fixar Hu também veio desses resultados, e a validação aninhada não corrige isso.
- Diferenças de poucas folhas não foram submetidas a teste estatístico.
- O CSV de descritores foi gerado sem OpenCV, com um substituto temporário que apenas lê BMP. Os descritores antigos saíram idênticos aos anteriores. **Textura, circularidade e Hu não foram conferidos contra outra implementação.**
- As buscas e as validações aninhadas foram feitas com scripts Python temporários, **não versionados**.

## 10. Como reproduzir um teste

```
g++ -std=c++17 -O2 -static -o knn src/knn.cpp
./knn --imagem analise_folhas_descritores.csv pixels_borda media_r hu1 hu2 hu3 hu4 hu5 hu6 hu7
```

Sem `--imagem`, a validação é por folha. Cada execução sobrescreve `matriz_confusao_knn.csv`. As matrizes de alguns testes estão nos arquivos `matriz_confusao_knn_*.csv`.
