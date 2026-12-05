#include "control_unit.hpp"
#include "../../memory.hpp"
#include <stdexcept>
#include <string>

namespace {

uint16_t enderecoNoContexto(uint16_t enderecoRelativo, int pid) {
  return pid == 0 ? OS_RESERVED_MEM + enderecoRelativo : enderecoRelativo;
}

uint16_t lerNoContexto(uint16_t endereco, int pid) {
  return pid == 0 ? LerMemoria(endereco) : LerMemoriaProcesso(pid, endereco);
}

} // namespace

// ----------------------------------------------------------------------------
// Construtor e Controle Básico
// ----------------------------------------------------------------------------
ControlUnit::ControlUnit() : haltStatus(false) {}

void ControlUnit::reset() { haltStatus = false; }

bool ControlUnit::isHalted() const { return haltStatus; }

// ----------------------------------------------------------------------------
// Etapa 1: BUSCA (Fetch)
// ----------------------------------------------------------------------------
uint16_t ControlUnit::fetch(RegisterBank &regBank, int pid) {
  // Lê a instrução de 16 bits apontada pelo PC, através da Interface de
  // Memória (nunca acessando o vetor RAM diretamente).
  uint16_t pc = regBank.getPC();
  uint16_t IR = lerNoContexto(pc, pid);

  regBank.setIR(IR);
  regBank.incrementPC(); // Avança o PC para a próxima palavra

  return IR;
}

// ----------------------------------------------------------------------------
// Etapa 2: DECODIFICAÇÃO (Decode)
// ----------------------------------------------------------------------------
InstrucaoDecodificada ControlUnit::decode(uint16_t IR) const {
  InstrucaoDecodificada instr;

  instr.opcode = (IR >> 12) & 0x000F; // Bits [15:12] -> Código da Operação
  instr.regDest =
      (IR >> 8) & 0x000F; // Bits [11:8]  -> Registrador de Destino (ou Fonte 1)
  instr.regF1 =
      (IR >> 4) & 0x000F;       // Bits [7:4]   -> Primeiro Registrador Fonte
  instr.regF2 = IR & 0x000F;    // Bits [3:0]   -> Segundo Registrador Fonte
  instr.endereco = IR & 0x00FF; // Bits [7:0]   -> Endereço imediato (Tipo I)
  instr.enderecoJump = IR & 0x0FFF; // Bits [11:0]  -> Endereço absoluto (JUMP)

  return instr;
}

// ----------------------------------------------------------------------------
// Despacho para a ULA (operações puramente computacionais)
// ----------------------------------------------------------------------------
void ControlUnit::dispararULA(RegisterBank &regBank, ULA &ula, uint16_t opcode,
                              uint16_t regDest, uint16_t regF1,
                              uint16_t regF2) {
  // 1. A UC lê os operandos do RegisterBank...
  uint16_t val1 = regBank.read(regF1);
  uint16_t val2 = regBank.read(regF2);

  // 2. ...e comanda a ULA para realizar o cálculo (a UC não calcula nada).
  if (!ula.executeOpcode(opcode, val1, val2)) {
    throw std::runtime_error(
        "ControlUnit::dispararULA - Opcode invalido ou nao computacional: " +
        std::to_string(opcode));
  }

  // 3. A UC grava o resultado devolvido pela ULA de volta no destino.
  regBank.write(regDest, static_cast<uint16_t>(ula.result));
}

// ----------------------------------------------------------------------------
// Etapa 3: EXECUÇÃO (Execute)
// ----------------------------------------------------------------------------
void ControlUnit::execute(const InstrucaoDecodificada &instr,
                          RegisterBank &regBank, ULA &ula, int pid) {
  switch (instr.opcode) {

  // --- Transferência de Memória (Paradigma Load/Store) ---
  case OP_LOAD:
    regBank.write(instr.regDest,
                  lerNoContexto(enderecoNoContexto(instr.endereco, pid), pid));
    break;

  case OP_STORE: {
    const uint16_t valor = regBank.read(instr.regDest);
    if (pid == 0) {
      EscreverMemoria(enderecoNoContexto(instr.endereco, pid), valor);
    } else {
      EscreverMemoriaProcesso(pid, instr.endereco, valor);
    }
    break;
  }

  // --- Aritmética e Lógica (delegadas integralmente à ULA) ---
  case OP_ADD:
  case OP_SUB:
  case OP_AND:
  case OP_OR:
    dispararULA(regBank, ula, instr.opcode, instr.regDest, instr.regF1,
                instr.regF2);
    break;

  // --- Controle de Fluxo ---
  case OP_BEQ:
    // A UC pede à ULA para comparar (via subtração); a UC decide o desvio.
    // Obs: BEQ não é uma operação da ULA (enum operation só tem
    // ADD/SUB/AND_OP/OR_OP) — o desvio é lido a partir do resultado
    // de uma subtração: se (regDest - regF1) == 0, os valores são iguais.
    ula.execute(SUB, regBank.read(instr.regDest), regBank.read(instr.regF1));
    if (ula.result == 0) {
      // No modo lógico, a próxima busca traduz o novo PC usando o PID.
      regBank.setPC(enderecoNoContexto(instr.endereco, pid));
    }
    break;

  case OP_JUMP:
    // Salto incondicional: a UC altera o PC diretamente (não é
    // responsabilidade da ULA, conforme diretrizes do projeto).
    regBank.setPC(enderecoNoContexto(instr.enderecoJump, pid));
    break;

  // --- Sistema ---
  case OP_HALT:
    // Sinaliza ao gerenciador que o processo concluiu sua execução.
    haltStatus = true;
    break;

  default:
    throw std::runtime_error(
        "ControlUnit::execute - Opcode Invalido detectado: 0x" +
        std::to_string(instr.opcode));
  }
}

// ----------------------------------------------------------------------------
// Ciclo Completo de Instrução (Fetch -> Decode -> Execute)
// ----------------------------------------------------------------------------
void ControlUnit::step(RegisterBank &regBank, ULA &ula, int pid) {
  if (haltStatus)
    return;

  uint16_t IR = fetch(regBank, pid);
  InstrucaoDecodificada instr = decode(IR);
  execute(instr, regBank, ula, pid);

  instExecutadas++;
}
