#ifndef REPORTER_HPP
#define REPORTER_HPP

#include "clock_types.hpp"
#include <string>

/**
 * Reporter - Formatador e gerador de relatórios (Terminal e output.dat)
 * Integrante responsável: Integrante 4
 */
class Reporter {
public:
    // Exibe no terminal a saída formatada de acordo com o padrão exigido no PDF
    static void exibirTerminal(const JobMetrics& metricas);

    // Grava de forma persistente no arquivo output.dat
    static void salvarOutputDat(const std::string& caminhoArquivo, const JobMetrics& metricas);

    // Logs de telemetria (Integrante 5)
    static void exibirResumo(const TelemetriaSimulacao& telemetria);

    // Retorna o caminho do .log ou "" em caso de falha.
    static std::string salvarLog(const std::string& diretorio, const TelemetriaSimulacao& telemetria);

    // Acrescenta linhas em metricas.csv e processos.csv (base dos gráficos).
    static void anexarCSV(const std::string& diretorio, const TelemetriaSimulacao& telemetria);

    // Ex.: "teste_rr_preemptivo_q4_2nucleos_lru_8quadros"
    static std::string nomeExperimento(const TelemetriaSimulacao& telemetria);
};

#endif // REPORTER_HPP
