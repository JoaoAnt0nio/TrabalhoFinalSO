#include "scheduler.hpp"
#include <stdexcept>
Scheduler::Scheduler(PoliticaEscalonamento politica) : politica(politica) {}
void Scheduler::enfileirar(std::size_t indice) { fila.push_back(indice); }
bool Scheduler::vazio() const noexcept { return fila.empty(); }
std::size_t Scheduler::selecionar(const std::vector<PCB>& processos) {
    if (vazio()) throw std::logic_error("Fila de prontos vazia");
    auto melhor = fila.begin();
    // FCFS e RR retiram da frente; comparacoes estritas preservam a ordem nos empates.
    if (politica == PoliticaEscalonamento::SJN || politica == PoliticaEscalonamento::PRIORIDADE) {
        for (auto it = fila.begin(); it != fila.end(); ++it) {
            if (politica == PoliticaEscalonamento::SJN &&
                processos.at(*it).tamanhoCodigo < processos.at(*melhor).tamanhoCodigo)
                melhor = it;
            else if (politica == PoliticaEscalonamento::PRIORIDADE &&
                     processos.at(*it).prioridade < processos.at(*melhor).prioridade)
                melhor = it;
        }
    }
    const auto indice = *melhor;
    fila.erase(melhor);
    return indice;
}
bool Scheduler::interpretarPolitica(std::string_view texto, PoliticaEscalonamento& p) {
    if (texto == "fcfs") p = PoliticaEscalonamento::FCFS;
    else if (texto == "sjn") p = PoliticaEscalonamento::SJN;
    else if (texto == "rr") p = PoliticaEscalonamento::RR;
    else if (texto == "prioridade") p = PoliticaEscalonamento::PRIORIDADE;
    else return false;
    return true;
}
const char* Scheduler::nome(PoliticaEscalonamento p) {
    switch (p) {
        case PoliticaEscalonamento::FCFS: return "FCFS";
        case PoliticaEscalonamento::SJN: return "SJN";
        case PoliticaEscalonamento::RR: return "RR";
        case PoliticaEscalonamento::PRIORIDADE: return "Prioridade";
    }
    throw std::invalid_argument("Politica invalida");
}
