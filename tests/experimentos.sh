#!/bin/sh
# Bateria de experimentos do artigo (Integrante 5).
# Uso: sh tests/experimentos.sh ./simulador log/experimentos
# O baseline single-core e o FCFS nao preemptivo com 1 nucleo.
set -eu

simulador=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
mkdir -p "$2"
saida=$(cd "$2" && pwd)
raiz=$(pwd)

rm -f "$saida"/*.log "$saida"/metricas.csv "$saida"/processos.csv

# Executa em pasta temporaria para preservar o output.dat do projeto.
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/jobs"
cp "$raiz"/tests/job*.txt "$tmp/jobs/"
cd "$tmp"

JOBS="jobs/job1_soma.txt jobs/job2_vetor.txt jobs/job3_loop.txt jobs/job4_cpu_longo.txt
      jobs/job5_memoria.txt jobs/job6_codigo_longo.txt jobs/job7_curto.txt jobs/job8_memoria_vetor.txt"
# Menor numero = maior prioridade. O job4 (o mais longo) recebe a maior
# prioridade de proposito, para evidenciar o efeito comboio.
PRIORIDADES=4,3,5,1,2,6,7,8

total=0
rodar() {
    # shellcheck disable=SC2086
    "$simulador" --log "$saida" --prioridades "$PRIORIDADES" "$@" $JOBS > /dev/null
    total=$((total + 1))
}

echo "==> E1: politicas x modos x nucleos"
for nucleos in 1 2 4 8; do
    for esc in fcfs sjn prioridade; do
        rodar --rotulo escalonamento --escalonador "$esc" --modo nao-preemptivo --nucleos "$nucleos"
        rodar --rotulo escalonamento --escalonador "$esc" --modo preemptivo --quantum 4 --nucleos "$nucleos"
    done
    # RR sem quantum equivale ao FCFS; apenas o modo preemptivo e executado.
    rodar --rotulo escalonamento --escalonador rr --modo preemptivo --quantum 4 --nucleos "$nucleos"
done

echo "==> E2: variacao do quantum (RR)"
for nucleos in 1 4; do
    for q in 1 2 4 8 16 32 64; do
        rodar --rotulo quantum --escalonador rr --modo preemptivo --quantum "$q" --nucleos "$nucleos"
    done
done

echo "==> E3: FIFO x LRU com memoria escassa"
for subst in fifo lru; do
    for quadros in 4 6 8 10 12 16 24 32; do
        rodar --rotulo memoria --escalonador rr --modo preemptivo --quantum 4 --nucleos 4 \
              --substituicao "$subst" --quadros "$quadros"
    done
done

echo "==> $total simulacoes concluidas. Resultados em $2/metricas.csv"
