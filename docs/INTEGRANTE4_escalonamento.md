# Integrante 4 — Escalonamento e preempção

## Compilação e testes

Requisitos: ambiente Linux (nativo, WSL ou contêiner), g++ com C++17 e Make.

```bash
make -j4
make test_scheduler
make test
```

No Windows com Docker Desktop aberto (modo Linux containers), execute no PowerShell do VS Code, na raiz do projeto:

```powershell
docker run --rm -it --mount "type=bind,source=$($PWD.Path),target=/app" -w /app gcc:14 bash
```

Dentro do contêiner, rode os comandos Linux acima. Se a imagem não incluir Make, execute `apt-get update && apt-get install -y make` dentro do contêiner. Use `exit` para sair. Arquivos da pasta montada persistem no Windows.

## Uso

```bash
./simulador --escalonador fcfs --modo nao-preemptivo --nucleos 2 --rastrear
./simulador --escalonador sjn --modo nao-preemptivo --nucleos 2 --rastrear
./simulador --escalonador rr --modo preemptivo --quantum 2 --nucleos 2 --rastrear
./simulador --escalonador prioridade --modo nao-preemptivo --prioridades 3,1,2 --nucleos 2 --rastrear
./simulador --escalonador prioridade --modo preemptivo --quantum 2 --prioridades 3,1,2 --nucleos 2 --rastrear
```

- Os três jobs padrão são usados quando nenhum caminho é informado. Caminhos personalizados podem ser passados no final do comando.
- `--prioridades` recebe uma prioridade inteira por arquivo, na ordem do lote (inclusive arquivos inválidos). Menor valor significa maior prioridade. Sem a opção, todos têm prioridade zero; empates usam a ordem da fila.
- `--rastrear` mostra despachos, preempções e finalizações com o ciclo simulado e PID (e núcleo no despacho). Não altera a política.
- `--quantum 0` desativa a preempção. Quantum positivo limita cada fatia a essa quantidade de passos do núcleo. `--modo preemptivo` usa quantum 2 se omitido; `--modo nao-preemptivo` exige quantum zero. RR sozinho usa quantum 2; `--quantum N` positivo sem política mantém a compatibilidade com o RR anterior.
- Todos os algoritmos podem ser comparados com e sem quantum. FCFS com quantum e reinserção ao final se comporta como RR; RR sem quantum se comporta como FCFS, não é um RR clássico. SJN com quantum reavalia o tamanho **original** do código a cada despacho (não é SRTF). Prioridade com quantum reavalia a prioridade fixa. Não há aging: em um lote fechado, tarefas longas/de menor prioridade podem esperar até que as preferidas terminem.
- A MMU, o swap e o salvamento/restauração de contexto continuam nos módulos dos integrantes 1–3. Os contadores do PCB e o formato anterior de `output.dat` foram preservados para o integrante 5. O tempo do quantum é medido em passos da CPU, não na contabilidade separada de latência de RAM/disco.

## Integração

O BatchManager carrega todo o lote antes do primeiro ciclo da máquina. Após carregar cada job, registra o tamanho de `job.instrucoes` e sua prioridade no PCB. O Scheduler mantém índices de PCBs prontos. A cada ciclo, despacha para núcleos livres, avança a máquina e reenfileira os processos preemptados em ordem de núcleo; os finalizados não retornam à fila. A máquina multicore existente é responsável por salvar/restaurar o contexto.

## Pseudocódigo de apoio ao artigo (não é o artigo completo)

```text
FCFS:       remover primeiro da fila
SJN:        remover primeiro processo com menor tamanhoCodigo
RR:         remover primeiro da fila; quantum positivo; reinserir no fim se preemptado
Prioridade: remover primeiro processo com menor prioridade numerica

carregar todos os jobs antes do ciclo 0
fila = indices de todos os PCBs validos
ENQUANTO houver processos nao finalizados:
    PARA cada nucleo livre em ordem crescente, enquanto fila nao vazia:
        p = selecionar(fila, politica)
        despachar(nucleo, p, quantum)   // restaura contexto
    liberados = avancarCiclo()         // salva contexto se necessario
    PARA cada p em liberados:
        SE p.estado == PRONTO: inserir p no fim da fila
        SENAO: desalocar memoria de p; decrementar restantes
```

## Testes adicionados

`tests/test_scheduler.cpp` verifica seleção, desempates e reinserção. `tests/test_scheduler_cli.sh` executa o simulador com três jobs determinísticos, as quatro políticas, 1 e 2 núcleos, ambos os modos e um único quadro de memória. Verifica finalização por HALT, primeiro despacho, existência/ausência de preempção, ordem completa de RR, determinismo e rejeição de parâmetros inválidos.
