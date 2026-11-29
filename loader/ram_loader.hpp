#ifndef RAM_LOADER_HPP
#define RAM_LOADER_HPP

#include "clock_types.hpp"
#include "../src/memory.hpp"
#include <cstdint>

/**
 * RAMLoader - Mapeamento e alocação de instruções e dados em blocos na RAM unificada (via MMU)
 * Integrante responsável: Integrante 1 (Gerenciamento de Memória - Modelo Tanenbaum)
 */
class RAMLoader {
public:
    /**
     * Fatia os endereços lógicos de código e dados do job em [Bloco | Offset] via MMU,
     * aloca quadros físicos livres na RAM unificada (a partir do Bloco Físico 8 = endereço 512)
     * e carrega o processo na memória principal.
     */
    static bool carregarNaRAM(const JobData& job, uint16_t* ram = RAM, uint32_t tamRam = TAM_RAM);
};

#endif // RAM_LOADER_HPP
