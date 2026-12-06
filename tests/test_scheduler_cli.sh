#!/bin/sh
# Executa o simulador real em um diretorio temporario, sem alterar output.dat do usuario.
set -eu
simulador="$(pwd)/simulador"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cd "$tmp"
printf '2000\n2000\n2000\nF000\n' > longo.txt
printf 'F000\n' > curto.txt
printf '2000\nF000\n' > medio.txt
rodar() {
    "$simulador" --rastrear --prioridades 2,3,1 "$@" longo.txt curto.txt medio.txt > saida 2> erros
    test ! -s erros
    test "$(grep -c ' finalizado$' saida)" = 3
    test "$(grep -c 'IR: 0xF000' saida)" = 3
}
for algoritmo in fcfs sjn rr prioridade; do
    for nucleos in 1 2; do
        for modo in nao-preemptivo preemptivo; do
            rodar --escalonador "$algoritmo" --nucleos "$nucleos" --modo "$modo" --quadros 1
            case "$algoritmo" in
                fcfs|rr) primeiro=1;;
                sjn) primeiro=2;;
                prioridade) primeiro=3;;
            esac
            grep -q "^\[ESC\] t=0 core=0 pid=$primeiro despacho$" saida
            if [ "$modo" = nao-preemptivo ]; then
                ! grep -q ' preempcao$' saida
            else
                grep -q ' preempcao$' saida
            fi
            if [ "$nucleos" = 2 ]; then
                grep -q '^\[ESC\] t=0 core=1 .* despacho$' saida
            fi
        done
    done
done
rodar --escalonador rr --nucleos 1 --quantum 1
ordem=$(sed -n 's/^\[ESC\].* pid=\([0-9]*\) despacho$/\1/p' saida | tr '\n' ' ')
test "$ordem" = '1 2 3 1 3 1 1 '
# Reproducibilidade do rastro, com as mesmas entradas e parametros.
cp saida anterior
rodar --escalonador rr --nucleos 1 --quantum 1
cmp saida anterior
rodar --quantum 1 --nucleos 1
grep -q 'escalonamento RR' saida
if "$simulador" --escalonador invalido >/dev/null 2>&1; then exit 1; fi
if "$simulador" --modo preemptivo --quantum 0 >/dev/null 2>&1; then exit 1; fi
if "$simulador" --modo nao-preemptivo --quantum 1 >/dev/null 2>&1; then exit 1; fi
if "$simulador" --prioridades 1 longo.txt curto.txt >/dev/null 2>&1; then exit 1; fi
if "$simulador" --prioridades 1, >/dev/null 2>&1; then exit 1; fi
echo 'CLI: 16 combinacoes, RR, determinismo e parametros invalidos OK'
