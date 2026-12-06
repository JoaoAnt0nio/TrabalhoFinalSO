#include "metrics.hpp"
#include "clock_core.hpp"

JobMetrics MetricsTracker::metricasAtuais = {};

void MetricsTracker::iniciarJob(int id, const std::string& nome) {
    metricasAtuais = JobMetrics{};
    metricasAtuais.idJob = id;
    metricasAtuais.nomeJob = nome;
}

void MetricsTracker::registrarInstrucao(uint32_t qtd) {
    metricasAtuais.instrucoesExecutadas += qtd;
}
void MetricsTracker::registrarAcessoRAM(uint32_t qtd) {
    metricasAtuais.acessosRAM += qtd;
}
void MetricsTracker::registrarAcessoDisco(uint32_t qtd) {
    metricasAtuais.acessosDisco += qtd;
}
void MetricsTracker::capturarEstadoCPU(uint16_t pc, uint16_t ir, const uint16_t regs[8]) {
    metricasAtuais.pcFinal = pc;
    metricasAtuais.irFinal = ir;
    for (int i = 0; i < 8; ++i) {
        metricasAtuais.registradores[i] = regs[i];
    }
}
void MetricsTracker::marcarErroKernel() {
    metricasAtuais.erroKernel = true;
}
JobMetrics MetricsTracker::obterMetricas() {
    metricasAtuais.clockTotal = ClockCore::getCycles();
    return metricasAtuais;
}

void MetricsTracker::consolidar(TelemetriaSimulacao& t) {
    const uint64_t total = t.ciclosTotais;

    double somaEspera = 0.0, somaRetorno = 0.0, somaResposta = 0.0;
    t.processos = t.porProcesso.size();
    t.processosConcluidos = 0;
    t.preempcoes = 0;
    for (const TelemetriaProcesso& p : t.porProcesso) {
        somaEspera += static_cast<double>(p.espera);
        somaRetorno += static_cast<double>(p.retorno());
        somaResposta += static_cast<double>(p.resposta());
        t.preempcoes += p.preempcoes;
        if (!p.erro) ++t.processosConcluidos;
    }
    const double n = static_cast<double>(t.processos);
    t.tempoMedioEspera = n > 0 ? somaEspera / n : 0.0;
    t.tempoMedioRetorno = n > 0 ? somaRetorno / n : 0.0;
    t.tempoMedioResposta = n > 0 ? somaResposta / n : 0.0;

    double somaEficiencia = 0.0;
    t.trocasContexto = 0;
    for (TelemetriaNucleo& k : t.porNucleo) {
        t.trocasContexto += k.trocasContexto;
        k.ciclosOciosos = total >= k.ciclosAtivos ? total - k.ciclosAtivos : 0;
        k.eficiencia = total > 0 ? 100.0 * static_cast<double>(k.ciclosAtivos) /
                                       static_cast<double>(total)
                                 : 0.0;
        somaEficiencia += k.eficiencia;
    }
    t.utilizacaoMediaCPU = t.porNucleo.empty()
        ? 0.0 : somaEficiencia / static_cast<double>(t.porNucleo.size());

    // Processos com erro não contam como concluídos.
    t.throughput = total > 0
        ? static_cast<double>(t.processosConcluidos) / static_cast<double>(total) : 0.0;
}