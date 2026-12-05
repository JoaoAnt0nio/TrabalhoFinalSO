#include "loader/ram_loader.hpp"
#include "src/kernel/multicore.hpp"
#include "src/memory/replacement.hpp"

#include <cassert>
#include <stdexcept>
#include <vector>

namespace {

void testarMigracaoComQuantum() {
    GerenciadorSubstituicao::configurar(PoliticaSubstituicao::FIFO, 2);

    std::vector<uint16_t> codigo(65);
    codigo[0] = 0x100A;  // LOAD R0, [0x0A]
    codigo[1] = 0x300B;  // STORE R0, [0x0B]
    codigo[2] = 0x7004;  // BEQ R0, R0, 0x04
    codigo[3] = 0x9000;  // Só seria executado se o BEQ falhasse
    codigo[4] = 0x8040;  // JUMP para o bloco lógico 1
    codigo[64] = 0xF000;
    assert(RAMLoader::carregarNaRAM({1, "a", codigo, {{0x0A, 7}}}));
    assert(RAMLoader::carregarNaRAM({2, "b", codigo, {{0x0A, 42}}}));

    Multicore maquina(2, {PCB{1}, PCB{2}});
    maquina.despachar(0, 0, 1);
    try {
        maquina.despachar(1, 0, 1);
        assert(false && "Um PCB so pode executar em um nucleo por vez");
    } catch (const std::logic_error&) {
    }
    maquina.despachar(1, 1, 1);
    assert((maquina.avancarCiclo() == std::vector<std::size_t>{0, 1}));
    assert(maquina.processos()[0].contexto.PC == 1);
    assert(maquina.processos()[0].contexto.IR == 0x100A);
    assert(maquina.processos()[0].contexto.R[0] == 7);
    assert(maquina.processos()[1].contexto.R[0] == 42);

    for (int passo = 0; passo < 4; ++passo) {
        // A primeira retomada ocorre em núcleos diferentes dos usados no LOAD.
        maquina.despachar(0, 1, 1);
        maquina.despachar(1, 0, 1);
        assert((maquina.avancarCiclo() == std::vector<std::size_t>{1, 0}));
    }

    assert(maquina.cicloAtual() == 5);
    assert(maquina.ciclosAtivos(0) == 5);
    assert(maquina.ciclosAtivos(1) == 5);
    for (const PCB& pcb : maquina.processos()) {
        assert(pcb.estado == EstadoProcesso::FINALIZADO);
        assert(pcb.totalInstrucoes == 5);
        assert(pcb.ciclosExecucao == 5 && pcb.ciclosEspera == 0);
        assert(pcb.cicloFinalizacao == 5);
        assert(pcb.contexto.PC == 65 && pcb.contexto.IR == 0xF000);
        assert(pcb.erro.empty());
    }
    assert(LerMemoriaProcesso(1, 0x0B) == 7);
    assert(LerMemoriaProcesso(2, 0x0B) == 42);
    assert(GerenciadorSubstituicao::obterEstatisticas().swapIns > 0);
}

void testarExecucaoSemQuantumEFalhaIsolada() {
    GerenciadorSubstituicao::configurar(PoliticaSubstituicao::LRU);
    assert(RAMLoader::carregarNaRAM({1, "invalido", {0x9000}, {}}));
    assert(RAMLoader::carregarNaRAM({2, "longo", {0x100A, 0xF000}, {{0x0A, 5}}}));
    assert(RAMLoader::carregarNaRAM({3, "curto", {0xF000}, {}}));

    Multicore maquina(2, {PCB{1}, PCB{2}, PCB{3}});
    maquina.despachar(0, 0);
    maquina.despachar(1, 1);
    assert((maquina.avancarCiclo() == std::vector<std::size_t>{0}));
    assert(!maquina.processos()[0].erro.empty());
    assert(maquina.processos()[0].totalInstrucoes == 0);
    assert(maquina.processos()[1].estado == EstadoProcesso::EXECUTANDO);
    assert(maquina.processos()[2].ciclosEspera == 1);

    maquina.despachar(0, 2, 1);
    assert((maquina.avancarCiclo() == std::vector<std::size_t>{2, 1}));
    assert(maquina.processos()[1].totalInstrucoes == 2);
    assert(maquina.processos()[1].contexto.R[0] == 5);
    assert(maquina.processos()[2].totalInstrucoes == 1);
    assert(maquina.processos()[2].cicloFinalizacao == 2);
}

} // namespace

int main() {
    testarMigracaoComQuantum();
    testarExecucaoSemQuantumEFalhaIsolada();
}
