# Simulador RISC 16-bits com Processamento Batch
![C++](https://img.shields.io/badge/Linguagem-C++-green.svg)
![Make](https://img.shields.io/badge/Compilacao-Make-orange)
  


--- 

Simulador de uma máquina **RISC de 16 bits**, desenvolvido em **C++17**
para a disciplina de Sistemas Operacionais.

O projeto implementa uma CPU modular, memória RAM, processamento em lote
(*batch*), loader, clock, métricas e execução de programas em Assembly.

### Características

-   Arquitetura RISC de 16 bits
-   8 registradores gerais (`R0`--`R7`)
-   Registradores `PC` e `IR`
-   Memória de 65.536 palavras de 16 bits
    -   Área protegida do sistema: `0x0000`--`0x01FF`
    -   Área de usuário a partir de `0x0200`
-   Lote fechado com execução em múltiplos núcleos e troca de contexto por quantum
-   Escalonamento FCFS, SJN, Round Robin e Prioridade, com ou sem preempção
-   Simulação de clock e acessos à RAM/disco
-   Estado final de cada job em `output.dat`
-   Logs de telemetria por simulação em `log/`: tempo médio de espera, retorno e
    resposta, utilização média da CPU, eficiência por núcleo e throughput global

### Documentação

- [Artigo IEEE (fonte LaTeX)](docs/artigo/main.tex)
- [Manual da Máquina — Assembly](docs/SO_ManualAssembly.pdf)
- [Substituição FIFO/LRU](docs/INTEGRANTE2_substituicao.md)
- [Escalonamento e preempção](docs/INTEGRANTE4_escalonamento.md)
- [Telemetria, logs e experimentos](docs/INTEGRANTE5_telemetria.md)


##  Estrutura

``` text
.
├── docs/           # Documentação e artigo (docs/artigo/)
├── loader/         # Batch, clock, parser, métricas, telemetria e logs
├── src/
│   ├── cpu/        # CPU, ULA, controle e registradores
│   ├── kernel/     # Núcleos, PCBs e troca de contexto
│   ├── scheduler/  # Políticas de escalonamento
│   └── memory.*    # Memória principal e MMU
├── tests/          # Testes, jobs, bateria experimental e gráficos
├── log/            # Logs e CSVs de métricas (gerado)
├── main.cpp
├── Makefile
├── output.dat
└── simulador
```


## Instruções

  Instrução     Opcode Descrição
  ----------- -------- ---------------------
  `LOAD`         `0x1` Carrega da memória
  `ADD`          `0x2` Soma
  `STORE`        `0x3` Armazena na memória
  `SUB`          `0x4` Subtração
  `AND`          `0x5` AND bit a bit
  `OR`           `0x6` OR bit a bit
  `BEQ`          `0x7` Desvio condicional
  `JUMP`         `0x8` Salto incondicional
  `HALT`         `0xF` Finaliza o Job


## Execução
Este projeto utiliza o **Make** para gerenciar o fluxo de build e testes.

### Compilar

``` bash
make
```

### Executar

``` bash
make run
```

Por padrão, o lote usa dois núcleos, fila por ordem de entrada e execução até
o `HALT`. Escolha `--nucleos 1` para executar com um núcleo ou informe um
`--quantum` positivo para reenfileirar um processo no fim de sua fatia.

```bash
./simulador --nucleos 2 --quantum 1 tests/job1_soma.txt tests/job2_vetor.txt tests/job3_loop.txt
./simulador --nucleos 2 --substituicao lru --quadros 1
```

Escolha também a política e o modo de execução:

```bash
./simulador --escalonador sjn --modo nao-preemptivo --nucleos 2
./simulador --escalonador rr --modo preemptivo --quantum 2 --nucleos 2
./simulador --escalonador prioridade --prioridades 3,1,2 --rastrear
```

Menor número significa maior prioridade. O SJN usa o tamanho original do código.
Para detalhes dos modos, parâmetros e testes, consulte
[Escalonamento e preempção](docs/INTEGRANTE4_escalonamento.md).

O total de ciclos multicore conta um passo por núcleo ocupado no mesmo ciclo.
O relatório por job registra separadamente o custo de acessos à RAM e ao disco.

### Métricas e logs

Ao fim de cada simulação, o terminal mostra o resumo das métricas e o simulador
grava:

- `log/<experimento>.log`: tabelas por processo, por núcleo e de memória, além das médias;
- `log/metricas.csv`: uma linha por simulação;
- `log/processos.csv`: uma linha por processo.

```bash
./simulador --nucleos 4 --escalonador rr --quantum 4 --rotulo teste tests/job*.txt
./simulador --log resultados/ ...   # outro diretorio
./simulador --log nenhum ...        # sem arquivos de log
```

### Experimentos e gráficos do artigo

```bash
make experimentos   # 58 simulacoes (Single-Core x Multicore) em log/experimentos/
make graficos       # figuras e tabelas em docs/artigo/figuras/ (Python 3 + pandas + matplotlib)
```

Detalhes em [Telemetria, logs e experimentos](docs/INTEGRANTE5_telemetria.md).

### Windows

O Makefile detecta o Windows e liga a `libstdc++` estaticamente (`-static`).
Sem isso, o `simulador.exe` pode carregar a DLL de outro programa no `PATH`
(por exemplo, a do Git) e encerrar com *Segmentation fault*.

### Testes
Para executar toda a suíte de testes:
``` bash
make test
```

Para executar testes de módulos específicos:
``` bash
make test_ula
make test_registers
make test_control_unit
make test_cpu
make test_memoria
make test_cpu_memoria
make test_multicore
make test_scheduler
make test_metricas
```

### Limpar
Para remover arquivos compilados e temporários:
``` bash
make clean
```

Para consultar todos os comandos disponíveis:

``` bash
make help
```

## Jobs

Os programas são arquivos `.txt` com instruções hexadecimais de 16 bits. Cada
processo começa no endereço lógico `0x0000`. A MMU usa o PID para mapear os
endereços lógicos aos quadros físicos de usuário, que começam em `0x0200`.

Exemplo:

``` text
100A
110B
2201
320C
F000

.data
0A 0005
0B 0007
0C 0000
```

Consulte o [Manual da Máquina --- Assembly](docs/SO_ManualAssembly.pdf)
para o formato completo dos programas e a codificação das instruções.

O lote padrão (`make run`) usa `job1` a `job3`. Os jobs `job4` a `job8`
estressam os núcleos e a memória: `job4` é longo e limitado por CPU, `job5` e
`job8` percorrem quatro blocos lógicos, `job6` tem o maior código sem laços e
`job7` é o mais curto.

## Colaboradores

 ![Contributors](https://readme-contribs.as93.net/contributors/msjujubr/OperationalSystem)


------------------------------------------------------------------------
