#ifndef BATCH_MANAGER_HPP
#define BATCH_MANAGER_HPP

#include "../src/memory/replacement.hpp"
#include "../src/scheduler/scheduler.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct ConfiguracaoLote {
    std::size_t nucleos = 2;
    uint32_t quantum = 0;
    PoliticaSubstituicao substituicao = PoliticaSubstituicao::FIFO;
    uint16_t quadros = TOTAL_BLOCOS_USUARIO;
    PoliticaEscalonamento escalonamento = PoliticaEscalonamento::FCFS;
    std::vector<int> prioridades; // Uma por arquivo; menor numero = maior prioridade.
    bool rastrear = false;
};

class BatchManager {
public:
    static void executarLote(const std::vector<std::string>& listaArquivosJobs,
                             const ConfiguracaoLote& configuracao = {});
};

#endif // BATCH_MANAGER_HPP
