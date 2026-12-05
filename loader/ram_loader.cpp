#include "ram_loader.hpp"

static const uint32_t DEFAULT_RAM_SIZE = TAM_RAM;

bool RAMLoader::carregarNaRAM(const JobData& job, uint16_t* ram, uint32_t tamRam) {
    if (ram == nullptr) {
        return false;
    }

    // Proteção defensiva: caso tamRam venha zerado, assume o padrão de 64K palavras
    if (tamRam == 0) {
        tamRam = DEFAULT_RAM_SIZE;
    }

    const int pid = (job.id > 0) ? job.id : 1;
    MMU::registrarProcesso(pid);

    // 1) Carrega as instruções fatiando o endereço lógico (0, 1, 2...) em [Bloco | Offset]
    for (std::size_t idx = 0; idx < job.instrucoes.size(); ++idx) {
        if (idx >= DEFAULT_RAM_SIZE) {
            return false;
        }
        const uint16_t endLogico = static_cast<uint16_t>(idx);
        const EnderecoFatiado fatia = MMU::fatiarEndereco(endLogico);

        const int quadro = MMU::alocarBloco(pid, fatia.bloco);
        if (quadro < 0) {
            return false; // Sem blocos livres na RAM
        }

        const uint16_t endFisico = MMU::comporEnderecoFisico(static_cast<uint16_t>(quadro), fatia.offset);
        if (endFisico >= tamRam) {
            return false;
        }
        ram[endFisico] = job.instrucoes[idx];
        MMU::marcarBlocoModificado(pid, fatia.bloco);
    }

    // 2) Carrega as variáveis da seção .data em seus respectivos blocos e offsets lógicos
    for (const auto& variavel : job.variaveis) {
        const uint16_t endLogico = variavel.first;
        const uint16_t valor     = variavel.second;
        const EnderecoFatiado fatia = MMU::fatiarEndereco(endLogico);

        const int quadro = MMU::alocarBloco(pid, fatia.bloco);
        if (quadro < 0) {
            return false;
        }

        const uint16_t endFisico = MMU::comporEnderecoFisico(static_cast<uint16_t>(quadro), fatia.offset);
        if (endFisico >= tamRam) {
            return false;
        }
        ram[endFisico] = valor;
        MMU::marcarBlocoModificado(pid, fatia.bloco);
    }

    return true;
}
