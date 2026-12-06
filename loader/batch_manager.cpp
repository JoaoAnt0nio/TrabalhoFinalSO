#include "batch_manager.hpp"

#include "clock_core.hpp"
#include "parser.hpp"
#include "ram_loader.hpp"
#include "reporter.hpp"
#include "../src/kernel/multicore.hpp"

#include <algorithm>
#include <stdexcept>
#include <iostream>
#include <utility>

namespace {
constexpr const char* ARQUIVO_SAIDA = "output.dat";
}

void BatchManager::executarLote(const std::vector<std::string>& listaArquivosJobs,
                                const ConfiguracaoLote& configuracao) {
    if (!configuracao.prioridades.empty() &&
        configuracao.prioridades.size() != listaArquivosJobs.size()) {
        throw std::invalid_argument("Informe uma prioridade por arquivo de job");
    }
    clockGlobal = 0;
    instExecutadas = 0;
    acessosMemoria = 0;
    acessosDisco = 0;
    GerenciadorSubstituicao::configurar(configuracao.substituicao, configuracao.quadros);

    std::cout << "[SIMULADOR RISC 16-BITS] " << configuracao.nucleos
              << " nucleo(s), quantum " << configuracao.quantum
              << ", escalonamento " << Scheduler::nome(configuracao.escalonamento)
              << ", modo " << (configuracao.quantum ? "preemptivo" : "nao preemptivo") << '\n';

    std::vector<PCB> processos;
    std::vector<JobMetrics> relatorios(listaArquivosJobs.size());
    for (std::size_t i = 0; i < listaArquivosJobs.size(); ++i) {
        const std::string& caminho = listaArquivosJobs[i];
        JobData job{};
        job.id = static_cast<int>(i) + 1;
        if (!JobParser::carregarArquivo(caminho, job)) {
            std::cerr << "[LOTE] Job " << job.id << " ignorado: " << caminho << '\n';
            continue;
        }

        JobMetrics& relatorio = relatorios[i];
        relatorio.idJob = job.id;
        relatorio.nomeJob = job.nomeArquivo;
        const int discoAntes = acessosDisco;
        ClockCore::tickDisco(1);
        ++acessosDisco;
        const bool carregado = RAMLoader::carregarNaRAM(job);
        relatorio.acessosDisco = acessosDisco - discoAntes;

        if (!carregado) {
            std::cerr << "[LOTE] Falha ao carregar " << caminho << '\n';
            relatorio.erroKernel = true;
            MMU::desalocarProcesso(job.id);
            continue;
        }

        PCB pcb;
        pcb.pid = job.id;
        pcb.tamanhoCodigo = job.instrucoes.size();
        if (!configuracao.prioridades.empty()) pcb.prioridade = configuracao.prioridades[i];
        processos.push_back(std::move(pcb));
    }

    Multicore maquina(configuracao.nucleos, std::move(processos));
    Scheduler prontos(configuracao.escalonamento);
    for (std::size_t i = 0; i < maquina.processos().size(); ++i) {
        prontos.enfileirar(i);
    }

    std::size_t restantes = maquina.processos().size();
    while (restantes > 0) {
        // Todos os jobs foram admitidos antes do ciclo 0.
        for (std::size_t n = 0; n < maquina.quantidadeNucleos() && !prontos.vazio(); ++n) {
            if (!maquina.processoEmExecucao(n)) {
                const auto indice = prontos.selecionar(maquina.processos());
                maquina.despachar(n, indice, configuracao.quantum);
                if (configuracao.rastrear)
                    std::cout << "[ESC] t=" << maquina.cicloAtual() << " core=" << n
                              << " pid=" << maquina.processos()[indice].pid << " despacho\n";
            }
        }

        for (std::size_t indice : maquina.avancarCiclo()) {
            const PCB& pcb = maquina.processos()[indice];
            if (pcb.estado == EstadoProcesso::PRONTO) {
                prontos.enfileirar(indice);
                if (configuracao.rastrear)
                    std::cout << "[ESC] t=" << maquina.cicloAtual() << " pid=" << pcb.pid << " preempcao\n";
            } else {
                if (configuracao.rastrear)
                    std::cout << "[ESC] t=" << maquina.cicloAtual() << " pid=" << pcb.pid << " finalizado\n";
                MMU::desalocarProcesso(pcb.pid);
                --restantes;
            }
        }
    }

    for (const PCB& pcb : maquina.processos()) {
        JobMetrics& relatorio = relatorios[pcb.pid - 1];
        relatorio.instrucoesExecutadas = pcb.totalInstrucoes;
        relatorio.acessosRAM = pcb.acessosRAM;
        relatorio.acessosDisco += pcb.acessosDisco;
        relatorio.pcFinal = pcb.contexto.PC;
        relatorio.irFinal = pcb.contexto.IR;
        std::copy(pcb.contexto.R.begin(), pcb.contexto.R.end(), relatorio.registradores);
        relatorio.erroKernel = !pcb.erro.empty();
        if (relatorio.erroKernel) {
            std::cerr << "[LOTE] Job " << pcb.pid << " interrompido: " << pcb.erro << '\n';
        }
    }

    for (JobMetrics& relatorio : relatorios) {
        if (relatorio.idJob == 0) {
            continue;
        }
        relatorio.clockTotal = relatorio.acessosRAM +
            relatorio.acessosDisco * GerenciadorSubstituicao::CICLOS_POR_ACESSO_DISCO;
        std::cout << "\nJob " << relatorio.idJob << " - " << relatorio.nomeJob << '\n';
        Reporter::exibirTerminal(relatorio);
        Reporter::salvarOutputDat(ARQUIVO_SAIDA, relatorio);
    }
    std::cout << "Ciclos da simulacao multicore: " << maquina.cicloAtual() << '\n';
}
