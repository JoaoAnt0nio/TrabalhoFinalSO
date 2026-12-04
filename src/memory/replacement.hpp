#ifndef REPLACEMENT_HPP
#define REPLACEMENT_HPP

#include "../defines.hpp"
#include <cstdint>
#include <iostream>
#include <string>

// Substituicao de blocos (FIFO / LRU) e swap em disco.
// Liga na MMU por callbacks: quando falta quadro livre a MMU pede uma vitima,
// e depois de mapear um bloco avisa a gente pra trazer o conteudo do swap.
// Cada leitura/escrita no disco custa 50 ciclos (ClockCore::tickDisco).

enum class PoliticaSubstituicao { FIFO, LRU };

struct EstatisticasSubstituicao {
    uint32_t acessos          = 0;
    uint32_t pageHits         = 0;
    uint32_t pageFaults       = 0;
    uint32_t substituicoes    = 0;
    uint32_t swapOuts         = 0; // blocos gravados no disco
    uint32_t swapIns          = 0; // blocos lidos de volta do disco
    uint32_t acessosDisco     = 0;
    uint64_t ciclosPenalidade = 0;
    double   taxaPageFault    = 0; // pageFaults / acessos
};

class GerenciadorSubstituicao {
public:
    static constexpr uint32_t CICLOS_POR_ACESSO_DISCO = 50;

    // Chamar antes de carregar os jobs. Ja reinicia a MMU.
    // quadrosUsuario pequeno = memoria cheia mais rapido (pra testar substituicao).
    static void configurar(PoliticaSubstituicao politica,
                           uint16_t quadrosUsuario = TOTAL_BLOCOS_USUARIO);
    static void desativar();

    static PoliticaSubstituicao obterPolitica() noexcept;
    static uint16_t obterQuadrosUsuario() noexcept;

    static EstatisticasSubstituicao obterEstatisticas();
    static void zerarEstatisticas();
    static void imprimirEstatisticas(std::ostream& out = std::cout); // pode passar um ofstream pro log

    static bool blocoNoSwap(int pid, uint16_t blocoLogico);
    static std::size_t blocosNoSwap();

    static std::string nomePolitica(PoliticaSubstituicao politica);
    static bool interpretarPolitica(const std::string& texto, PoliticaSubstituicao& saida); // "fifo" / "lru"

private:
    // callbacks registrados na MMU
    static int  aoFaltarQuadro(int pidSolicitante, uint16_t blocoLogico);
    static void aoCarregarBloco(int pid, uint16_t blocoLogico, uint16_t quadroFisico);
    static void aoLiberarProcesso(int pid);

    static int escolherVitimaFIFO();
    static int escolherVitimaLRU();
    static void cobrarAcessoDisco();
};

#endif
