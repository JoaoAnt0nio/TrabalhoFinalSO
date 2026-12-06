#ifndef PCB_HPP
#define PCB_HPP

#include "../cpu/registers/register_bank.hpp"
#include <cstdint>
#include <cstddef>
#include <string>

enum class EstadoProcesso { PRONTO, EXECUTANDO, FINALIZADO };

struct PCB {
    int pid = 0;
    EstadoProcesso estado = EstadoProcesso::PRONTO;
    CPUContext contexto{};
    int prioridade = 0;
    uint32_t totalInstrucoes = 0;
    uint32_t quantumRestante = 0;
    uint64_t ciclosEspera = 0;
    uint64_t ciclosExecucao = 0;
    uint64_t cicloFinalizacao = 0;
    uint32_t acessosRAM = 0;
    uint32_t acessosDisco = 0;
    std::string erro{};
    std::size_t tamanhoCodigo = 0; // Estimativa estatica usada pelo SJN.
};

#endif // PCB_HPP
