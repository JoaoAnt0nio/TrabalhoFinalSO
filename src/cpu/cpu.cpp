#include "cpu.hpp"
#include <stdexcept>

// ----------------------------------------------------------------------------
// Construtor e Controle Básico da CPU
// ----------------------------------------------------------------------------
CPU::CPU() {
    reset();
}

void CPU::reset() {
    pidAtual = 0;
    regBank.reset();
    regBank.setPC(OS_RESERVED_MEM); // Inicia apontando para o início da área do job na RAM
    controlUnit.reset();            // Limpa a flag de HALT da UC
}

void CPU::carregarContexto(int pid, const CPUContext& contexto) {
    if (pid <= 0) {
        throw std::invalid_argument("CPU: o PID do processo deve ser positivo");
    }
    pidAtual = pid;
    regBank.setContext(contexto);
    controlUnit.reset();
}

void CPU::setPC(uint16_t startAddress) {
    regBank.setPC(startAddress);
}

bool CPU::isHalted() const {
    return controlUnit.isHalted();
}

RegisterBank& CPU::getRegisterBank() {
    return regBank;
}

const RegisterBank& CPU::getRegisterBank() const {
    return regBank;
}

ULA& CPU::getULA() {
    return ula;
}

const ULA& CPU::getULA() const {
    return ula;
}

ControlUnit& CPU::getControlUnit() {
    return controlUnit;
}

const ControlUnit& CPU::getControlUnit() const {
    return controlUnit;
}

// ----------------------------------------------------------------------------
// Ciclo de Instrução (Busca -> Decodificação -> Execução)
// ----------------------------------------------------------------------------
void CPU::step() {
    controlUnit.step(regBank, ula, pidAtual);
}

// ----------------------------------------------------------------------------
// Impressão do Estado da CPU
// ----------------------------------------------------------------------------
void CPU::imprimirEstado(std::ostream& out) const {
    regBank.imprimirEstado(out);
}
