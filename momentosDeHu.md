# Momentos invariantes (momentos de Hu)

Baseado nos slides 82 a 86 de "Representação e Descrição". As fórmulas estão na forma padrão (Gonzalez & Woods), a mesma de `src/descritores.cpp`; confira-as no slide.

São **7 números que resumem a forma de uma região** e quase não mudam quando ela é deslocada, redimensionada, girada ou espelhada.

## 1. Construção

### 1.1 Momento de ordem p+q (slide 82)

Soma sobre todos os pixels, ponderada pela posição:

`m_pq = Σx Σy x^p · y^q · f(x,y)`

Numa imagem binária da folha, `m_00` é a área, e `m_10/m_00` e `m_01/m_00` dão o centro (x̄, ȳ).

### 1.2 Momento central

Mede as posições a partir do centro, o que elimina o efeito da **translação**:

`μ_pq = Σx Σy (x−x̄)^p · (y−ȳ)^q · f(x,y)`

### 1.3 Momento central normalizado (slide 83)

Divide pela área, o que elimina o efeito da **escala**:

`η_pq = μ_pq / μ_00^γ`, com `γ = (p+q)/2 + 1`

### 1.4 Os 7 momentos (slides 83 e 84)

Combinações dos momentos de 2ª e 3ª ordem que cancelam a **rotação**. Os dois primeiros são:

- `φ1 = η20 + η02`: quanto a massa se espalha em torno do centro.
- `φ2 = (η20 − η02)² + 4·η11²`: quanto a forma é alongada.

De `φ3` a `φ7` entram os momentos de 3ª ordem, ligados à assimetria. O `φ7` troca de sinal no espelhamento: no exemplo do slide 86, passa de −20,78 para +20,78. Portanto, a invariância ao espelhamento vale para o módulo dele.

Como os valores variam em muitas ordens de grandeza, o slide usa escala logarítmica: `sinal(φ)·log10|φ|`.

## 2. Por que funcionam bem neste cenário

- **Posição e orientação:** a folha pode estar em qualquer lugar da foto e em qualquer ângulo sem que a espécie mude.
- **Tamanho:** folhas da mesma espécie crescem em tamanhos diferentes, e a distância da câmera também pode variar.
- **Forma como um todo:** usam todos os pixels da região, por isso tendem a sofrer pouco com pequenas irregularidades da borda.
- **Custo:** são só 7 números, rápidos de calcular a partir da máscara binária já segmentada.

## 3. Resultados no projeto

247 folhas, KNN, deixando uma imagem inteira de fora:

| Descritores | Acurácia |
|---|---|
| Só `pixels_borda` | 34,41% |
| `pixels_borda`, `area`, `razao_aspecto` | 86,64% |
| **Só os 7 momentos de Hu** | **93,52%** |
| Hu + `pixels_borda` + `media_r` | 100% |

## 4. Ressalvas

- **"Muito bom" é mais defensável que "ótimo":** não foram testados todos os descritores possíveis, apenas os implementados.
- **Hu sozinho não basta:** acertou só 30 das 40 folhas de Coleus. Ele ignora cor e textura.
- **A invariância à escala descarta o tamanho**, que poderia ajudar a separar espécies.
- **A invariância é aproximada** em imagens digitais: no slide 86 há pequenas variações, principalmente na mudança de escala.
- **Os 100% são otimistas**, porque a combinação foi escolhida nos próprios dados de avaliação.
- **Dependem da segmentação:** uma folha cortada, sobreposta ou mal preenchida altera os momentos.
