# Integrante 5 — Telemetria, logs, experimentos e artigo

## O que foi feito

| Arquivo | Conteúdo |
|---|---|
| `loader/clock_types.hpp` | Estruturas `TelemetriaProcesso`, `TelemetriaNucleo`, `TelemetriaMemoria` e `TelemetriaSimulacao` |
| `loader/metrics.hpp/.cpp` | `MetricsTracker::consolidar`: cálculo das métricas globais |
| `loader/reporter.hpp/.cpp` | Resumo no terminal, log por experimento e CSVs |
| `loader/batch_manager.*` | Coleta de despachos, preempções e trocas de contexto; `executarLote` devolve a telemetria |
| `main.cpp` | Opções `--log DIR\|nenhum` e `--rotulo NOME` |
| `tests/job4..job8` | Jobs de estresse de CPU e memória |
| `tests/teste_metricas.cpp` | Testes das fórmulas, do baseline calculado à mão, de 48 combinações e dos arquivos |
| `tests/experimentos.sh` | Bateria experimental (58 simulações) |
| `tests/graficos.py` | Figuras (PDF/PNG) e tabelas LaTeX do artigo |
| `Makefile` | `test_metricas`, `experimentos`, `graficos`; `-static` no Windows |
| `docs/artigo/` | `main.tex` (IEEEtran), Introdução, Metodologia, Resultados e Conclusão |

## Métricas

Todos os tempos são medidos no relógio de escalonamento (1 ciclo = 1 instrução
por núcleo ocupado). Como o lote é fechado, `Tchegada = 0` para todos os processos.

| Métrica | Fórmula |
|---|---|
| Tempo médio de espera | `(1/N) * Σ Tespera_i` (ciclos em PRONTO, lidos do PCB) |
| Tempo médio de retorno | `(1/N) * Σ (Tfim_i − Tchegada_i)` |
| Tempo médio de resposta | `(1/N) * Σ (Tprimeiro_despacho_i − Tchegada_i)` |
| Eficiência do núcleo k | `Ek = CiclosAtivos_k / CiclosTotais * 100%` |
| Utilização média da CPU | `média(Ek)` |
| Throughput global | `ProcessosConcluídos / CiclosTotais` |
| Preempções | fins de quantum (contexto salvo no PCB) |
| Trocas de contexto | despachos em que o núcleo passa a executar **outro** processo |

A distinção entre preempções e trocas de contexto importa: na Prioridade
preemptiva com 1 núcleo há 189 preempções, mas só 7 trocas efetivas, porque o
processo mais prioritário volta logo ao núcleo.

A latência de RAM e de disco **não** altera o relógio de escalonamento (decisão
do módulo multicore). Por isso ela aparece separada, na seção de memória do log.

## Uso

```bash
./simulador --nucleos 4 --escalonador rr --modo preemptivo --quantum 4 \
            --substituicao lru --quadros 8 --rotulo teste tests/job*.txt
```

Gera `log/teste_rr_preemptivo_q4_4nucleos_lru_8quadros.log` e acrescenta
linhas a `log/metricas.csv` e `log/processos.csv`. Use `--log nenhum` para não
gravar arquivos.

## Experimentos e gráficos

```bash
make experimentos   # log/experimentos/{metricas.csv, processos.csv, *.log}
make graficos       # docs/artigo/figuras/{fig_*.pdf, fig_*.png, tabela_*.tex}
```

- **E1:** 4 políticas × 2 modos × {1, 2, 4, 8} núcleos. O *baseline* single-core é
  FCFS não preemptivo com 1 núcleo, que equivale à execução sequencial da versão anterior.
- **E2:** RR com quantum de 1 a 64, em 1 e 4 núcleos.
- **E3:** FIFO × LRU com 4 a 32 quadros (RR q=4, 4 núcleos).

## Artigo no Overleaf

1. Crie um projeto a partir do template oficial *IEEE Conference Template*.
2. Envie todo o conteúdo de `docs/artigo/` (incluindo a pasta `figuras/`) e
   defina `main.tex` como documento principal.
3. As seções dos integrantes 1 e 4 devem se chamar `secao_memoria.tex` e
   `secao_escalonamento.tex`. Enquanto não existirem, o `main.tex` as pula
   automaticamente.
4. Preencha os nomes dos autores no `\author{...}` do `main.tex`.
