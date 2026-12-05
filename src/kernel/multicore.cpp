#include "multicore.hpp"

#include "../memory.hpp"
#include <exception>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace {
constexpr uint32_t LIMITE_INSTRUCOES_POR_PROCESSO = 1'000'000;
}

Multicore::Multicore(std::size_t quantidadeNucleos, std::vector<PCB> processos)
    : nucleos(quantidadeNucleos), estadosNucleos(quantidadeNucleos), pcbs(std::move(processos)) {
    if (nucleos.empty()) {
        throw std::invalid_argument("A simulacao precisa de pelo menos um nucleo");
    }

    std::unordered_set<int> pids;
    for (const PCB& pcb : pcbs) {
        if (pcb.pid <= 0 || !pids.insert(pcb.pid).second || pcb.estado != EstadoProcesso::PRONTO) {
            throw std::invalid_argument("O lote inicial exige processos prontos com PIDs positivos e unicos");
        }
    }
}

std::size_t Multicore::quantidadeNucleos() const noexcept {
    return nucleos.size();
}

const std::vector<PCB>& Multicore::processos() const noexcept {
    return pcbs;
}

std::optional<std::size_t> Multicore::processoEmExecucao(std::size_t nucleo) const {
    return estadosNucleos.at(nucleo).processo;
}

uint64_t Multicore::cicloAtual() const noexcept {
    return ciclo;
}

uint64_t Multicore::ciclosAtivos(std::size_t nucleo) const {
    return estadosNucleos.at(nucleo).ciclosAtivos;
}

void Multicore::despachar(std::size_t nucleo, std::size_t processo, uint32_t quantum) {
    EstadoNucleo& estadoNucleo = estadosNucleos.at(nucleo);
    PCB& pcb = pcbs.at(processo);
    if (estadoNucleo.processo || pcb.estado != EstadoProcesso::PRONTO) {
        throw std::logic_error("O despacho exige um nucleo livre e um processo pronto");
    }

    nucleos[nucleo].carregarContexto(pcb.pid, pcb.contexto);
    pcb.estado = EstadoProcesso::EXECUTANDO;
    pcb.quantumRestante = quantum;
    estadoNucleo.processo = processo;
}

std::vector<std::size_t> Multicore::avancarCiclo() {
    std::vector<std::size_t> liberados;
    ++ciclo;
    for (PCB& pcb : pcbs) {
        if (pcb.estado == EstadoProcesso::PRONTO) {
            ++pcb.ciclosEspera;
        }
    }

    for (std::size_t i = 0; i < quantidadeNucleos(); ++i) {
        EstadoNucleo& estadoNucleo = estadosNucleos[i];
        if (!estadoNucleo.processo) {
            continue;
        }

        CPU& cpu = nucleos[i];
        PCB& pcb = pcbs[*estadoNucleo.processo];
        const int ramAntes = acessosMemoria;
        const int discoAntes = acessosDisco;
        const bool preemptivo = pcb.quantumRestante > 0;
        ++pcb.ciclosExecucao;
        ++estadoNucleo.ciclosAtivos;

        try {
            cpu.step();
            ++pcb.totalInstrucoes;
            if (preemptivo) {
                --pcb.quantumRestante;
            }
        } catch (const std::exception& erro) {
            pcb.erro = erro.what();
        }
        pcb.acessosRAM += acessosMemoria - ramAntes;
        pcb.acessosDisco += acessosDisco - discoAntes;

        if (!cpu.isHalted() && pcb.totalInstrucoes >= LIMITE_INSTRUCOES_POR_PROCESSO) {
            pcb.erro = "Limite de instrucoes atingido sem HALT";
        }
        if (cpu.isHalted() || !pcb.erro.empty()) {
            pcb.estado = EstadoProcesso::FINALIZADO;
            pcb.cicloFinalizacao = ciclo;
        } else if (preemptivo && pcb.quantumRestante == 0) {
            pcb.estado = EstadoProcesso::PRONTO;
        } else {
            continue;
        }

        pcb.quantumRestante = 0;
        pcb.contexto = cpu.getRegisterBank().getContext();
        liberados.push_back(*estadoNucleo.processo);
        estadoNucleo.processo.reset();
    }

    return liberados;
}
