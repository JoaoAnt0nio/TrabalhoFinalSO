#include "../src/memory.hpp"
#include <cassert>
#include <iostream>
#include <stdexcept>

using namespace std;

void testeLeituraEscrita() {
    EscreverMemoria(600, 42);
    assert(LerMemoria(600) == 42);
    cout << "OK: leitura/escrita basica\n";
}

void testeIncrementoDoClock() {
    clockGlobal = 0;
    LerMemoria(600);
    EscreverMemoria(601, 1);
    assert(clockGlobal == 2); // 1 ciclo por acesso
    cout << "OK: clock incrementa corretamente\n";
}

void testeProtecaoLeitura() {
    bool lancou = false;
    try {
        LerMemoria(0);
    } catch (exception&) {
        lancou = true;
    }
    assert(lancou);
    cout << "OK: protecao de leitura na area do SO\n";
}

void testeProtecaoEscrita() {
    bool lancou = false;
    try {
        EscreverMemoria(511, 99);
    } catch (exception&) {
        lancou = true;
    }
    assert(lancou);
    cout << "OK: protecao de escrita na area do SO\n";
}

void testeEnderecoMaximo() {
    EscreverMemoria(65535, 123);
    assert(LerMemoria(65535) == 123);
    cout << "OK: endereco maximo (65535) funciona\n";
}

void testeLerDisco() {
    vector<uint16_t> disco = {10, 20, 30, 999};
    clockGlobal = 0;
    int idx = LerDisco(30, disco);
    assert(idx == 2);
    assert(clockGlobal == 150); // 50 ciclos x 3 posicoes percorridas (indices 0,1,2)
    cout << "OK: LerDisco encontra o dado e cobra o clock certo\n";
}

void testeLerDiscoNaoEncontrado() {
    vector<uint16_t> disco = {10, 20, 30};
    int idx = LerDisco(999, disco);
    assert(idx == -1);
    cout << "OK: LerDisco retorna -1 quando nao encontra\n";
}

// ============================================================================
// TESTES DA MMU (MODELO TANENBAUM - INTEGRANTE 1)
// ============================================================================

void testeFatiamentoDeBits() {
    // Endereço 0x0053 (83 decimal) = Bloco 1 (64), Offset 19 (0x13)
    uint16_t endLogico = 83;
    EnderecoFatiado fatia = MMU::fatiarEndereco(endLogico);
    assert(fatia.bloco == 1);
    assert(fatia.offset == 19);

    // Recomposição em um quadro físico (ex.: quadro 10 -> 10 * 64 + 19 = 659)
    uint16_t endFisico = MMU::comporEnderecoFisico(10, fatia.offset);
    assert(endFisico == 659);
    cout << "OK: fatiamento de bits [Bloco (10 bits) | Offset (6 bits)] e recomposicao\n";
}

void testeIsolamentoMultiplosProcessosMMU() {
    MMU::inicializar();

    // Processo 1 e Processo 2 escrevem no MESMO endereço lógico (0x000A),
    // mas devem cair em quadros físicos diferentes na RAM unificada!
    EscreverMemoriaProcesso(1, 0x000A, 1111);
    EscreverMemoriaProcesso(2, 0x000A, 2222);

    assert(LerMemoriaProcesso(1, 0x000A) == 1111);
    assert(LerMemoriaProcesso(2, 0x000A) == 2222);

    uint16_t endFisicoP1 = MMU::traduzirEndereco(1, 0x000A);
    uint16_t endFisicoP2 = MMU::traduzirEndereco(2, 0x000A);
    assert(endFisicoP1 != endFisicoP2);
    assert(endFisicoP1 >= OS_RESERVED_MEM);
    assert(endFisicoP2 >= OS_RESERVED_MEM);
    cout << "OK: isolamento de blocos entre multiplos processos na RAM unificada\n";
}

void testeProtecaoQuadrosSO() {
    MMU::inicializar();
    bool lancou = false;
    try {
        // Quadros 0..7 pertencem ao SO (0x0000 a 0x01FF)
        MMU::mapearBloco(1, 0, 3);
    } catch (exception&) {
        lancou = true;
    }
    assert(lancou);
    cout << "OK: MMU impede mapeamento de blocos de usuario nos quadros do SO (0..7)\n";
}

static int callbackSubstituicaoTeste(int /*pidSolicitante*/, uint16_t /*blocoLogico*/) {
    // Simula a escolha do primeiro quadro de usuário (PRIMEIRO_BLOCO_USER = 8) como vítima
    return PRIMEIRO_BLOCO_USER;
}

void testeLimiteQuadrosESubstituicaoCallback() {
    // Limita a memória de usuário a apenas 2 quadros físicos para testar esgotamento e substituição
    MMU::inicializar(2);
    assert(MMU::obterQuadrosUsuarioLivres() == 2);

    bool rejeitouQuadroForaDoLimite = false;
    try {
        MMU::mapearBloco(1, 0, PRIMEIRO_BLOCO_USER + 2);
    } catch (const out_of_range&) {
        rejeitouQuadroForaDoLimite = true;
    }
    assert(rejeitouQuadroForaDoLimite);
    assert(!MMU::blocoEstaPresente(1, 0));

    int q0 = MMU::alocarBloco(1, 0);
    int q1 = MMU::alocarBloco(1, 1);
    assert(q0 == PRIMEIRO_BLOCO_USER);
    assert(q1 == PRIMEIRO_BLOCO_USER + 1);
    assert(MMU::obterQuadrosUsuarioLivres() == 0);

    // Sem política de substituição registrada, um 3º bloco deve retornar -1
    assert(MMU::alocarBloco(2, 0) == -1);

    // Registrando callback de substituição (gancho para FIFO/LRU do Integrante 2)
    MMU::definirPoliticaSubstituicao(callbackSubstituicaoTeste);
    int qSubstituido = MMU::alocarBloco(2, 0);
    assert(qSubstituido == PRIMEIRO_BLOCO_USER);
    assert(!MMU::blocoEstaPresente(1, 0)); // Bloco antigo do PID 1 foi substituído
    assert(MMU::blocoEstaPresente(2, 0));  // Novo bloco do PID 2 está presente

    MMU::definirPoliticaSubstituicao(nullptr);
    MMU::inicializar();
    cout << "OK: controle de quadros cheios e gancho para substituicao (FIFO/LRU)\n";
}

int main() {
    testeLeituraEscrita();
    testeIncrementoDoClock();
    testeProtecaoLeitura();
    testeProtecaoEscrita();
    testeEnderecoMaximo();
    testeLerDisco();
    testeLerDiscoNaoEncontrado();

    // Testes da MMU (Integrante 1)
    testeFatiamentoDeBits();
    testeIsolamentoMultiplosProcessosMMU();
    testeProtecaoQuadrosSO();
    testeLimiteQuadrosESubstituicaoCallback();

    cout << "Todos os testes de memoria e MMU (Modelo Tanenbaum) passaram!\n";
    return 0;
}