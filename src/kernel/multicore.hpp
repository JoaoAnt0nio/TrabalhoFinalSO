#ifndef MULTICORE_HPP
#define MULTICORE_HPP

#include "../cpu/cpu.hpp"
#include "pcb.hpp"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

class Multicore {
public:
    // Lote fechado. O chamador carrega os espaços de endereçamento antes do primeiro ciclo.
    Multicore(std::size_t quantidadeNucleos, std::vector<PCB> processos);

    std::size_t quantidadeNucleos() const noexcept;
    const std::vector<PCB>& processos() const noexcept;
    std::optional<std::size_t> processoEmExecucao(std::size_t nucleo) const;
    uint64_t cicloAtual() const noexcept;
    uint64_t ciclosAtivos(std::size_t nucleo) const;

    // Processo é o índice no vetor de PCBs. Quantum zero desativa a preempção.
    void despachar(std::size_t nucleo, std::size_t processo, uint32_t quantum = 0);

    // Executa um passo por núcleo ocupado. Retorna os índices dos processos que
    // deixaram seus núcleos, em ordem crescente de núcleo. Consulte o estado de
    // cada PCB para reenfileirar ou liberar sua memória.
    std::vector<std::size_t> avancarCiclo();

private:
    struct EstadoNucleo {
        std::optional<std::size_t> processo;
        uint64_t ciclosAtivos = 0;
    };

    std::vector<CPU> nucleos;
    std::vector<EstadoNucleo> estadosNucleos;
    std::vector<PCB> pcbs;
    uint64_t ciclo = 0;
};

#endif // MULTICORE_HPP
