#ifndef BATCH_MANAGER_HPP
#define BATCH_MANAGER_HPP

#include "../src/memory/replacement.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct ConfiguracaoLote {
    std::size_t nucleos = 2;
    uint32_t quantum = 0;
    PoliticaSubstituicao substituicao = PoliticaSubstituicao::FIFO;
    uint16_t quadros = TOTAL_BLOCOS_USUARIO;
};

class BatchManager {
public:
    static void executarLote(const std::vector<std::string>& listaArquivosJobs,
                             const ConfiguracaoLote& configuracao = {});
};

#endif // BATCH_MANAGER_HPP
