#include "replacement.hpp"

#include "../memory.hpp"
#include "../../loader/clock_core.hpp"
#include "../../loader/metrics.hpp"

#include <array>
#include <cctype>
#include <iomanip>
#include <limits>
#include <map>
#include <utility>

namespace {

using ChaveSwap  = std::pair<int, uint16_t>;        // (pid, bloco logico)
using BlocoDados = std::array<uint16_t, TAM_BLOCO>;

PoliticaSubstituicao politicaAtual = PoliticaSubstituicao::FIFO;
uint16_t quadrosUsuarioAtual       = TOTAL_BLOCOS_USUARIO;

// Ordem em que cada quadro recebeu seu bloco. Nao da pra usar o clock aqui
// porque o loader carrega varios blocos no mesmo ciclo.
std::array<uint64_t, TOTAL_BLOCOS_RAM> ordemCarga{};
uint64_t contadorCarga = 0;

std::map<ChaveSwap, BlocoDados> areaSwap;

EstatisticasSubstituicao est;
uint32_t baseHitsMMU   = 0;
uint32_t baseFaultsMMU = 0;

inline uint16_t primeiroQuadro() { return PRIMEIRO_BLOCO_USER; }
inline uint16_t fimQuadros() {
    return static_cast<uint16_t>(PRIMEIRO_BLOCO_USER + quadrosUsuarioAtual);
}

} // namespace

void GerenciadorSubstituicao::configurar(PoliticaSubstituicao politica, uint16_t quadrosUsuario) {
    if (quadrosUsuario == 0 || quadrosUsuario > TOTAL_BLOCOS_USUARIO) {
        quadrosUsuario = TOTAL_BLOCOS_USUARIO;
    }
    politicaAtual       = politica;
    quadrosUsuarioAtual = quadrosUsuario;

    ordemCarga.fill(0);
    contadorCarga = 0;
    areaSwap.clear();

    MMU::inicializar(quadrosUsuario);
    MMU::definirPoliticaSubstituicao(&GerenciadorSubstituicao::aoFaltarQuadro);
    MMU::definirGanchosSubstituicao(&GerenciadorSubstituicao::aoCarregarBloco,
                                    &GerenciadorSubstituicao::aoLiberarProcesso);
    zerarEstatisticas();
}

void GerenciadorSubstituicao::desativar() {
    MMU::definirPoliticaSubstituicao(nullptr);
    MMU::definirGanchosSubstituicao(nullptr, nullptr);
    areaSwap.clear();
}

PoliticaSubstituicao GerenciadorSubstituicao::obterPolitica() noexcept { return politicaAtual; }

uint16_t GerenciadorSubstituicao::obterQuadrosUsuario() noexcept { return quadrosUsuarioAtual; }

// FIFO: sai o bloco que entrou primeiro na RAM
int GerenciadorSubstituicao::escolherVitimaFIFO() {
    int vitima = -1;
    uint64_t maisAntigo = std::numeric_limits<uint64_t>::max();

    for (uint16_t q = primeiroQuadro(); q < fimQuadros(); ++q) {
        const QuadroFisicoInfo& info = MMU::obterQuadroFisico(q);
        if (!info.ocupado || info.reservadoSO || info.pidDono <= 0) continue;
        if (ordemCarga[q] < maisAntigo) {
            maisAntigo = ordemCarga[q];
            vitima = q;
        }
    }
    return vitima;
}

// LRU: sai o bloco com o ultimoAcesso mais antigo (a MMU atualiza a cada acesso).
// Se empatar, desempata pela ordem de carga.
int GerenciadorSubstituicao::escolherVitimaLRU() {
    int vitima = -1;
    uint32_t menorAcesso = std::numeric_limits<uint32_t>::max();
    uint64_t menorOrdem  = std::numeric_limits<uint64_t>::max();

    for (uint16_t q = primeiroQuadro(); q < fimQuadros(); ++q) {
        const QuadroFisicoInfo& info = MMU::obterQuadroFisico(q);
        if (!info.ocupado || info.reservadoSO || info.pidDono <= 0) continue;
        if (info.ultimoAcesso < menorAcesso ||
            (info.ultimoAcesso == menorAcesso && ordemCarga[q] < menorOrdem)) {
            menorAcesso = info.ultimoAcesso;
            menorOrdem  = ordemCarga[q];
            vitima = q;
        }
    }
    return vitima;
}

// Memoria cheia: escolhe a vitima e salva ela no swap se precisar.
// So grava se o bloco foi modificado ou se ainda nao tem copia no disco.
int GerenciadorSubstituicao::aoFaltarQuadro(int /*pidSolicitante*/, uint16_t /*blocoLogico*/) {
    const int vitima = (politicaAtual == PoliticaSubstituicao::LRU) ? escolherVitimaLRU()
                                                                    : escolherVitimaFIFO();
    if (vitima < 0) {
        return -1;
    }

    const QuadroFisicoInfo& info = MMU::obterQuadroFisico(static_cast<uint16_t>(vitima));
    const ChaveSwap chave{info.pidDono, info.blocoLogico};
    const EntradaTabelaBlocos entrada = MMU::obterEntradaBloco(info.pidDono, info.blocoLogico);

    const bool semCopiaNoDisco = (areaSwap.find(chave) == areaSwap.end());
    if (entrada.modificado || semCopiaNoDisco) {
        BlocoDados& destino = areaSwap[chave];
        const uint16_t base = MMU::comporEnderecoFisico(static_cast<uint16_t>(vitima), 0);
        for (uint16_t off = 0; off < TAM_BLOCO; ++off) {
            destino[off] = RAM[base + off];
        }
        est.swapOuts++;
        cobrarAcessoDisco();
    }

    est.substituicoes++;
    return vitima; // a MMU marca a entrada antiga como ausente e mapeia o bloco novo
}

// Bloco acabou de ser mapeado (quadro ja zerado). Se ele estava no swap, traz de volta.
// A copia continua no disco, entao se o bloco nao for alterado nao precisa gravar de novo.
void GerenciadorSubstituicao::aoCarregarBloco(int pid, uint16_t blocoLogico, uint16_t quadroFisico) {
    if (quadroFisico >= TOTAL_BLOCOS_RAM) return;

    ordemCarga[quadroFisico] = ++contadorCarga;

    auto it = areaSwap.find(ChaveSwap{pid, blocoLogico});
    if (it != areaSwap.end()) {
        const uint16_t base = MMU::comporEnderecoFisico(quadroFisico, 0);
        for (uint16_t off = 0; off < TAM_BLOCO; ++off) {
            RAM[base + off] = it->second[off];
        }
        est.swapIns++;
        cobrarAcessoDisco();
    }
}

// Processo terminou, descarta os blocos dele do swap
void GerenciadorSubstituicao::aoLiberarProcesso(int pid) {
    for (auto it = areaSwap.begin(); it != areaSwap.end();) {
        if (it->first.first == pid) {
            it = areaSwap.erase(it);
        } else {
            ++it;
        }
    }
}

void GerenciadorSubstituicao::cobrarAcessoDisco() {
    // mesma contabilidade de disco do baseline (clock, contador global e metrica do job)
    ClockCore::tickDisco(1); // 50 ciclos
    MetricsTracker::registrarAcessoDisco();
    acessosDisco++;
    est.acessosDisco++;
    est.ciclosPenalidade += CICLOS_POR_ACESSO_DISCO;
}

EstatisticasSubstituicao GerenciadorSubstituicao::obterEstatisticas() {
    EstatisticasSubstituicao r = est;
    r.pageHits   = MMU::obterPageHits() - baseHitsMMU;
    r.pageFaults = MMU::obterPageFaults() - baseFaultsMMU;
    r.acessos    = r.pageHits + r.pageFaults;
    r.taxaPageFault = (r.acessos > 0) ? static_cast<double>(r.pageFaults) / r.acessos : 0.0;
    return r;
}

void GerenciadorSubstituicao::zerarEstatisticas() {
    est = EstatisticasSubstituicao{};
    baseHitsMMU   = MMU::obterPageHits();
    baseFaultsMMU = MMU::obterPageFaults();
}

void GerenciadorSubstituicao::imprimirEstatisticas(std::ostream& out) {
    const EstatisticasSubstituicao e = obterEstatisticas();
    out << "--- MEMORIA VIRTUAL (" << nomePolitica(politicaAtual) << ", "
        << quadrosUsuarioAtual << " quadros) ---\n"
        << "Acessos: " << e.acessos << "  Hits: " << e.pageHits
        << "  Page faults: " << e.pageFaults << '\n'
        << "Taxa de page fault: " << std::fixed << std::setprecision(2)
        << e.taxaPageFault * 100.0 << "%\n"
        << "Substituicoes: " << e.substituicoes << "  Swap-outs: " << e.swapOuts
        << "  Swap-ins: " << e.swapIns << '\n'
        << "Acessos ao disco (swap): " << e.acessosDisco
        << "  Ciclos de penalidade: " << e.ciclosPenalidade << '\n';
    out.unsetf(std::ios::floatfield);
}

bool GerenciadorSubstituicao::blocoNoSwap(int pid, uint16_t blocoLogico) {
    return areaSwap.find(ChaveSwap{pid, blocoLogico}) != areaSwap.end();
}

std::size_t GerenciadorSubstituicao::blocosNoSwap() { return areaSwap.size(); }

std::string GerenciadorSubstituicao::nomePolitica(PoliticaSubstituicao politica) {
    return (politica == PoliticaSubstituicao::LRU) ? "LRU" : "FIFO";
}

bool GerenciadorSubstituicao::interpretarPolitica(const std::string& texto, PoliticaSubstituicao& saida) {
    std::string t;
    for (char c : texto) t += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (t == "fifo") { saida = PoliticaSubstituicao::FIFO; return true; }
    if (t == "lru")  { saida = PoliticaSubstituicao::LRU;  return true; }
    return false;
}
