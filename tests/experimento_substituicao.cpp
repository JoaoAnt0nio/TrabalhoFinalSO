// Experimento FIFO x LRU variando o numero de quadros  (make experimento_substituicao)
// Gera log/substituicao.csv, usado no grafico do artigo.
//
// Carga: 4 processos com 16 blocos cada, acessos com distribuicao tipo Zipf
// (poucos blocos concentram a maioria dos acessos), 30% escritas, e os
// processos se revezando a cada 20 acessos. Semente fixa pra dar sempre o mesmo resultado.
#include "../src/memory.hpp"
#include "../src/memory/replacement.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <vector>

namespace {

struct Acesso {
    int pid;
    uint16_t endereco;
    bool escrita;
};

// mt19937 da a mesma sequencia em qualquer compilador
class Gerador {
    std::mt19937 motor;
public:
    explicit Gerador(uint32_t semente) : motor(semente) {}
    uint32_t ate(uint32_t n) { return static_cast<uint32_t>(motor() % n); }
};

std::vector<Acesso> gerarCarga() {
    const int PROCESSOS = 4, BLOCOS_POR_PROC = 16;
    const int ACESSOS_POR_PROC = 4000, FATIA = 20, TROCA_FASE = 500;

    // Zipf: o k-esimo bloco mais usado tem peso 1/k
    std::vector<double> acumulado(BLOCOS_POR_PROC);
    double soma = 0;
    for (int k = 0; k < BLOCOS_POR_PROC; ++k) { soma += 1.0 / (k + 1); acumulado[k] = soma; }

    Gerador rng(20261206u);
    std::vector<std::vector<Acesso>> porProc(PROCESSOS);
    for (int p = 0; p < PROCESSOS; ++p) {
        int deslocamentoFase = 0;
        for (int i = 0; i < ACESSOS_POR_PROC; ++i) {
            // de tempos em tempos muda quais blocos sao os mais usados
            if (i % TROCA_FASE == 0) deslocamentoFase = static_cast<int>(rng.ate(BLOCOS_POR_PROC));
            const double sorteio = (rng.ate(1000000) / 1000000.0) * soma;
            int posicao = 0;
            while (posicao < BLOCOS_POR_PROC - 1 && acumulado[posicao] < sorteio) ++posicao;
            const int bloco = (posicao + deslocamentoFase) % BLOCOS_POR_PROC;
            const uint16_t off = static_cast<uint16_t>(rng.ate(TAM_BLOCO));
            const bool escrita = rng.ate(100) < 30;
            porProc[p].push_back({p + 1, static_cast<uint16_t>((bloco << BITS_OFFSET) | off), escrita});
        }
    }
    std::vector<Acesso> carga;
    for (int i = 0; i < ACESSOS_POR_PROC; i += FATIA)
        for (int p = 0; p < PROCESSOS; ++p)
            for (int k = i; k < i + FATIA && k < ACESSOS_POR_PROC; ++k)
                carga.push_back(porProc[p][k]);
    return carga;
}

} // namespace

int main() {
    const std::vector<Acesso> carga = gerarCarga();
    const std::vector<uint16_t> quadros = {2, 4, 6, 8, 10, 12, 16, 20, 24, 32, 48, 64};

    std::filesystem::create_directories("log");
    std::ofstream csv("log/substituicao.csv");
    csv << "politica,quadros,acessos,page_faults,taxa_page_fault,substituicoes,"
           "swap_outs,swap_ins,ciclos_penalidade_disco\n";

    std::cout << std::left << std::setw(6) << "Pol." << std::setw(9) << "Quadros"
              << std::setw(10) << "Faltas" << std::setw(10) << "Taxa(%)"
              << std::setw(10) << "SwapOut" << std::setw(10) << "SwapIn"
              << "Ciclos disco\n";

    for (PoliticaSubstituicao pol : {PoliticaSubstituicao::FIFO, PoliticaSubstituicao::LRU}) {
        for (uint16_t q : quadros) {
            GerenciadorSubstituicao::configurar(pol, q);
            for (const Acesso& a : carga) {
                if (a.escrita) MMU::escreverMemoriaProcesso(a.pid, a.endereco, static_cast<uint16_t>(a.endereco ^ 0x5A5A));
                else           MMU::lerMemoriaProcesso(a.pid, a.endereco, true);
            }
            const auto e = GerenciadorSubstituicao::obterEstatisticas();
            const std::string nome = GerenciadorSubstituicao::nomePolitica(pol);
            csv << nome << ',' << q << ',' << e.acessos << ',' << e.pageFaults << ','
                << std::fixed << std::setprecision(4) << e.taxaPageFault * 100.0 << ','
                << e.substituicoes << ',' << e.swapOuts << ',' << e.swapIns << ','
                << e.ciclosPenalidade << '\n';
            std::cout << std::left << std::setw(6) << nome << std::setw(9) << q
                      << std::setw(10) << e.pageFaults << std::setw(10)
                      << std::fixed << std::setprecision(2) << e.taxaPageFault * 100.0
                      << std::setw(10) << e.swapOuts << std::setw(10) << e.swapIns
                      << e.ciclosPenalidade << '\n';
        }
    }
    GerenciadorSubstituicao::desativar();
    std::cout << "\nResultados gravados em log/substituicao.csv (" << carga.size() << " acessos por rodada)\n";
    return 0;
}
