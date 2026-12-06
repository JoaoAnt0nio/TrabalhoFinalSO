#include "src/scheduler/scheduler.hpp"
#include <cassert>
#include <iostream>

int main() {
    std::vector<PCB> pcbs(4);
    const std::size_t tamanhos[] = {4, 1, 2, 1};
    const int prioridades[] = {2, 3, 1, 1};
    for (std::size_t i = 0; i < pcbs.size(); ++i) {
        pcbs[i].pid = static_cast<int>(i) + 1;
        pcbs[i].tamanhoCodigo = tamanhos[i];
        pcbs[i].prioridade = prioridades[i];
    }
    auto testar = [&](PoliticaEscalonamento politica, std::vector<std::size_t> esperado) {
        Scheduler fila(politica);
        for (std::size_t i = 0; i < pcbs.size(); ++i) fila.enfileirar(i);
        for (auto indice : esperado) assert(fila.selecionar(pcbs) == indice);
        assert(fila.vazio());
    };
    testar(PoliticaEscalonamento::FCFS, {0, 1, 2, 3});
    testar(PoliticaEscalonamento::RR, {0, 1, 2, 3});
    testar(PoliticaEscalonamento::SJN, {1, 3, 2, 0});
    testar(PoliticaEscalonamento::PRIORIDADE, {2, 3, 0, 1});
    Scheduler rr(PoliticaEscalonamento::RR);
    rr.enfileirar(0); rr.enfileirar(1);
    auto interrompido = rr.selecionar(pcbs);
    rr.enfileirar(interrompido);
    assert(rr.selecionar(pcbs) == 1);
    assert(rr.selecionar(pcbs) == 0);
    std::cout << "Escalonadores: ordem, desempates e reenfileiramento OK\n";
}
