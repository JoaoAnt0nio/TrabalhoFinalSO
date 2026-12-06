#include "loader/batch_manager.hpp"
#include <charconv>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>
#include <utility>

namespace {

template <typename T>
bool lerInteiro(std::string_view texto, T& valor) {
    const char* fim = texto.data() + texto.size();
    const auto leitura = std::from_chars(texto.data(), fim, valor);
    return leitura.ec == std::errc{} && leitura.ptr == fim;
}

bool lerPrioridades(std::string_view texto, std::vector<int>& prioridades) {
    std::vector<int> valores;
    while (true) {
        const auto virgula = texto.find(',');
        int valor = 0;
        if (!lerInteiro(texto.substr(0, virgula), valor)) return false;
        valores.push_back(valor);
        if (virgula == std::string_view::npos) break;
        texto.remove_prefix(virgula + 1);
    }
    prioridades = std::move(valores);
    return true;
}

void imprimirUso(std::ostream& saida) {
    saida << "Uso: ./simulador [--nucleos N] [--quantum Q] [--substituicao fifo|lru] "
          << "[--quadros N] [--escalonador fcfs|sjn|rr|prioridade]\n"
          << "  [--modo preemptivo|nao-preemptivo] [--prioridades P1,P2,...] [--rastrear]\n"
          << "  [--log DIR|nenhum] [--rotulo NOME] [arquivos de jobs]\n"
          << "  Menor numero = maior prioridade. Quantum zero = sem preempcao.\n"
          << "  Metricas: DIR/<experimento>.log, DIR/metricas.csv e DIR/processos.csv (padrao: log/).\n";
}

} // namespace

int main(int argc, char* argv[]) {
    ConfiguracaoLote configuracao;
    std::vector<std::string> listaJobs;
    bool lerOpcoes = true;
    bool politicaInformada = false;
    bool quantumInformado = false;
    std::string_view modo;

    for (int i = 1; i < argc; ++i) {
        const std::string_view opcao = argv[i];
        if (!lerOpcoes || opcao.substr(0, 2) != "--") {
            listaJobs.push_back(argv[i]);
            continue;
        }
        if (opcao == "--") {
            lerOpcoes = false;
            continue;
        }
        if (opcao == "--help") {
            imprimirUso(std::cout);
            return 0;
        }
        if (opcao == "--rastrear") {
            configuracao.rastrear = true;
            continue;
        }
        if (i + 1 == argc) {
            imprimirUso(std::cerr);
            return 1;
        }

        const std::string_view valor = argv[++i];
        // Opcoes de telemetria (Integrante 5)
        if (opcao == "--log") {
            configuracao.diretorioLog = (valor == "nenhum") ? "" : std::string(valor);
            continue;
        }
        if (opcao == "--rotulo") {
            configuracao.rotulo = std::string(valor);
            continue;
        }
        if (opcao == "--escalonador") politicaInformada = true;
        if (opcao == "--quantum") quantumInformado = true;
        if (opcao == "--modo") modo = valor;
        const bool valida =
            (opcao == "--nucleos" && lerInteiro(valor, configuracao.nucleos) && configuracao.nucleos > 0) ||
            (opcao == "--quantum" && lerInteiro(valor, configuracao.quantum)) ||
            (opcao == "--escalonador" && Scheduler::interpretarPolitica(valor, configuracao.escalonamento)) ||
            (opcao == "--modo" && (valor == "preemptivo" || valor == "nao-preemptivo")) ||
            (opcao == "--prioridades" && lerPrioridades(valor, configuracao.prioridades)) ||
            (opcao == "--substituicao" && GerenciadorSubstituicao::interpretarPolitica(
                std::string(valor), configuracao.substituicao)) ||
            (opcao == "--quadros" && lerInteiro(valor, configuracao.quadros) &&
                configuracao.quadros > 0 && configuracao.quadros <= TOTAL_BLOCOS_USUARIO);
        if (!valida) {
            std::cerr << "Opcao ou valor invalido: " << opcao << ' ' << valor << '\n';
            imprimirUso(std::cerr);
            return 1;
        }
    }

    // Preserva o antigo comportamento de --quantum positivo sem politica (RR).
    // RR sem quantum explicito usa 2, exceto no modo nao preemptivo.
    if (!quantumInformado && (modo == "preemptivo" ||
        (modo.empty() && configuracao.escalonamento == PoliticaEscalonamento::RR))) {
        configuracao.quantum = 2;
    }
    if ((modo == "preemptivo" && configuracao.quantum == 0) ||
        (modo == "nao-preemptivo" && configuracao.quantum != 0)) {
        std::cerr << "Modo e quantum incompativeis\n";
        return 1;
    }
    if (!politicaInformada && configuracao.quantum > 0)
        configuracao.escalonamento = PoliticaEscalonamento::RR;

    if (listaJobs.empty()) {
        // Cargas padrão de teste para validação do Simulador RISC
        listaJobs = {
            "tests/job1_soma.txt",
            "tests/job2_vetor.txt",
            "tests/job3_loop.txt"
        };
    }

    try {
        BatchManager::executarLote(listaJobs, configuracao);
    } catch (const std::exception& erro) {
        std::cerr << "Falha no simulador: " << erro.what() << '\n';
        return 1;
    }
    return 0;
}
