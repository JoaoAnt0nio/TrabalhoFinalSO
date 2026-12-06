#ifndef SCHEDULER_HPP
#define SCHEDULER_HPP
#include "../kernel/pcb.hpp"
#include <cstddef>
#include <deque>
#include <string_view>
#include <vector>

enum class PoliticaEscalonamento { FCFS, SJN, RR, PRIORIDADE };
// A fila guarda indices dos PCBs; o Multicore continua responsavel pelo contexto.
class Scheduler {
public:
    explicit Scheduler(PoliticaEscalonamento politica);
    void enfileirar(std::size_t indice);
    bool vazio() const noexcept;
    std::size_t selecionar(const std::vector<PCB>& processos);
    static bool interpretarPolitica(std::string_view texto, PoliticaEscalonamento& politica);
    static const char* nome(PoliticaEscalonamento politica);
private:
    PoliticaEscalonamento politica;
    std::deque<std::size_t> fila;
};
#endif
