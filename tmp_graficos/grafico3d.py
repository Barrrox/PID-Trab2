"""TEMPORARIO: grafico 3D interativo (gira/zoom/pan com o mouse) dos descritores por folha.
Cada especie = nuvem de pontos + poliedro (casco convexo 3D) que a envolve. Ruido ignorado.
Uso (da raiz do projeto): python tmp_graficos/grafico3d.py [x y z [arquivo.html]]
Padrao: pixels_borda media_r hu1.   Saida: graficos_pares/grafico3d.html (abrir no navegador).
Requer internet ao abrir o HTML (carrega plotly.js de CDN). Sem dependencias Python.
"""
import csv
import json
import os
import sys

ARQ = "analise_folhas_descritores.csv"
EIXOS = sys.argv[1:4] if len(sys.argv) >= 4 else ["pixels_borda", "media_r", "hu1"]
CORES = {1: "#1f77b4", 2: "#ff7f0e", 3: "#2ca02c", 4: "#d62728", 5: "#9467bd", 6: "#bcbd22"}

classes = {}  # id -> (nome, [x], [y], [z])
with open(ARQ, encoding="utf-8") as f:
    for r in csv.DictReader(f):
        i = int(r["id_especie"])
        if i == 0:
            continue
        nome, xs, ys, zs = classes.setdefault(i, (r["nome_especie"], [], [], []))
        xs.append(float(r[EIXOS[0]]))
        ys.append(float(r[EIXOS[1]]))
        zs.append(float(r[EIXOS[2]]))

dados = []
for i, (nome, xs, ys, zs) in sorted(classes.items()):
    dados.append({
        "type": "scatter3d", "mode": "markers", "name": nome, "legendgroup": nome,
        "x": xs, "y": ys, "z": zs,
        "marker": {"size": 3.5, "color": CORES[i], "line": {"color": "black", "width": 0.5}},
    })
    # alphahull=0 faz o plotly calcular o casco convexo 3D (poliedro) da classe
    dados.append({
        "type": "mesh3d", "alphahull": 0, "name": nome + " (casco)", "legendgroup": nome,
        "showlegend": False, "x": xs, "y": ys, "z": zs, "color": CORES[i], "opacity": 0.18,
        "flatshading": True,
    })

layout = {
    "title": f"{EIXOS[0]} x {EIXOS[1]} x {EIXOS[2]}  ({sum(len(c[1]) for c in classes.values())} folhas)",
    "scene": {
        "xaxis": {"title": EIXOS[0]}, "yaxis": {"title": EIXOS[1]}, "zaxis": {"title": EIXOS[2]},
        "aspectmode": "cube",
    },
    "legend": {"itemsizing": "constant"},
    "margin": {"l": 0, "r": 0, "t": 40, "b": 0},
}

html = f"""<!DOCTYPE html><html><head><meta charset="utf-8"><title>Descritores 3D</title>
<script src="https://cdn.plot.ly/plotly-2.35.2.min.js"></script></head>
<body style="margin:0"><div id="g" style="width:100vw;height:100vh"></div>
<script>Plotly.newPlot("g", {json.dumps(dados)}, {json.dumps(layout)}, {{responsive:true}});</script>
</body></html>"""

os.makedirs("graficos_pares", exist_ok=True)
saida = os.path.join("graficos_pares", sys.argv[4] if len(sys.argv) >= 5 else "grafico3d.html")
with open(saida, "w", encoding="utf-8") as f:
    f.write(html)
print("Salvo:", saida, "| classes:", {c[0]: len(c[1]) for c in classes.values()})
