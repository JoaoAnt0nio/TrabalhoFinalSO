// Testes das metricas e dos logs (Integrante 5).
// Os valores esperados foram calculados manualmente.
#include "loader/batch_manager.hpp"
#include "loader/metrics.hpp"
#include "loader/reporter.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

namespace {

bool quase(double a, double b) { return std::fabs(a - b) < 1e-9; }

// Executa o lote sem imprimir no terminal.
TelemetriaSimulacao rodar(const std::vector<std::string>& jobs, ConfiguracaoLote cfg) {
    std::ostringstream descarte;
    auto* antigo = std::cout.rdbuf(descarte.rdbuf());
    TelemetriaSimulacao t = BatchManager::executarLote(jobs, cfg);
    std::cout.rdbuf(antigo);
    return t;
}

void testeFormulas() {
    TelemetriaSimulacao t;
    t.ciclosTotais = 10;
    TelemetriaProcesso a, b;
    a.pid = 1; a.primeiraExecucao = 0; a.espera = 0; a.execucao = 4; a.fim = 4;
    b.pid = 2; b.primeiraExecucao = 2; b.espera = 2; b.execucao = 8; b.fim = 10;
    a.preempcoes = 1; b.preempcoes = 2;
    t.porProcesso = {a, b};
    TelemetriaNucleo k0, k1;
    k0.id = 0; k0.ciclosAtivos = 10; k0.trocasContexto = 2;
    k1.id = 1; k1.ciclosAtivos = 2;  k1.trocasContexto = 0;
    t.porNucleo = {k0, k1};

    MetricsTracker::consolidar(t);
    assert(t.processos == 2 && t.processosConcluidos == 2);
    assert(quase(t.tempoMedioEspera, 1.0));          // (0 + 2) / 2
    assert(quase(t.tempoMedioRetorno, 7.0));         // (4 + 10) / 2
    assert(quase(t.tempoMedioResposta, 1.0));        // (0 + 2) / 2
    assert(quase(t.porNucleo[0].eficiencia, 100.0)); // 10 / 10
    assert(quase(t.porNucleo[1].eficiencia, 20.0));  // 2 / 10
    assert(t.porNucleo[1].ciclosOciosos == 8);
    assert(quase(t.utilizacaoMediaCPU, 60.0));       // (100 + 20) / 2
    assert(quase(t.throughput, 0.2));                // 2 / 10
    assert(t.preempcoes == 3);
    assert(t.trocasContexto == 2);

    // Processo com erro nao conta como concluido no throughput.
    t.porProcesso[1].erro = true;
    MetricsTracker::consolidar(t);
    assert(t.processosConcluidos == 1 && quase(t.throughput, 0.1));

    // Lote vazio nao divide por zero.
    TelemetriaSimulacao vazio;
    MetricsTracker::consolidar(vazio);
    assert(vazio.tempoMedioEspera == 0.0 && vazio.throughput == 0.0 &&
           vazio.utilizacaoMediaCPU == 0.0);
    std::cout << "OK: formulas de espera, retorno, resposta, Ek, utilizacao e throughput\n";
}

void testeFcfsUmNucleo() {
    // job1 = 5 instrucoes, job2 = 6, job3 = 17 (laco). Um passo por ciclo.
    ConfiguracaoLote cfg;
    cfg.nucleos = 1;
    cfg.diretorioLog = "";
    const TelemetriaSimulacao t = rodar(
        {"tests/job1_soma.txt", "tests/job2_vetor.txt", "tests/job3_loop.txt"}, cfg);

    assert(t.ciclosTotais == 28);
    const uint64_t fim[] = {5, 11, 28}, espera[] = {0, 5, 11};
    for (int i = 0; i < 3; ++i) {
        assert(t.porProcesso[i].fim == fim[i]);
        assert(t.porProcesso[i].espera == espera[i]);
        assert(t.porProcesso[i].resposta() == espera[i]); // nao preemptivo
        assert(t.porProcesso[i].preempcoes == 0);
    }
    assert(quase(t.tempoMedioEspera, 16.0 / 3.0));
    assert(quase(t.tempoMedioRetorno, 44.0 / 3.0));
    assert(quase(t.utilizacaoMediaCPU, 100.0));
    assert(quase(t.throughput, 3.0 / 28.0));
    assert(t.preempcoes == 0);
    assert(t.trocasContexto == 2); // job1 -> job2 -> job3 no mesmo nucleo

    // RR q=1: ao final resta apenas o job3, preemptado e redespachado no mesmo
    // nucleo; por isso ha menos trocas que preempcoes.
    cfg.quantum = 1;
    cfg.escalonamento = PoliticaEscalonamento::RR;
    const TelemetriaSimulacao rr = rodar(
        {"tests/job1_soma.txt", "tests/job2_vetor.txt", "tests/job3_loop.txt"}, cfg);
    assert(rr.ciclosTotais == 28);
    assert(rr.preempcoes == 4 + 5 + 16); // instrucoes - 1 por processo
    assert(rr.trocasContexto < rr.preempcoes);
    assert(rr.porProcesso[0].resposta() == 0 && rr.porProcesso[1].resposta() == 1 &&
           rr.porProcesso[2].resposta() == 2);
    std::cout << "OK: FCFS em 1 nucleo (baseline) e RR q=1 conferem com o calculo manual\n";
}

void testeInvariantes() {
    const std::vector<std::string> lote = {
        "tests/job1_soma.txt", "tests/job2_vetor.txt", "tests/job3_loop.txt",
        "tests/job4_cpu_longo.txt", "tests/job5_memoria.txt", "tests/job6_codigo_longo.txt",
        "tests/job7_curto.txt", "tests/job8_memoria_vetor.txt"};
    const PoliticaEscalonamento politicas[] = {
        PoliticaEscalonamento::FCFS, PoliticaEscalonamento::SJN,
        PoliticaEscalonamento::RR, PoliticaEscalonamento::PRIORIDADE};

    int combinacoes = 0;
    for (auto politica : politicas)
    for (std::size_t nucleos : {1u, 2u, 4u})
    for (uint32_t quantum : {0u, 4u})
    for (auto subst : {PoliticaSubstituicao::FIFO, PoliticaSubstituicao::LRU}) {
        ConfiguracaoLote cfg;
        cfg.escalonamento = politica;
        cfg.nucleos = nucleos;
        cfg.quantum = quantum;
        cfg.substituicao = subst;
        cfg.quadros = 6; // memoria reduzida para forcar page faults
        cfg.prioridades = {4, 3, 5, 1, 2, 6, 7, 8};
        cfg.diretorioLog = "";
        const TelemetriaSimulacao t = rodar(lote, cfg);

        assert(t.processosConcluidos == lote.size());
        uint64_t somaExecucao = 0, maiorFim = 0;
        for (const TelemetriaProcesso& p : t.porProcesso) {
            assert(p.retorno() == p.espera + p.execucao);
            assert(p.execucao == p.instrucoesExecutadas); // 1 instrucao por ciclo
            assert(p.resposta() <= p.espera);
            if (quantum == 0) assert(p.preempcoes == 0 && p.despachos == 1);
            somaExecucao += p.execucao;
            maiorFim = std::max(maiorFim, p.fim);
        }
        assert(maiorFim == t.ciclosTotais);
        uint64_t somaAtivos = 0;
        for (const TelemetriaNucleo& k : t.porNucleo) {
            assert(k.eficiencia >= 0.0 && k.eficiencia <= 100.0);
            assert(k.ciclosAtivos + k.ciclosOciosos == t.ciclosTotais);
            somaAtivos += k.ciclosAtivos;
        }
        assert(somaAtivos == somaExecucao);
        assert(t.memoria.pageFaults > 0);
        if (nucleos == 1) assert(quase(t.utilizacaoMediaCPU, 100.0));
        if (nucleos == 1 && quantum == 0) assert(t.trocasContexto == lote.size() - 1);
        assert(t.trocasContexto <= t.preempcoes + lote.size());
        ++combinacoes;
    }
    std::cout << "OK: invariantes em " << combinacoes
              << " combinacoes (4 politicas x 3 nucleos x 2 modos x FIFO/LRU)\n";
}

void testeArquivos() {
    const auto dir = std::filesystem::temp_directory_path() / "teste_metricas_so";
    std::filesystem::remove_all(dir);
    ConfiguracaoLote cfg;
    cfg.nucleos = 2;
    cfg.quantum = 2;
    cfg.escalonamento = PoliticaEscalonamento::RR;
    cfg.rotulo = "teste";
    cfg.diretorioLog = dir.string();
    const TelemetriaSimulacao t = rodar({"tests/job1_soma.txt", "tests/job3_loop.txt"}, cfg);
    rodar({"tests/job1_soma.txt", "tests/job3_loop.txt"}, cfg);

    const auto log = dir / (Reporter::nomeExperimento(t) + ".log");
    assert(std::filesystem::exists(log));
    std::string conteudo;
    {
        std::ifstream entrada(log); // precisa fechar antes do remove_all no Windows
        conteudo.assign(std::istreambuf_iterator<char>(entrada), {});
    }
    for (const char* trecho : {"Tempo medio de espera", "Tempo medio de retorno",
                               "Utilizacao media da CPU", "Eficiencia do nucleo 1",
                               "Throughput global"}) {
        assert(conteudo.find(trecho) != std::string::npos);
    }

    auto contarLinhas = [](const std::filesystem::path& p) {
        std::ifstream f(p);
        std::string linha;
        int n = 0;
        while (std::getline(f, linha)) ++n;
        return n;
    };
    assert(contarLinhas(dir / "metricas.csv") == 1 + 2);       // cabecalho + 2 execucoes
    assert(contarLinhas(dir / "processos.csv") == 1 + 2 * 2);  // cabecalho + 2 x 2 processos
    std::filesystem::remove_all(dir);
    std::cout << "OK: log por experimento e CSVs (metricas/processos) gerados\n";
}

} // namespace

int main() {
    testeFormulas();
    testeFcfsUmNucleo();
    testeInvariantes();
    testeArquivos();
    std::cout << "Todos os testes de metricas passaram!\n";
    return 0;
}
