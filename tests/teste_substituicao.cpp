// Testes de substituicao FIFO/LRU e swap  (make test_substituicao)
#include "../src/memory.hpp"
#include "../src/memory/replacement.hpp"
#include "../loader/clock_core.hpp"
#include "../loader/clock_types.hpp"
#include "../loader/metrics.hpp"
#include "../loader/ram_loader.hpp"

#include <cassert>
#include <iostream>
#include <vector>

using namespace std;

namespace {

uint16_t endBloco(uint16_t bloco, uint16_t offset = 0) {
    return static_cast<uint16_t>((bloco << BITS_OFFSET) | offset);
}

// le os blocos da cadeia em ordem e retorna quantas faltas deu
uint32_t executarCadeia(PoliticaSubstituicao pol, uint16_t quadros, const vector<uint16_t>& cadeia) {
    GerenciadorSubstituicao::configurar(pol, quadros);
    for (uint16_t b : cadeia) {
        MMU::lerMemoriaProcesso(1, endBloco(b));
    }
    return GerenciadorSubstituicao::obterEstatisticas().pageFaults;
}

} // namespace

// Cadeia do Silberschatz com 3 quadros: o livro da FIFO = 15 e LRU = 12
void testeCadeiaClassica() {
    const vector<uint16_t> cadeia = {7, 0, 1, 2, 0, 3, 0, 4, 2, 3, 0, 3, 2, 1, 2, 0, 1, 7, 0, 1};
    const uint32_t fifo = executarCadeia(PoliticaSubstituicao::FIFO, 3, cadeia);
    const uint32_t lru  = executarCadeia(PoliticaSubstituicao::LRU, 3, cadeia);
    assert(fifo == 15);
    assert(lru == 12);
    cout << "OK: cadeia de referencia classica (3 quadros): FIFO=" << fifo << " LRU=" << lru << "\n";
}

// Anomalia de Belady: no FIFO, 3 quadros = 9 faltas e 4 quadros = 10. No LRU nao acontece.
void testeAnomaliaBelady() {
    const vector<uint16_t> cadeia = {1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5};
    const uint32_t fifo3 = executarCadeia(PoliticaSubstituicao::FIFO, 3, cadeia);
    const uint32_t fifo4 = executarCadeia(PoliticaSubstituicao::FIFO, 4, cadeia);
    const uint32_t lru3  = executarCadeia(PoliticaSubstituicao::LRU, 3, cadeia);
    const uint32_t lru4  = executarCadeia(PoliticaSubstituicao::LRU, 4, cadeia);
    assert(fifo3 == 9 && fifo4 == 10);
    assert(lru4 <= lru3);
    cout << "OK: anomalia de Belady no FIFO (3q=" << fifo3 << ", 4q=" << fifo4
         << ") e ausente no LRU (3q=" << lru3 << ", 4q=" << lru4 << ")\n";
}

// A entrou primeiro mas foi usado de novo: FIFO tira A, LRU tira B
void testeVitimaFifoVersusLru() {
    for (PoliticaSubstituicao pol : {PoliticaSubstituicao::FIFO, PoliticaSubstituicao::LRU}) {
        GerenciadorSubstituicao::configurar(pol, 3);
        MMU::lerMemoriaProcesso(1, endBloco(0)); // A
        MMU::lerMemoriaProcesso(1, endBloco(1)); // B
        MMU::lerMemoriaProcesso(1, endBloco(2)); // C
        MMU::lerMemoriaProcesso(1, endBloco(0)); // A (hit)
        MMU::lerMemoriaProcesso(1, endBloco(3)); // D, memoria cheia

        if (pol == PoliticaSubstituicao::FIFO) {
            assert(!MMU::blocoEstaPresente(1, 0));
            assert(MMU::blocoEstaPresente(1, 1));
        } else {
            assert(MMU::blocoEstaPresente(1, 0));
            assert(!MMU::blocoEstaPresente(1, 1));
        }
    }
    cout << "OK: FIFO expulsa o mais antigo; LRU expulsa o menos recentemente usado\n";
}

// 3 processos com 4 blocos cada em so 2 quadros: os dados tem que continuar certos
void testeIntegridadeDadosComSwap() {
    for (PoliticaSubstituicao pol : {PoliticaSubstituicao::FIFO, PoliticaSubstituicao::LRU}) {
        GerenciadorSubstituicao::configurar(pol, 2);

        for (int pid = 1; pid <= 3; ++pid) {
            for (uint16_t b = 0; b < 4; ++b) {
                for (uint16_t off = 0; off < TAM_BLOCO; off += 7) {
                    const uint16_t valor = static_cast<uint16_t>(pid * 1000 + b * 100 + off);
                    MMU::escreverMemoriaProcesso(pid, endBloco(b, off), valor);
                }
            }
        }
        for (int pid = 1; pid <= 3; ++pid) {
            for (uint16_t b = 0; b < 4; ++b) {
                for (uint16_t off = 0; off < TAM_BLOCO; off += 7) {
                    const uint16_t esperado = static_cast<uint16_t>(pid * 1000 + b * 100 + off);
                    assert(MMU::lerMemoriaProcesso(pid, endBloco(b, off)) == esperado);
                }
            }
        }
        const auto e = GerenciadorSubstituicao::obterEstatisticas();
        assert(e.swapOuts > 0 && e.swapIns > 0 && e.substituicoes > 0);
        assert(MMU::obterQuadrosUsuarioOcupados() <= 2);
    }
    cout << "OK: 3 processos x 4 blocos em 2 quadros: dados preservados pelo swap (FIFO e LRU)\n";
}

// Bloco limpo que ja esta no disco nao deve ser gravado de novo
void testeDirtyBitEvitaEscritaDesnecessaria() {
    GerenciadorSubstituicao::configurar(PoliticaSubstituicao::FIFO, 1);
    MMU::escreverMemoriaProcesso(1, endBloco(0), 0xABCD);
    MMU::lerMemoriaProcesso(1, endBloco(1)); // tira o 0 (sujo, grava)
    MMU::lerMemoriaProcesso(1, endBloco(0)); // tira o 1 (sem copia, grava) e traz o 0
    auto e1 = GerenciadorSubstituicao::obterEstatisticas();
    assert(e1.swapOuts == 2 && e1.swapIns == 1);

    MMU::lerMemoriaProcesso(1, endBloco(1)); // tira o 0, agora limpo -> nao grava
    auto e2 = GerenciadorSubstituicao::obterEstatisticas();
    assert(e2.swapOuts == 2);
    assert(e2.swapIns == 2);
    assert(MMU::lerMemoriaProcesso(1, endBloco(0)) == 0xABCD);
    cout << "OK: dirty bit evita swap-out de bloco limpo que ja esta no disco\n";
}

// Cada swap in/out custa 50 ciclos
void testePenalidadeDisco() {
    GerenciadorSubstituicao::configurar(PoliticaSubstituicao::LRU, 1);
    ClockCore::reset();
    MetricsTracker::iniciarJob(1, "teste");
    const int discoAntes = acessosDisco;

    MMU::escreverMemoriaProcesso(1, endBloco(0), 1); // bloco novo, nao vai pro disco
    MMU::escreverMemoriaProcesso(1, endBloco(1), 2); // swap-out do 0
    MMU::lerMemoriaProcesso(1, endBloco(0));         // swap-out do 1 e swap-in do 0

    const auto e = GerenciadorSubstituicao::obterEstatisticas();
    assert(e.acessosDisco == 3);
    assert(e.ciclosPenalidade == 3u * GerenciadorSubstituicao::CICLOS_POR_ACESSO_DISCO);
    assert(ClockCore::getCycles() == 150);
    assert(acessosDisco - discoAntes == 3);
    assert(MetricsTracker::obterMetricas().acessosDisco == 3); // aparece no relatorio do job
    assert(e.pageFaults == 3 && e.pageHits == 0);
    cout << "OK: penalidade de disco (3 acessos = 150 ciclos) e taxa de page fault = "
         << e.taxaPageFault << "\n";
}

// Quando o processo e desalocado, os blocos dele saem do swap
void testeLiberacaoProcesso() {
    GerenciadorSubstituicao::configurar(PoliticaSubstituicao::FIFO, 1);
    MMU::escreverMemoriaProcesso(1, endBloco(0), 11);
    MMU::escreverMemoriaProcesso(2, endBloco(0), 22); // tira o bloco do pid 1
    assert(GerenciadorSubstituicao::blocoNoSwap(1, 0));
    MMU::desalocarProcesso(1);
    assert(!GerenciadorSubstituicao::blocoNoSwap(1, 0));
    assert(GerenciadorSubstituicao::blocosNoSwap() == 0);
    cout << "OK: desalocar processo descarta seus blocos da area de swap\n";
}

// Carregando 3 jobs pelo RAMLoader com so 2 quadros
void testeIntegracaoRamLoader() {
    GerenciadorSubstituicao::configurar(PoliticaSubstituicao::FIFO, 2);
    for (int pid = 1; pid <= 3; ++pid) {
        JobData job;
        job.id = pid;
        job.nomeArquivo = "job_teste";
        job.instrucoes = {static_cast<uint16_t>(0x1000 + pid), 0xF000};
        job.variaveis = {{0x0A, static_cast<uint16_t>(pid * 5)}};
        assert(RAMLoader::carregarNaRAM(job));
    }
    // o job 1 saiu da RAM quando o 3 foi carregado, tem que voltar do swap
    assert(!MMU::blocoEstaPresente(1, 0));
    assert(MMU::lerMemoriaProcesso(1, 0) == 0x1001);
    assert(MMU::lerMemoriaProcesso(1, 0x0A) == 5);
    assert(MMU::lerMemoriaProcesso(3, 1) == 0xF000);
    cout << "OK: RAMLoader + substituicao: job expulso volta intacto do swap\n";
}

void testeRamLoaderPreservaDadoAposNovaExpulsao() {
    for (PoliticaSubstituicao pol : {PoliticaSubstituicao::FIFO, PoliticaSubstituicao::LRU}) {
        GerenciadorSubstituicao::configurar(pol, 1);
        const JobData job{1, "job_teste", {0xF000}, {{0x40, 11}, {0x0A, 22}, {0x80, 33}}};
        const int acessosRamAntes = acessosMemoria;

        // O bloco de código retorna do swap para receber o dado 0x0A e sai outra vez.
        assert(RAMLoader::carregarNaRAM(job));
        assert(acessosMemoria == acessosRamAntes);
        assert(MMU::obterPageHits() == 0 && MMU::obterPageFaults() == 0);
        assert(!MMU::blocoEstaPresente(1, 0));
        assert(MMU::lerMemoriaProcesso(1, 0) == 0xF000);
        assert(MMU::lerMemoriaProcesso(1, 0x0A) == 22);
    }
    cout << "OK: RAMLoader preserva dado escrito em bloco que volta do swap (FIFO e LRU)\n";
}

int main() {
    testeCadeiaClassica();
    testeAnomaliaBelady();
    testeVitimaFifoVersusLru();
    testeIntegridadeDadosComSwap();
    testeDirtyBitEvitaEscritaDesnecessaria();
    testePenalidadeDisco();
    testeLiberacaoProcesso();
    testeIntegracaoRamLoader();
    testeRamLoaderPreservaDadoAposNovaExpulsao();
    GerenciadorSubstituicao::imprimirEstatisticas();
    GerenciadorSubstituicao::desativar();
    cout << "Todos os testes de substituicao (FIFO/LRU) passaram!\n";
    return 0;
}
