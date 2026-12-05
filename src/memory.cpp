#include "memory.hpp"
#include <stdexcept>
#include <string>

uint16_t RAM[TAM_RAM];

int clockGlobal      = 0;
int instExecutadas   = 0;
int acessosMemoria   = 0;
int acessosDisco     = 0;

// ============================================================================
// ATRIBUTOS ESTÁTICOS DA MMU (MODELO TANENBAUM) - INTEGRANTE 1
// ============================================================================

std::array<QuadroFisicoInfo, TOTAL_BLOCOS_RAM> MMU::tabelaQuadros = {};
std::unordered_map<int, std::array<EntradaTabelaBlocos, TOTAL_BLOCOS_RAM>> MMU::tabelasProcessos = {};
uint16_t MMU::limiteQuadrosUsuario = TOTAL_BLOCOS_USUARIO;
uint32_t MMU::pageHits = 0;
uint32_t MMU::pageFaults = 0;
MMU::SubstituicaoCallback MMU::callbackSubstituicao = nullptr;
MMU::CargaBlocoCallback MMU::callbackCargaBloco = nullptr;
MMU::LiberacaoProcessoCallback MMU::callbackLiberacaoProcesso = nullptr;

namespace {
bool mmuInicializada = false;

void garantirInicializacaoMMU() {
    if (!mmuInicializada) {
        MMU::inicializar(TOTAL_BLOCOS_USUARIO);
    }
}
} // namespace

// ============================================================================
// 1. OPERAÇÕES DE FATIAMENTO DE BITS (BIT-SLICING)
// ============================================================================

EnderecoFatiado MMU::fatiarEndereco(uint16_t enderecoLogico) noexcept {
    EnderecoFatiado fatia;
    fatia.bloco  = extrairBloco(enderecoLogico);
    fatia.offset = extrairOffset(enderecoLogico);
    return fatia;
}

uint16_t MMU::extrairBloco(uint16_t enderecoLogico) noexcept {
    // Isola os 10 bits superiores [15:6] deslocando 6 bits à direita
    return static_cast<uint16_t>((enderecoLogico >> BITS_OFFSET) & ((1u << BITS_BLOCO) - 1u));
}

uint16_t MMU::extrairOffset(uint16_t enderecoLogico) noexcept {
    // Isola os 6 bits inferiores [5:0] com a máscara 0x003F
    return static_cast<uint16_t>(enderecoLogico & MASCARA_OFFSET);
}

uint16_t MMU::comporEnderecoFisico(uint16_t quadroFisico, uint16_t offset) noexcept {
    // Combina o índice do quadro físico nos bits [15:6] com o offset nos bits [5:0]
    return static_cast<uint16_t>((quadroFisico << BITS_OFFSET) | (offset & MASCARA_OFFSET));
}

// ============================================================================
// 2. INICIALIZAÇÃO E CONFIGURAÇÃO DA MEMÓRIA UNIFICADA
// ============================================================================

void MMU::inicializar(uint16_t maxQuadrosUsuario) {
    mmuInicializada = true;

    if (maxQuadrosUsuario == 0 || maxQuadrosUsuario > TOTAL_BLOCOS_USUARIO) {
        limiteQuadrosUsuario = TOTAL_BLOCOS_USUARIO;
    } else {
        limiteQuadrosUsuario = maxQuadrosUsuario;
    }

    pageHits = 0;
    pageFaults = 0;
    tabelasProcessos.clear();

    for (uint16_t q = 0; q < TOTAL_BLOCOS_RAM; ++q) {
        QuadroFisicoInfo info;
        if (q < BLOCOS_RESERVADOS_SO) {
            // Blocos 0..7 (endereços 0x0000 a 0x01FF): área exclusiva do SO
            info.ocupado      = true;
            info.reservadoSO  = true;
            info.pidDono      = 0;
            info.blocoLogico  = q;
        } else {
            info.ocupado      = false;
            info.reservadoSO  = false;
            info.pidDono      = -1;
            info.blocoLogico  = 0;
        }
        info.clockCarga   = 0;
        info.ultimoAcesso = 0;
        tabelaQuadros[q]  = info;
    }
}

void MMU::definirPoliticaSubstituicao(SubstituicaoCallback callback) noexcept {
    callbackSubstituicao = callback;
}

void MMU::definirGanchosSubstituicao(CargaBlocoCallback aoCarregar,
                                     LiberacaoProcessoCallback aoLiberar) noexcept {
    callbackCargaBloco = aoCarregar;
    callbackLiberacaoProcesso = aoLiberar;
}

// ============================================================================
// 3. MAPEAMENTO E ALOCAÇÃO DE BLOCOS POR PROCESSO
// ============================================================================

void MMU::registrarProcesso(int pid) {
    garantirInicializacaoMMU();
    if (tabelasProcessos.find(pid) == tabelasProcessos.end()) {
        tabelasProcessos[pid] = std::array<EntradaTabelaBlocos, TOTAL_BLOCOS_RAM>{};
    }
}

void MMU::mapearBloco(int pid, uint16_t blocoLogico, uint16_t quadroFisico) {
    garantirInicializacaoMMU();

    if (blocoLogico >= TOTAL_BLOCOS_RAM) {
        throw std::out_of_range("MMU::mapearBloco - Bloco logico fora do limite: " +
                                std::to_string(blocoLogico));
    }
    if (quadroFisico < PRIMEIRO_BLOCO_USER || quadroFisico >= TOTAL_BLOCOS_RAM) {
        throw std::runtime_error("SEGFAULT MMU: Tentativa de mapear bloco em quadro reservado ao SO!");
    }
    if (quadroFisico >= PRIMEIRO_BLOCO_USER + limiteQuadrosUsuario) {
        throw std::out_of_range("MMU::mapearBloco - Quadro fisico excede o limite configurado");
    }

    registrarProcesso(pid);

    // Se o quadro físico estava ocupado por outro processo/bloco, invalida a entrada anterior
    if (tabelaQuadros[quadroFisico].ocupado && tabelaQuadros[quadroFisico].pidDono >= 0) {
        int pidAntigo = tabelaQuadros[quadroFisico].pidDono;
        uint16_t blocoAntigo = tabelaQuadros[quadroFisico].blocoLogico;
        auto it = tabelasProcessos.find(pidAntigo);
        if (it != tabelasProcessos.end() && blocoAntigo < TOTAL_BLOCOS_RAM) {
            it->second[blocoAntigo].presente = false;
        }
    }

    const uint32_t cicloAtual = static_cast<uint32_t>(clockGlobal >= 0 ? clockGlobal : 0);

    // Atualiza o descritor do quadro físico
    tabelaQuadros[quadroFisico].ocupado      = true;
    tabelaQuadros[quadroFisico].reservadoSO  = false;
    tabelaQuadros[quadroFisico].pidDono      = pid;
    tabelaQuadros[quadroFisico].blocoLogico  = blocoLogico;
    tabelaQuadros[quadroFisico].clockCarga   = cicloAtual;
    tabelaQuadros[quadroFisico].ultimoAcesso = cicloAtual;

    // Atualiza a Tabela de Blocos do processo
    EntradaTabelaBlocos& entrada = tabelasProcessos[pid][blocoLogico];
    entrada.quadroFisico = quadroFisico;
    entrada.presente     = true;
    entrada.modificado   = false;
    entrada.referenciado = true;
    entrada.clockCarga   = cicloAtual;
    entrada.ultimoAcesso = cicloAtual;

    // Limpa as 64 palavras do bloco físico recém-alocado na RAM
    const uint16_t baseFisica = comporEnderecoFisico(quadroFisico, 0);
    for (uint16_t offset = 0; offset < TAM_BLOCO; ++offset) {
        RAM[baseFisica + offset] = 0;
    }

    // avisa o modulo de substituicao (FIFO / swap-in)
    if (callbackCargaBloco != nullptr) {
        callbackCargaBloco(pid, blocoLogico, quadroFisico);
    }
}

int MMU::alocarBloco(int pid, uint16_t blocoLogico) {
    garantirInicializacaoMMU();

    if (blocoLogico >= TOTAL_BLOCOS_RAM) {
        throw std::out_of_range("MMU::alocarBloco - Bloco logico invalido: " +
                                std::to_string(blocoLogico));
    }

    registrarProcesso(pid);

    // Se o bloco já estiver presente para este processo, reutiliza o quadro atual
    if (tabelasProcessos[pid][blocoLogico].presente) {
        return static_cast<int>(tabelasProcessos[pid][blocoLogico].quadroFisico);
    }

    // Procura o primeiro quadro físico livre dentro do limite configurado de usuário
    const uint16_t ultimoQuadroPermitido = PRIMEIRO_BLOCO_USER + limiteQuadrosUsuario;
    for (uint16_t q = PRIMEIRO_BLOCO_USER; q < ultimoQuadroPermitido && q < TOTAL_BLOCOS_RAM; ++q) {
        if (!tabelaQuadros[q].ocupado) {
            mapearBloco(pid, blocoLogico, q);
            return static_cast<int>(q);
        }
    }

    // Memória cheia: aciona a política de substituição (FIFO / LRU - Integrante 2), se configurada
    if (callbackSubstituicao != nullptr) {
        int quadroVitima = callbackSubstituicao(pid, blocoLogico);
        if (quadroVitima >= static_cast<int>(PRIMEIRO_BLOCO_USER) &&
            quadroVitima < static_cast<int>(ultimoQuadroPermitido)) {
            mapearBloco(pid, blocoLogico, static_cast<uint16_t>(quadroVitima));
            return quadroVitima;
        }
    }

    return -1; // Sem quadros disponíveis e sem política de substituição capaz de liberar
}

void MMU::marcarBlocoModificado(int pid, uint16_t blocoLogico) {
    auto it = tabelasProcessos.find(pid);
    if (it != tabelasProcessos.end() && blocoLogico < TOTAL_BLOCOS_RAM) {
        EntradaTabelaBlocos& entrada = it->second[blocoLogico];
        if (entrada.presente) {
            entrada.modificado = true;
        }
    }
}

void MMU::desalocarBloco(int pid, uint16_t blocoLogico) {
    garantirInicializacaoMMU();
    auto it = tabelasProcessos.find(pid);
    if (it == tabelasProcessos.end() || blocoLogico >= TOTAL_BLOCOS_RAM) {
        return;
    }

    EntradaTabelaBlocos& entrada = it->second[blocoLogico];
    if (entrada.presente) {
        uint16_t q = entrada.quadroFisico;
        if (q >= PRIMEIRO_BLOCO_USER && q < TOTAL_BLOCOS_RAM) {
            tabelaQuadros[q].ocupado      = false;
            tabelaQuadros[q].pidDono      = -1;
            tabelaQuadros[q].blocoLogico  = 0;
            tabelaQuadros[q].clockCarga   = 0;
            tabelaQuadros[q].ultimoAcesso = 0;
        }
        entrada = EntradaTabelaBlocos{};
    }
}

void MMU::desalocarProcesso(int pid) {
    garantirInicializacaoMMU();
    auto it = tabelasProcessos.find(pid);
    if (it == tabelasProcessos.end()) {
        return;
    }

    for (uint16_t b = 0; b < TOTAL_BLOCOS_RAM; ++b) {
        if (it->second[b].presente) {
            uint16_t q = it->second[b].quadroFisico;
            if (q >= PRIMEIRO_BLOCO_USER && q < TOTAL_BLOCOS_RAM) {
                tabelaQuadros[q].ocupado      = false;
                tabelaQuadros[q].pidDono      = -1;
                tabelaQuadros[q].blocoLogico  = 0;
                tabelaQuadros[q].clockCarga   = 0;
                tabelaQuadros[q].ultimoAcesso = 0;
            }
        }
    }
    tabelasProcessos.erase(it);

    // limpa os blocos desse processo do swap
    if (callbackLiberacaoProcesso != nullptr) {
        callbackLiberacaoProcesso(pid);
    }
}

// ============================================================================
// 4. TRADUÇÃO DE ENDEREÇOS E ACESSO À MEMÓRIA POR PROCESSO
// ============================================================================

uint16_t MMU::traduzirEndereco(int pid,
                               uint16_t enderecoLogico,
                               bool escrita,
                               bool alocarSeAusente) {
    garantirInicializacaoMMU();

    if (pid <= 0) {
        throw std::runtime_error("SEGFAULT MMU: PID invalido para traducao de endereco!");
    }

    // 1) Fatiamento de bits: separa o endereço de 16 bits em [Bloco (10 bits) | Offset (6 bits)]
    const EnderecoFatiado fatia = fatiarEndereco(enderecoLogico);

    registrarProcesso(pid);
    EntradaTabelaBlocos& entrada = tabelasProcessos[pid][fatia.bloco];

    // 2) Verifica presença na Tabela de Blocos do processo
    if (!entrada.presente) {
        pageFaults++;
        if (alocarSeAusente || callbackSubstituicao != nullptr) {
            int quadro = alocarBloco(pid, fatia.bloco);
            if (quadro < 0) {
                throw std::runtime_error("MMU PAGE FAULT: Memoria principal cheia ao alocar bloco " +
                                         std::to_string(fatia.bloco) + " para o PID " +
                                         std::to_string(pid));
            }
        } else {
            throw std::runtime_error("MMU PAGE FAULT: Bloco logico " +
                                     std::to_string(fatia.bloco) +
                                     " nao esta presente na RAM para o PID " +
                                     std::to_string(pid));
        }
    } else {
        pageHits++;
    }

    // 3) Atualiza metadados de acesso para políticas de substituição (LRU / Dirty Bit)
    const uint32_t cicloAtual = static_cast<uint32_t>(clockGlobal >= 0 ? clockGlobal : 0);
    entrada.referenciado = true;
    entrada.ultimoAcesso = cicloAtual;
    if (escrita) {
        entrada.modificado = true;
    }

    const uint16_t quadroFisico = entrada.quadroFisico;
    if (quadroFisico < PRIMEIRO_BLOCO_USER || quadroFisico >= TOTAL_BLOCOS_RAM) {
        throw std::runtime_error("SEGFAULT MMU: Quadro fisico mapeado invade area reservada do SO!");
    }
    tabelaQuadros[quadroFisico].ultimoAcesso = cicloAtual;

    // 4) Compõe o endereço físico final combinando o quadro físico com o deslocamento interno
    return comporEnderecoFisico(quadroFisico, fatia.offset);
}

uint16_t MMU::lerMemoriaProcesso(int pid, uint16_t enderecoLogico, bool alocarSeAusente) {
    const uint16_t enderecoFisico = traduzirEndereco(pid, enderecoLogico, false, alocarSeAusente);
    return LerMemoria(enderecoFisico);
}

void MMU::escreverMemoriaProcesso(int pid, uint16_t enderecoLogico, uint16_t dado, bool alocarSeAusente) {
    const uint16_t enderecoFisico = traduzirEndereco(pid, enderecoLogico, true, alocarSeAusente);
    EscreverMemoria(enderecoFisico, dado);
}

// ============================================================================
// 5. CONSULTAS DE ESTADO E TELEMETRIA DA MMU
// ============================================================================

bool MMU::blocoEstaPresente(int pid, uint16_t blocoLogico) {
    garantirInicializacaoMMU();
    auto it = tabelasProcessos.find(pid);
    if (it == tabelasProcessos.end() || blocoLogico >= TOTAL_BLOCOS_RAM) {
        return false;
    }
    return it->second[blocoLogico].presente;
}

EntradaTabelaBlocos MMU::obterEntradaBloco(int pid, uint16_t blocoLogico) {
    garantirInicializacaoMMU();
    auto it = tabelasProcessos.find(pid);
    if (it == tabelasProcessos.end() || blocoLogico >= TOTAL_BLOCOS_RAM) {
        return EntradaTabelaBlocos{};
    }
    return it->second[blocoLogico];
}

const QuadroFisicoInfo& MMU::obterQuadroFisico(uint16_t quadroFisico) {
    garantirInicializacaoMMU();
    if (quadroFisico >= TOTAL_BLOCOS_RAM) {
        throw std::out_of_range("MMU::obterQuadroFisico - Indice de quadro invalido");
    }
    return tabelaQuadros[quadroFisico];
}

uint16_t MMU::obterLimiteQuadrosUsuario() noexcept {
    garantirInicializacaoMMU();
    return limiteQuadrosUsuario;
}

uint16_t MMU::obterQuadrosUsuarioOcupados() noexcept {
    garantirInicializacaoMMU();
    uint16_t ocupados = 0;
    const uint16_t limite = PRIMEIRO_BLOCO_USER + limiteQuadrosUsuario;
    for (uint16_t q = PRIMEIRO_BLOCO_USER; q < limite && q < TOTAL_BLOCOS_RAM; ++q) {
        if (tabelaQuadros[q].ocupado) {
            ++ocupados;
        }
    }
    return ocupados;
}

uint16_t MMU::obterQuadrosUsuarioLivres() noexcept {
    return static_cast<uint16_t>(obterLimiteQuadrosUsuario() - obterQuadrosUsuarioOcupados());
}

uint32_t MMU::obterPageHits() noexcept {
    return pageHits;
}

uint32_t MMU::obterPageFaults() noexcept {
    return pageFaults;
}

// ============================================================================
// FUNÇÕES MEDIADORAS DE ACESSO À RAM E AO DISCO
// ============================================================================

uint16_t LerMemoria(uint16_t endereco) {
    if (endereco < OS_RESERVED_MEM) {
        throw std::runtime_error("SEGFAULT: Tentativa de leitura em area restrita do SO!");
    }
    clockGlobal++;      // Acesso a memória consome 1 ciclo
    acessosMemoria++;
    return RAM[endereco];
}

void EscreverMemoria(uint16_t endereco, uint16_t dado) {
    if (endereco < OS_RESERVED_MEM) {
        throw std::runtime_error("SEGFAULT: Tentativa de escrita em area restrita do SO!");
    }
    clockGlobal++;
    acessosMemoria++;
    RAM[endereco] = dado;
}

uint16_t LerMemoriaProcesso(int pid, uint16_t enderecoLogico) {
    return MMU::lerMemoriaProcesso(pid, enderecoLogico, false);
}

void EscreverMemoriaProcesso(int pid, uint16_t enderecoLogico, uint16_t dado) {
    MMU::escreverMemoriaProcesso(pid, enderecoLogico, dado, true);
}

int LerDisco(uint16_t dadoBuscado, const std::vector<uint16_t>& Disco) {
    acessosDisco++;
    for (size_t i = 0; i < Disco.size(); i++) {
        clockGlobal += 50;                  // Penalidade: 50 clocks por setor percorrido
        if (Disco[i] == dadoBuscado) return static_cast<int>(i);
    }
    return -1;
}