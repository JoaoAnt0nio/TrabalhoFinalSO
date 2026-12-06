#ifndef CLOCK_TYPES_HPP
#define CLOCK_TYPES_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include <utility>

/**
 * JobData - Estrutura que armazena os dados brutos de um Job lido do arquivo .txt
 */
struct JobData {
    int id;
    std::string nomeArquivo;
    std::vector<uint16_t> instrucoes;
    std::vector<std::pair<uint16_t, uint16_t>> variaveis; // {endereco_relativo, valor}
};

/**
 * JobMetrics - Estrutura consolidada com todas as métricas de execução de um Job
 */
struct JobMetrics {
    int idJob;
    std::string nomeJob;
    uint32_t instrucoesExecutadas;
    uint32_t acessosRAM;
    uint32_t acessosDisco;
    uint32_t clockTotal;
    uint16_t pcFinal;
    uint16_t irFinal;
    uint16_t registradores[8]; // Estado de R0 até R7
    bool erroKernel;
};

// Telemetria (Integrante 5). Tempos medidos em ciclos do escalonador; no lote
// fechado, todos os processos chegam em t = 0. Latencia de RAM/disco fica em
// TelemetriaMemoria.

struct TelemetriaProcesso {
    int pid = 0;
    std::string nome;
    int prioridade = 0;
    std::size_t tamanhoCodigo = 0;     // instrucoes no arquivo (criterio do SJN)
    uint32_t instrucoesExecutadas = 0;
    uint64_t chegada = 0;
    uint64_t primeiraExecucao = 0;
    uint64_t fim = 0;
    uint64_t espera = 0;               // ciclos em PRONTO
    uint64_t execucao = 0;
    uint32_t despachos = 0;
    uint32_t preempcoes = 0;
    bool erro = false;

    uint64_t retorno() const { return fim - chegada; }
    uint64_t resposta() const { return primeiraExecucao - chegada; }
};

struct TelemetriaNucleo {
    std::size_t id = 0;
    uint64_t ciclosAtivos = 0;
    uint64_t ciclosOciosos = 0;
    uint32_t despachos = 0;
    uint32_t trocasContexto = 0; // apenas quando entra outro processo
    double eficiencia = 0.0;     // Ek, em %
};

struct TelemetriaMemoria {
    uint32_t acessos = 0;
    uint32_t pageFaults = 0;
    uint32_t substituicoes = 0;
    uint32_t swapIns = 0;
    uint32_t swapOuts = 0;
    uint64_t ciclosPenalidadeDisco = 0;
    double taxaPageFault = 0.0;  // em %
};

struct TelemetriaSimulacao {
    std::string rotulo;
    std::string escalonador;
    std::string modo;
    uint32_t quantum = 0;
    std::size_t nucleos = 0;
    std::string substituicao;
    uint32_t quadros = 0;

    uint64_t ciclosTotais = 0;  // makespan
    std::size_t processos = 0;
    std::size_t processosConcluidos = 0;
    double tempoMedioEspera = 0.0;
    double tempoMedioRetorno = 0.0;
    double tempoMedioResposta = 0.0;
    double utilizacaoMediaCPU = 0.0;
    double throughput = 0.0;    // processos por ciclo
    uint32_t preempcoes = 0;
    uint32_t trocasContexto = 0;

    std::vector<TelemetriaProcesso> porProcesso;
    std::vector<TelemetriaNucleo> porNucleo;
    TelemetriaMemoria memoria;
};

#endif // CLOCK_TYPES_HPP
