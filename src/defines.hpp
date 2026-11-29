#ifndef DEFINES_HPP
#define DEFINES_HPP

#include <cstdint>

// Processos 
enum Opcodes {
    OP_LOAD  = 0x1, // Traz dado da Memória -> Registrador
    OP_ADD   = 0x2, // Soma
    OP_STORE = 0x3, // Salva Registrador -> Memória
    OP_SUB   = 0x4, // Subtração
    OP_AND   = 0x5, // Lógica AND
    OP_OR    = 0x6, // Lógica OR
    OP_BEQ   = 0x7, // Branch if Equal
    OP_JUMP  = 0x8, // Salto incondicional
    OP_HALT  = 0xF  // Fim do job
};

const uint32_t TAM_RAM          = 65536;
const uint16_t OS_RESERVED_MEM  = 512; // Primeiros 512 endereços são do SO (0x0000 a 0x01FF)

// ============================================================================
// GERENCIAMENTO DE MEMÓRIA (MODELO TANENBAUM) - FATIAMENTO DE BITS (16 BITS)
// ============================================================================
// Palavra de endereço de 16 bits fatiada em:
//   [15:6] -> 10 bits para o Bloco/Página (até 1024 blocos na RAM)
//   [5:0]  ->  6 bits para o Deslocamento Interno / Offset (64 palavras por bloco)
// Os primeiros 8 blocos físicos (8 * 64 = 512 palavras) são reservados ao SO.
// ============================================================================
const uint16_t BITS_ENDERECO         = 16;
const uint16_t BITS_OFFSET           = 6;
const uint16_t BITS_BLOCO            = BITS_ENDERECO - BITS_OFFSET; // 10 bits

const uint16_t TAM_BLOCO             = (1u << BITS_OFFSET);         // 64 palavras por bloco
const uint16_t MASCARA_OFFSET        = TAM_BLOCO - 1u;              // 0x003F (bits [5:0])
const uint16_t MASCARA_BLOCO         = ~MASCARA_OFFSET;             // 0xFFC0 (bits [15:6])

const uint16_t TOTAL_BLOCOS_RAM      = TAM_RAM / TAM_BLOCO;         // 1024 blocos físicos (0..1023)
const uint16_t BLOCOS_RESERVADOS_SO  = OS_RESERVED_MEM / TAM_BLOCO; // 8 blocos do SO (0..7)
const uint16_t PRIMEIRO_BLOCO_USER   = BLOCOS_RESERVADOS_SO;        // Bloco físico 8 (endereço 512)
const uint16_t TOTAL_BLOCOS_USUARIO  = TOTAL_BLOCOS_RAM - BLOCOS_RESERVADOS_SO; // 1016 blocos

#endif // DEFINES_HPP