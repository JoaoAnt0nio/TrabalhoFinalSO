#include "loader/batch_manager.hpp"
#include <charconv>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

template <typename T>
bool lerInteiro(std::string_view texto, T& valor) {
    const char* fim = texto.data() + texto.size();
    const auto leitura = std::from_chars(texto.data(), fim, valor);
    return leitura.ec == std::errc{} && leitura.ptr == fim;
}

void imprimirUso(std::ostream& saida) {
    saida << "Uso: ./simulador [--nucleos N] [--quantum Q] [--substituicao fifo|lru] "
          << "[--quadros N] [arquivos de jobs]\n";
}

} // namespace

int main(int argc, char* argv[]) {
    ConfiguracaoLote configuracao;
    std::vector<std::string> listaJobs;
    bool lerOpcoes = true;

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
        if (i + 1 == argc) {
            imprimirUso(std::cerr);
            return 1;
        }

        const std::string_view valor = argv[++i];
        const bool valida =
            (opcao == "--nucleos" && lerInteiro(valor, configuracao.nucleos) && configuracao.nucleos > 0) ||
            (opcao == "--quantum" && lerInteiro(valor, configuracao.quantum)) ||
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
