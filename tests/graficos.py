#!/usr/bin/env python3
# Graficos e tabelas do artigo (Integrante 5). Requer pandas e matplotlib.
# Uso: python3 tests/graficos.py log/experimentos docs/artigo/figuras
import os
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402
import pandas as pd  # noqa: E402

AZUL, LARANJA, AQUA, AMARELO = "#257de0", "#f47230", "#00b894", "#f2a600"
TEXTO, TEXTO_2, GRADE = "#191919", "#666666", "#e3e3e3"

# Cor + marcador + hachura, para manter a leitura em impressao P&B.
POLITICAS = {
    "fcfs": ("FCFS", AZUL, "o", ""),
    "sjn": ("SJN", LARANJA, "s", "//"),
    "prioridade": ("Prioridade", AQUA, "^", ".."),
    "rr": ("RR (q=4)", AMARELO, "D", "xx"),
}

# Largura de uma coluna IEEE, em polegadas.
COLUNA = 3.5
plt.rcParams.update({
    "font.family": "serif",
    "font.serif": ["Times New Roman", "Times", "DejaVu Serif"],
    "font.size": 8,
    "axes.titlesize": 8,
    "axes.labelsize": 8,
    "xtick.labelsize": 7,
    "ytick.labelsize": 7,
    "legend.fontsize": 7,
    "axes.edgecolor": TEXTO_2,
    "axes.labelcolor": TEXTO,
    "xtick.color": TEXTO_2,
    "ytick.color": TEXTO_2,
    "axes.grid": True,
    "grid.color": GRADE,
    "grid.linewidth": 0.6,
    "axes.axisbelow": True,
    "axes.spines.top": False,
    "axes.spines.right": False,
    "lines.linewidth": 1.4,
    "lines.markersize": 4.5,
    "legend.frameon": False,
    "savefig.bbox": "tight",
    "savefig.pad_inches": 0.02,
    "hatch.linewidth": 0.6,
    "pdf.fonttype": 42,  # fontes embutidas no PDF (exigencia do IEEE)
})


def salvar(fig, destino, nome):
    for ext in ("pdf", "png"):
        fig.savefig(os.path.join(destino, f"{nome}.{ext}"), dpi=300)
    plt.close(fig)
    print(f"  {nome}.pdf / .png")


def serie_politica(df, politica):
    """Configuracao representativa de cada politica no experimento E1."""
    if politica == "rr":
        return df[(df.escalonador == "rr") & (df.quantum == 4)]
    return df[(df.escalonador == politica) & (df.modo == "nao-preemptivo")]


def fig_nucleos(e1, destino):
    baseline = e1[(e1.escalonador == "fcfs") & (e1.modo == "nao-preemptivo") &
                  (e1.nucleos == 1)].ciclos_totais.iloc[0]
    fig, (a, b) = plt.subplots(1, 2, figsize=(COLUNA * 2, 2.1))
    for pol, (rotulo, cor, marcador, _) in POLITICAS.items():
        s = serie_politica(e1, pol).sort_values("nucleos")
        a.plot(s.nucleos, s.retorno_medio, color=cor, marker=marcador, label=rotulo)
        b.plot(s.nucleos, baseline / s.ciclos_totais, color=cor, marker=marcador, label=rotulo)
    nucleos = sorted(e1.nucleos.unique())
    b.plot(nucleos, nucleos, color=TEXTO_2, linestyle=":", linewidth=1, label="Ideal (linear)")
    limite = baseline / e1.ciclos_totais.min()
    b.axhline(limite, color=TEXTO_2, linestyle="--", linewidth=0.8)
    b.annotate(f"limite: job mais longo ({limite:.2f}x)", (max(nucleos), limite),
               xytext=(0, -9), textcoords="offset points", fontsize=6.5, color=TEXTO_2,
               ha="right")
    for eixo in (a, b):
        eixo.set_xscale("log", base=2)
        eixo.set_xticks(nucleos)
        eixo.set_xticklabels([str(n) for n in nucleos])
        eixo.set_xlabel("Número de núcleos")
    a.set_ylabel("Tempo médio de retorno (ciclos)")
    a.set_title("(a) Tempo médio de retorno")
    a.set_ylim(bottom=0)
    b.set_ylabel("Speedup do makespan")
    b.set_title("(b) Speedup sobre o baseline single-core")
    b.set_ylim(0, max(nucleos) + 0.5)
    a.legend(loc="upper right")
    b.legend(loc="upper left")
    fig.tight_layout()
    salvar(fig, destino, "fig_nucleos")


def fig_espera(e1, destino):
    configs = [("fcfs", "nao-preemptivo", "FCFS\nNP"), ("fcfs", "preemptivo", "FCFS\nP"),
               ("sjn", "nao-preemptivo", "SJN\nNP"), ("sjn", "preemptivo", "SJN\nP"),
               ("prioridade", "nao-preemptivo", "Prior.\nNP"),
               ("prioridade", "preemptivo", "Prior.\nP"), ("rr", "preemptivo", "RR\nP")]
    fig, eixo = plt.subplots(figsize=(COLUNA, 2.2))
    largura = 0.38
    for desloc, nucleos, cor, hachura, rotulo in (
            (-largura / 2, 1, AZUL, "", "Single-core (1 núcleo)"),
            (largura / 2, 4, LARANJA, "//", "Multicore (4 núcleos)")):
        valores = []
        for esc, modo, _ in configs:
            linha = e1[(e1.escalonador == esc) & (e1.modo == modo) & (e1.nucleos == nucleos)]
            valores.append(linha.espera_media.iloc[0])
        xs = [i + desloc for i in range(len(configs))]
        barras = eixo.bar(xs, valores, largura * 0.92, color=cor, hatch=hachura,
                          edgecolor="white", linewidth=0.4, label=rotulo)
        # Valores rotulados: as barras de 4 nucleos ficam muito baixas na escala.
        eixo.bar_label(barras, fmt="%.0f", fontsize=5.5, color=TEXTO_2, padding=1)
    eixo.set_xticks(range(len(configs)))
    eixo.set_xticklabels([c[2] for c in configs])
    eixo.set_ylabel("Tempo médio de espera (ciclos)")
    eixo.grid(axis="x", visible=False)
    eixo.legend(loc="upper left")
    eixo.set_ylim(0, e1.espera_media.max() * 1.18)
    fig.tight_layout()
    salvar(fig, destino, "fig_espera")


def fig_utilizacao(e1, destino):
    fig, (a, b) = plt.subplots(1, 2, figsize=(COLUNA * 2, 2.1))
    largura = 0.2
    for i, (pol, (rotulo, cor, _, hachura)) in enumerate(POLITICAS.items()):
        s = serie_politica(e1, pol)
        ek = [float(v) for v in s[s.nucleos == 4].eficiencias.iloc[0].split(";")]
        xs = [k + (i - 1.5) * largura for k in range(len(ek))]
        a.bar(xs, ek, largura * 0.9, color=cor, hatch=hachura, edgecolor="white",
              linewidth=0.4, label=rotulo)
    a.set_xticks(range(4))
    a.set_xticklabels([f"Núcleo {k}" for k in range(4)])
    a.set_ylabel("Eficiência $E_k$ (%)")
    a.set_ylim(0, 115)
    a.set_title("(a) Eficiência por núcleo (4 núcleos)")
    a.grid(axis="x", visible=False)
    a.legend(loc="upper right", ncol=2)
    for pol, (rotulo, cor, marcador, _) in POLITICAS.items():
        s = serie_politica(e1, pol).sort_values("nucleos")
        b.plot(s.nucleos, s.utilizacao_cpu, color=cor, marker=marcador, label=rotulo)
    nucleos = sorted(e1.nucleos.unique())
    b.set_xscale("log", base=2)
    b.set_xticks(nucleos)
    b.set_xticklabels([str(n) for n in nucleos])
    b.set_xlabel("Número de núcleos")
    b.set_ylabel("Utilização média da CPU (%)")
    b.set_ylim(0, 105)
    b.set_title("(b) Utilização média da CPU")
    b.legend(loc="lower left")
    fig.tight_layout()
    salvar(fig, destino, "fig_utilizacao")


def fig_quantum(e2, destino):
    fig, (a, b) = plt.subplots(1, 2, figsize=(COLUNA * 2, 2.1))
    for nucleos, cor, marcador in ((1, AZUL, "o"), (4, LARANJA, "s")):
        s = e2[e2.nucleos == nucleos].sort_values("quantum")
        rotulo = f"{nucleos} núcleo" + ("s" if nucleos > 1 else "")
        a.plot(s.quantum, s.resposta_media, color=cor, marker=marcador, label=rotulo)
        b.plot(s.quantum, s.trocas_contexto, color=cor, marker=marcador, label=rotulo)
    s1 = e2[e2.nucleos == 1].sort_values("quantum")
    b.plot(s1.quantum, s1.preempcoes, color=TEXTO_2, linestyle=":", marker="x",
           linewidth=1, label="Preempções (ambos)")
    for eixo in (a, b):
        eixo.set_xscale("log", base=2)
        qs = sorted(e2.quantum.unique())
        eixo.set_xticks(qs)
        eixo.set_xticklabels([str(q) for q in qs])
        eixo.set_xlabel("Quantum (ciclos)")
        eixo.legend(loc="best")
    a.set_ylabel("Tempo médio de resposta (ciclos)")
    a.set_title("(a) Resposta média no RR")
    b.set_yscale("log")
    b.set_ylabel("Quantidade (escala log)")
    b.set_title("(b) Trocas de contexto efetivas e preempções")
    fig.tight_layout()
    salvar(fig, destino, "fig_quantum")


def fig_memoria(e3, destino):
    fig, eixo = plt.subplots(figsize=(COLUNA, 2.1))
    for subst, cor, marcador, rotulo in (("fifo", AZUL, "o", "FIFO"), ("lru", LARANJA, "s", "LRU")):
        s = e3[e3.substituicao == subst].sort_values("quadros")
        eixo.plot(s.quadros, s.taxa_page_fault, color=cor, marker=marcador, label=rotulo)
    eixo.set_xlabel("Quadros de usuário disponíveis (64 palavras cada)")
    eixo.set_ylabel("Taxa de page fault (%)")
    eixo.set_xticks(sorted(e3.quadros.unique()))
    eixo.set_ylim(bottom=0)
    eixo.legend(loc="upper right")
    fig.tight_layout()
    salvar(fig, destino, "fig_memoria")


def tabela(e1, e3, destino):
    baseline = e1[(e1.escalonador == "fcfs") & (e1.modo == "nao-preemptivo") &
                  (e1.nucleos == 1)].iloc[0]
    linhas = []
    nomes = {"fcfs": "FCFS", "sjn": "SJN", "prioridade": "Prioridade", "rr": "RR"}
    ordem = [("fcfs", "nao-preemptivo"), ("fcfs", "preemptivo"), ("sjn", "nao-preemptivo"),
             ("sjn", "preemptivo"), ("prioridade", "nao-preemptivo"),
             ("prioridade", "preemptivo"), ("rr", "preemptivo")]
    for esc, modo in ordem:
        for nucleos in (1, 4):
            r = e1[(e1.escalonador == esc) & (e1.modo == modo) & (e1.nucleos == nucleos)].iloc[0]
            linhas.append(
                f"{nomes[esc]} & {'P' if modo == 'preemptivo' else 'NP'} & {nucleos} & "
                f"{r.ciclos_totais:.0f} & {r.espera_media:.1f} & {r.retorno_medio:.1f} & "
                f"{r.resposta_media:.1f} & {r.utilizacao_cpu:.1f} & {r.throughput * 1000:.1f} & "
                f"{r.trocas_contexto:.0f} & {baseline.ciclos_totais / r.ciclos_totais:.2f} \\\\")
    corpo = "\n".join(linhas)
    texto = rf"""% Gerado automaticamente por tests/graficos.py - nao editar a mao.
\begin{{table*}}[!t]
\centering
\caption{{M\'etricas do lote de 8 processos: \emph{{single-core}} (1 n\'ucleo) e
\emph{{multicore}} (4 n\'ucleos). NP = n\~ao preemptivo, P = preemptivo com
\emph{{quantum}} de 4 ciclos. Tempos em ciclos; \emph{{throughput}} em processos
por mil ciclos; \emph{{speedup}} relativo ao \emph{{baseline}} (FCFS NP, 1
n\'ucleo, {baseline.ciclos_totais:.0f} ciclos).}}
\label{{tab:resultados}}
\begin{{tabular}}{{llrrrrrrrrr}}
\toprule
Pol\'itica & Modo & N\'ucleos & Makespan & Espera & Retorno & Resposta &
Utiliz. (\%) & Throughput & Trocas & Speedup \\
\midrule
{corpo}
\bottomrule
\end{{tabular}}
\end{{table*}}
"""
    with open(os.path.join(destino, "tabela_resultados.tex"), "w", encoding="utf-8") as f:
        f.write(texto)
    print("  tabela_resultados.tex")

    linhas = []
    for q in sorted(e3.quadros.unique()):
        fifo = e3[(e3.substituicao == "fifo") & (e3.quadros == q)].iloc[0]
        lru = e3[(e3.substituicao == "lru") & (e3.quadros == q)].iloc[0]
        linhas.append(f"{q} & {fifo.page_faults:.0f} & {fifo.taxa_page_fault:.1f} & "
                      f"{lru.page_faults:.0f} & {lru.taxa_page_fault:.1f} & "
                      f"{fifo.penalidade_disco:.0f} & {lru.penalidade_disco:.0f} \\\\")
    corpo = "\n".join(linhas)
    texto = rf"""% Gerado automaticamente por tests/graficos.py - nao editar a mao.
\begin{{table}}[!t]
\centering
\caption{{\emph{{Page faults}} e penalidade de disco (ciclos) do lote de 8
processos em 4 n\'ucleos (RR, $q=4$) com mem\'oria escassa.}}
\label{{tab:memoria}}
\begin{{tabular}}{{rrrrrrr}}
\toprule
 & \multicolumn{{2}}{{c}}{{FIFO}} & \multicolumn{{2}}{{c}}{{LRU}} &
 \multicolumn{{2}}{{c}}{{Penalidade}} \\
\cmidrule(lr){{2-3}}\cmidrule(lr){{4-5}}\cmidrule(lr){{6-7}}
Quadros & Faltas & Taxa (\%) & Faltas & Taxa (\%) & FIFO & LRU \\
\midrule
{corpo}
\bottomrule
\end{{tabular}}
\end{{table}}
"""
    with open(os.path.join(destino, "tabela_memoria.tex"), "w", encoding="utf-8") as f:
        f.write(texto)
    print("  tabela_memoria.tex")


def main():
    if len(sys.argv) != 3:
        print(__doc__ or "uso: graficos.py <dir_experimentos> <dir_figuras>")
        sys.exit(1)
    entrada, destino = sys.argv[1], sys.argv[2]
    os.makedirs(destino, exist_ok=True)
    df = pd.read_csv(os.path.join(entrada, "metricas.csv"))
    e1 = df[df.rotulo == "escalonamento"]
    e2 = df[df.rotulo == "quantum"]
    e3 = df[df.rotulo == "memoria"]
    print(f"==> Gerando graficos em {destino}/")
    fig_nucleos(e1, destino)
    fig_espera(e1, destino)
    fig_utilizacao(e1, destino)
    fig_quantum(e2, destino)
    fig_memoria(e3, destino)
    tabela(e1, e3, destino)


if __name__ == "__main__":
    main()
