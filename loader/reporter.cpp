#include "reporter.hpp"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <ostream>
#include <sstream>
#include <system_error>

namespace {

constexpr int LARGURA_PALAVRA_16_BITS = 4;

void imprimirHex16(std::ostream& saida, uint16_t valor) {
    saida << "0x"
          << std::uppercase
          << std::hex
          << std::setw(LARGURA_PALAVRA_16_BITS)
          << std::setfill('0')
          << valor
          << std::dec
          << std::nouppercase
          << std::setfill(' ');
}

void imprimirRelatorio(std::ostream& saida, const JobMetrics& metricas) {
    saida << "--- ESTADO DA CPU ---\n";

    saida << "PC: ";
    imprimirHex16(saida, metricas.pcFinal);
    
    saida << " IR: ";
    imprimirHex16(saida, metricas.irFinal);
    
    saida << '\n';
    saida << "Registradores Gerais:\n";
    for (int i = 0; i < 8; ++i) {
        saida << 'R' << i << ": ";
        imprimirHex16(saida, metricas.registradores[i]);

        if (i % 4 == 3) {
            saida << '\n';
        } else {
            saida << "   ";
        }
    }

    saida << "--- ESTATISTICAS DO JOB ---\n";
    saida << "Instrucoes Executadas: " << metricas.instrucoesExecutadas << '\n';
    saida << "Acessos a Memoria (RAM): " << metricas.acessosRAM << '\n';
    saida << "Acessos ao Disco (I/O): " << metricas.acessosDisco << '\n';
    saida << "CLOCK TOTAL DESTE JOB: " << metricas.clockTotal << " ciclos\n";
}

} // namespace

void Reporter::exibirTerminal(const JobMetrics& metricas) {
    imprimirRelatorio(std::cout, metricas);
}

void Reporter::salvarOutputDat(const std::string& caminhoArquivo, const JobMetrics& metricas) {
    std::ofstream arquivo(caminhoArquivo, std::ios::app);

    if (!arquivo.is_open()) {
        std::cerr << "[REPORTER] Falha ao abrir arquivo de saida: "
                  << caminhoArquivo << '\n';
        return;
    }

    imprimirRelatorio(arquivo, metricas);
    arquivo << "===================================================\n";
}

// Logs de telemetria (Integrante 5)

namespace {

std::string minusculo(std::string texto) {
    for (char& c : texto) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return texto;
}

void imprimirMetricasGlobais(std::ostream& saida, const TelemetriaSimulacao& t) {
    saida << std::fixed << std::setprecision(2);
    saida << "Processos concluidos:        " << t.processosConcluidos << " de " << t.processos << '\n'
          << "Clock total da simulacao:    " << t.ciclosTotais << " ciclos\n"
          << "Tempo medio de espera:       " << t.tempoMedioEspera << " ciclos\n"
          << "Tempo medio de retorno:      " << t.tempoMedioRetorno << " ciclos\n"
          << "Tempo medio de resposta:     " << t.tempoMedioResposta << " ciclos\n"
          << "Utilizacao media da CPU:     " << t.utilizacaoMediaCPU << " %\n"
          << std::setprecision(6)
          << "Throughput global:           " << t.throughput << " processos/ciclo ("
          << std::setprecision(2) << t.throughput * 1000.0 << " por 1000 ciclos)\n"
          << "Preempcoes (fim de quantum): " << t.preempcoes << '\n'
          << "Trocas de contexto:          " << t.trocasContexto << '\n';
    for (const TelemetriaNucleo& k : t.porNucleo) {
        saida << "Eficiencia do nucleo " << k.id << ":      " << k.eficiencia << " %\n";
    }
    saida.unsetf(std::ios::floatfield);
    saida << std::setprecision(6);
}

} // namespace

std::string Reporter::nomeExperimento(const TelemetriaSimulacao& t) {
    std::ostringstream nome;
    if (!t.rotulo.empty()) nome << t.rotulo << '_';
    nome << minusculo(t.escalonador) << '_' << t.modo;
    if (t.quantum > 0) nome << "_q" << t.quantum;
    nome << '_' << t.nucleos << "nucleos_" << minusculo(t.substituicao) << '_' << t.quadros << "quadros";
    return nome.str();
}

void Reporter::exibirResumo(const TelemetriaSimulacao& t) {
    std::cout << "\n=============== METRICAS DA SIMULACAO ===============\n";
    imprimirMetricasGlobais(std::cout, t);
    std::cout << "=====================================================\n";
}

std::string Reporter::salvarLog(const std::string& diretorio, const TelemetriaSimulacao& t) {
    std::error_code erro;
    std::filesystem::create_directories(diretorio, erro);
    const std::string caminho =
        (std::filesystem::path(diretorio) / (nomeExperimento(t) + ".log")).string();
    std::ofstream log(caminho, std::ios::trunc);
    if (!log.is_open()) {
        std::cerr << "[REPORTER] Falha ao criar log: " << caminho << '\n';
        return {};
    }

    log << "=====================================================\n"
        << " LOG DE TELEMETRIA - SIMULADOR MULTICORE RISC 16-BITS\n"
        << "=====================================================\n"
        << "Carga de trabalho:  " << (t.rotulo.empty() ? "(sem rotulo)" : t.rotulo) << '\n'
        << "Escalonador:        " << t.escalonador << '\n'
        << "Modo:               " << t.modo << '\n'
        << "Quantum:            " << t.quantum << " ciclos\n"
        << "Nucleos:            " << t.nucleos << '\n'
        << "Substituicao:       " << t.substituicao << " (" << t.quadros << " quadros de usuario)\n"
        << "Chegada:            lote fechado, todos os processos em t = 0\n\n";

    log << "--- POR PROCESSO (ciclos) ---\n"
        << std::left << std::setw(5) << "PID" << std::setw(32) << "Job"
        << std::right << std::setw(6) << "Prio" << std::setw(7) << "Tam"
        << std::setw(8) << "Instr" << std::setw(9) << "Resposta" << std::setw(8) << "Espera"
        << std::setw(9) << "Execucao" << std::setw(6) << "Fim" << std::setw(9) << "Retorno"
        << std::setw(10) << "Despachos" << std::setw(11) << "Preempcoes" << "  Status\n";
    for (const TelemetriaProcesso& p : t.porProcesso) {
        log << std::left << std::setw(5) << p.pid << std::setw(32) << p.nome.substr(0, 31)
            << std::right << std::setw(6) << p.prioridade << std::setw(7) << p.tamanhoCodigo
            << std::setw(8) << p.instrucoesExecutadas << std::setw(9) << p.resposta()
            << std::setw(8) << p.espera << std::setw(9) << p.execucao << std::setw(6) << p.fim
            << std::setw(9) << p.retorno() << std::setw(10) << p.despachos
            << std::setw(11) << p.preempcoes << "  " << (p.erro ? "ERRO" : "OK") << '\n';
    }

    log << "\n--- POR NUCLEO ---\n"
        << std::left << std::setw(8) << "Nucleo" << std::right << std::setw(14) << "CiclosAtivos"
        << std::setw(15) << "CiclosOciosos" << std::setw(11) << "Despachos" << std::setw(8)
        << "Trocas" << std::setw(15) << "Eficiencia(%)" << '\n' << std::fixed << std::setprecision(2);
    for (const TelemetriaNucleo& k : t.porNucleo) {
        log << std::left << std::setw(8) << k.id << std::right << std::setw(14) << k.ciclosAtivos
            << std::setw(15) << k.ciclosOciosos << std::setw(11) << k.despachos
            << std::setw(8) << k.trocasContexto << std::setw(15) << k.eficiencia << '\n';
    }

    const TelemetriaMemoria& m = t.memoria;
    log << "\n--- MEMORIA (MMU + " << t.substituicao << ") ---\n"
        << "Acessos traduzidos:     " << m.acessos << '\n'
        << "Page faults:            " << m.pageFaults << " (" << m.taxaPageFault << " %)\n"
        << "Substituicoes:          " << m.substituicoes << '\n'
        << "Swap-ins / swap-outs:   " << m.swapIns << " / " << m.swapOuts << '\n'
        << "Penalidade de disco:    " << m.ciclosPenalidadeDisco << " ciclos\n";

    log << "\n--- METRICAS GLOBAIS ---\n";
    imprimirMetricasGlobais(log, t);
    log << "\nFormulas: Tespera = (1/N) * soma(Tespera_i); Tretorno = (1/N) * soma(Tfim_i - Tchegada_i);\n"
        << "Ek = CiclosAtivos_k / CiclosTotais * 100; Utilizacao = media(Ek);\n"
        << "Throughput = ProcessosConcluidos / CiclosTotais.\n";
    return caminho;
}

void Reporter::anexarCSV(const std::string& diretorio, const TelemetriaSimulacao& t) {
    std::error_code erro;
    std::filesystem::create_directories(diretorio, erro);
    const auto caminhoMetricas = std::filesystem::path(diretorio) / "metricas.csv";
    const auto caminhoProcessos = std::filesystem::path(diretorio) / "processos.csv";
    const bool novoMetricas = !std::filesystem::exists(caminhoMetricas);
    const bool novoProcessos = !std::filesystem::exists(caminhoProcessos);

    std::ofstream csv(caminhoMetricas, std::ios::app);
    std::ofstream proc(caminhoProcessos, std::ios::app);
    if (!csv.is_open() || !proc.is_open()) {
        std::cerr << "[REPORTER] Falha ao gravar CSV em " << diretorio << '\n';
        return;
    }

    if (novoMetricas) {
        csv << "rotulo,escalonador,modo,quantum,nucleos,substituicao,quadros,processos,"
               "concluidos,ciclos_totais,espera_media,retorno_medio,resposta_media,"
               "utilizacao_cpu,throughput,preempcoes,trocas_contexto,page_faults,taxa_page_fault,"
               "substituicoes,penalidade_disco,eficiencias\n";
    }
    csv << t.rotulo << ',' << minusculo(t.escalonador) << ',' << t.modo << ',' << t.quantum << ','
        << t.nucleos << ',' << minusculo(t.substituicao) << ',' << t.quadros << ','
        << t.processos << ',' << t.processosConcluidos << ',' << t.ciclosTotais << ','
        << std::fixed << std::setprecision(4)
        << t.tempoMedioEspera << ',' << t.tempoMedioRetorno << ',' << t.tempoMedioResposta << ','
        << t.utilizacaoMediaCPU << ',' << std::setprecision(6) << t.throughput << ','
        << t.preempcoes << ',' << t.trocasContexto << ',' << t.memoria.pageFaults << ',' << std::setprecision(4)
        << t.memoria.taxaPageFault << ',' << t.memoria.substituicoes << ','
        << t.memoria.ciclosPenalidadeDisco << ',';
    // Valores de Ek separados por ';' para não conflitar com as colunas.
    for (std::size_t i = 0; i < t.porNucleo.size(); ++i) {
        csv << (i ? ";" : "") << std::setprecision(2) << t.porNucleo[i].eficiencia;
    }
    csv << '\n';

    if (novoProcessos) {
        proc << "rotulo,escalonador,modo,quantum,nucleos,pid,job,prioridade,tamanho,instrucoes,"
                "resposta,espera,execucao,fim,retorno,despachos,preempcoes,erro\n";
    }
    for (const TelemetriaProcesso& p : t.porProcesso) {
        proc << t.rotulo << ',' << minusculo(t.escalonador) << ',' << t.modo << ',' << t.quantum
             << ',' << t.nucleos << ',' << p.pid << ',' << p.nome << ',' << p.prioridade << ','
             << p.tamanhoCodigo << ',' << p.instrucoesExecutadas << ',' << p.resposta() << ','
             << p.espera << ',' << p.execucao << ',' << p.fim << ',' << p.retorno() << ','
             << p.despachos << ',' << p.preempcoes << ',' << (p.erro ? 1 : 0) << '\n';
    }
}
