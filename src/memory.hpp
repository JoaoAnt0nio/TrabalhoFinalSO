#ifndef MEMORY_HPP
#define MEMORY_HPP

#include "defines.hpp"
#include <vector>
#include <array>
#include <unordered_map>
#include <cstdint>

extern uint16_t RAM[TAM_RAM];

// Estatísticas globais do sistema
extern int clockGlobal;
extern int instExecutadas;
extern int acessosMemoria;
extern int acessosDisco;

// ============================================================================
// GERENCIAMENTO DE MEMÓRIA (MODELO TANENBAUM) - INTEGRANTE 1
// ============================================================================

/**
 * EnderecoFatiado - Representa a divisão em bits de um endereço lógico de 16 bits:
 *   - bloco  (bits [15:6]): Identificador do bloco lógico (0 a 1023)
 *   - offset (bits  [5:0]): Deslocamento interno dentro do bloco (0 a 63)
 */
struct EnderecoFatiado {
    uint16_t bloco;  ///< Bits superiores [15:6]: Número do bloco/página (10 bits)
    uint16_t offset; ///< Bits inferiores  [5:0]: Deslocamento interno (6 bits)
};

/**
 * EntradaTabelaBlocos - Entrada da Tabela de Blocos/Páginas de um processo (Modelo Tanenbaum)
 */
struct EntradaTabelaBlocos {
    uint16_t quadroFisico = 0;     ///< Índice do quadro (bloco físico) na RAM (8..1023)
    bool presente         = false; ///< Bit P (Presente/Ausente na RAM)
    bool modificado       = false; ///< Bit M (Dirty bit: bloco foi modificado por escrita)
    bool referenciado     = false; ///< Bit R (Referenced bit: bloco foi lido ou escrito)
    uint32_t clockCarga   = 0;     ///< Ciclo de clock em que entrou na RAM (para FIFO - Integrante 2)
    uint32_t ultimoAcesso = 0;     ///< Ciclo de clock do último acesso (para LRU - Integrante 2)
};

/**
 * QuadroFisicoInfo - Descritor de um bloco físico (frame) da memória principal unificada
 */
struct QuadroFisicoInfo {
    bool ocupado          = false; ///< Indica se o quadro físico está em uso
    bool reservadoSO      = false; ///< true para os blocos 0..7 exclusivos do SO
    int pidDono           = -1;    ///< PID do processo que ocupa este quadro (-1 se livre/SO)
    uint16_t blocoLogico  = 0;     ///< Bloco lógico do processo mapeado neste quadro
    uint32_t clockCarga   = 0;     ///< Timestamp de carga na RAM (suporte a FIFO)
    uint32_t ultimoAcesso = 0;     ///< Timestamp de último acesso (suporte a LRU)
};

/**
 * MMU - Unidade de Gerenciamento de Memória (Modelo Tanenbaum)
 *
 * Responsabilidades (Integrante 1):
 * 1. Fatiamento de bits (Bit-Slicing) do endereço de 16 bits em [Bloco | Offset].
 * 2. Mapeamento funcional de blocos lógicos por processo para quadros físicos
 *    na memória principal unificada (RAM), permitindo que múltiplos processos
 *    coexistam na RAM sem colisão no endereço base 0x0200 (512).
 * 3. Proteção de memória entre processos e proteção da área do SO (blocos 0..7).
 * 4. Ganchos (callbacks e metadados temporais) prontos para as políticas de
 *    substituição FIFO e LRU (Integrante 2) e execução Multicore (Integrante 3).
 */
class MMU {
public:
    /**
     * Assinatura de callback para política de substituição (Integrante 2: FIFO / LRU).
     * Recebe o PID solicitante e o bloco lógico que causou Page/Block Fault,
     * escolhe uma vítima, realiza o swap e retorna o índice do quadro físico liberado
     * (ou -1 caso não seja possível liberar).
     */
    using SubstituicaoCallback = int (*)(int pidSolicitante, uint16_t blocoLogico);

    // Usados pelo modulo de substituicao: um e chamado depois de mapear um bloco
    // (pra trazer do swap) e o outro quando o processo e desalocado.
    using CargaBlocoCallback = void (*)(int pid, uint16_t blocoLogico, uint16_t quadroFisico);
    using LiberacaoProcessoCallback = void (*)(int pid);

    // --- 1. Operações de Fatiamento de Bits (Bit-Slicing) -------------------
    static EnderecoFatiado fatiarEndereco(uint16_t enderecoLogico) noexcept;
    static uint16_t extrairBloco(uint16_t enderecoLogico) noexcept;
    static uint16_t extrairOffset(uint16_t enderecoLogico) noexcept;
    static uint16_t comporEnderecoFisico(uint16_t quadroFisico, uint16_t offset) noexcept;

    // --- 2. Inicialização e Configuração da Memória Unificada ---------------
    /**
     * Reinicia as tabelas da MMU.
     * @param maxQuadrosUsuario Limite de quadros físicos de usuário ativos
     *        (padrão: TOTAL_BLOCOS_USUARIO = 1016; pode ser reduzido para
     *        forçar substituições FIFO/LRU em testes com poucos processos).
     */
    static void inicializar(uint16_t maxQuadrosUsuario = TOTAL_BLOCOS_USUARIO);

    /** Define o callback de substituição de blocos (FIFO/LRU - Integrante 2) */
    static void definirPoliticaSubstituicao(SubstituicaoCallback callback) noexcept;

    static void definirGanchosSubstituicao(CargaBlocoCallback aoCarregar,
                                           LiberacaoProcessoCallback aoLiberar) noexcept;

    // --- 3. Mapeamento e Alocação de Blocos por Processo --------------------
    static void registrarProcesso(int pid);
    static int alocarBloco(int pid, uint16_t blocoLogico);
    static void mapearBloco(int pid, uint16_t blocoLogico, uint16_t quadroFisico);
    static void desalocarBloco(int pid, uint16_t blocoLogico);
    static void desalocarProcesso(int pid);

    // --- 4. Tradução de Endereços e Acesso à Memória por Processo -----------
    /**
     * Traduz um endereço lógico de 16 bits do processo `pid` para o endereço
     * físico real na RAM unificada.
     * @param pid             Identificador do processo dono do espaço de endereçamento
     * @param enderecoLogico  Endereço lógico relativo ao processo (0x0000..0xFFFF)
     * @param escrita         Se true, marca o bit Modificado (Dirty) na tabela
     * @param alocarSeAusente Se true, aloca automaticamente um bloco livre em caso de falta
     * @return Endereço físico na RAM (sempre >= OS_RESERVED_MEM)
     */
    static uint16_t traduzirEndereco(int pid,
                                     uint16_t enderecoLogico,
                                     bool escrita = false,
                                     bool alocarSeAusente = false);

    static uint16_t lerMemoriaProcesso(int pid, uint16_t enderecoLogico, bool alocarSeAusente = false);
    static void escreverMemoriaProcesso(int pid, uint16_t enderecoLogico, uint16_t dado, bool alocarSeAusente = true);

    // --- 5. Consultas de Estado e Telemetria da MMU -------------------------
    static bool blocoEstaPresente(int pid, uint16_t blocoLogico);
    static EntradaTabelaBlocos obterEntradaBloco(int pid, uint16_t blocoLogico);
    static const QuadroFisicoInfo& obterQuadroFisico(uint16_t quadroFisico);
    static uint16_t obterLimiteQuadrosUsuario() noexcept;
    static uint16_t obterQuadrosUsuarioOcupados() noexcept;
    static uint16_t obterQuadrosUsuarioLivres() noexcept;
    static uint32_t obterPageHits() noexcept;
    static uint32_t obterPageFaults() noexcept;

private:
    static std::array<QuadroFisicoInfo, TOTAL_BLOCOS_RAM> tabelaQuadros;
    static std::unordered_map<int, std::array<EntradaTabelaBlocos, TOTAL_BLOCOS_RAM>> tabelasProcessos;
    static uint16_t limiteQuadrosUsuario;
    static uint32_t pageHits;
    static uint32_t pageFaults;
    static SubstituicaoCallback callbackSubstituicao;
    static CargaBlocoCallback callbackCargaBloco;
    static LiberacaoProcessoCallback callbackLiberacaoProcesso;
};

// ============================================================================
// INTERFACE DE MEMÓRIA E DISCO (Módulo de I/O e Compatibilidade)
// ============================================================================

/**
 * LerMemoria - Interface mediadora de leitura física da RAM
 * @param endereco Endereço físico a ser lido
 * @return Valor armazenado no endereço
 * @throws std::runtime_error se endereço estiver na área reservada do SO
 */
uint16_t LerMemoria(uint16_t endereco);

/**
 * EscreverMemoria - Interface mediadora de escrita física da RAM
 * @param endereco Endereço físico a ser escrito
 * @param dado     Valor a ser armazenado
 * @throws std::runtime_error se endereço estiver na área reservada do SO
 */
void EscreverMemoria(uint16_t endereco, uint16_t dado);

/**
 * LerMemoriaProcesso / EscreverMemoriaProcesso - Funções mediadoras que
 * utilizam o fatiamento de bits da MMU (Modelo Tanenbaum) para acessar a RAM.
 */
uint16_t LerMemoriaProcesso(int pid, uint16_t enderecoLogico);
void EscreverMemoriaProcesso(int pid, uint16_t enderecoLogico, uint16_t dado);

/**
 * LerDisco - Interface de Disco Simulado (Penalidade de I/O)
 * @param dadoBuscado Valor a ser procurado no disco
 * @param Disco       Vetor representando o disco
 * @return Índice onde o dado foi encontrado, ou -1 se não encontrado
 */
int LerDisco(uint16_t dadoBuscado, const std::vector<uint16_t>& Disco);

#endif // MEMORY_HPP 