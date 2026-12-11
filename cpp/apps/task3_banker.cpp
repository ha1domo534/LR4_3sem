// Задание 3, вариант 1. Алгоритм банкира.
//
//   ./task3_banker [файл]   (по умолчанию data/banker.txt)
//
// Формат файла: n m, Available (m чисел), матрица Max (n×m), матрица Allocation (n×m).

#include "banker.h"

#include <cstdio>
#include <fstream>
#include <iostream>

namespace {

void printState(const lr4::Banker& b) {
    const lr4::Matrix need = b.need();
    std::printf("Процесс   Allocation   Max          Need\n");
    for (int i = 0; i < b.processes(); i++) {
        const auto idx = static_cast<std::size_t>(i);
        std::printf("P%-8d %-12s %-12s %s\n", i, lr4::formatVec(b.allocation()[idx]).c_str(),
                    lr4::formatVec(b.maximum()[idx]).c_str(), lr4::formatVec(need[idx]).c_str());
    }
    std::printf("Available: %s\n", lr4::formatVec(b.available()).c_str());
}

void printSafety(const lr4::Banker& b) {
    if (auto seq = b.safeSequence()) {
        std::printf("Состояние безопасно, последовательность: ");
        for (std::size_t i = 0; i < seq->size(); i++) std::printf("%sP%d", i ? " -> " : "", (*seq)[i]);
        std::printf("\n");
    } else {
        std::printf("Состояние НЕБЕЗОПАСНО\n");
    }
}

}  // namespace

int main(int argc, char* argv[]) {
    const std::string path = argc > 1 ? argv[1] : "data/banker.txt";
    std::ifstream in(path);
    if (!in) {
        std::cerr << "Не удалось открыть " << path << "\n";
        return 1;
    }
    try {
        lr4::Banker banker = lr4::Banker::fromStream(in);
        std::printf("Исходное состояние (%s):\n", path.c_str());
        printState(banker);
        printSafety(banker);

        // Запросы из классического примера: допустимый, превышающий свободные ресурсы
        // и приводящий в небезопасное состояние.
        std::printf("\nПроверка отдельных запросов:\n");
        struct Probe {
            int pid;
            lr4::Vec req;
        };
        for (const Probe& p : {Probe{1, {1, 0, 2}}, Probe{4, {3, 3, 0}}, Probe{0, {0, 2, 0}}, Probe{2, {7, 0, 0}}}) {
            if (static_cast<int>(p.req.size()) != banker.resources() || p.pid >= banker.processes()) continue;
            lr4::RequestResult r = banker.request(p.pid, p.req);
            std::printf("  P%d запрашивает %s: %s\n", p.pid, lr4::formatVec(p.req).c_str(),
                        lr4::requestResultName(r).c_str());
        }
        printSafety(banker);

        std::printf("\nМногопоточная модель: каждый процесс — поток, запрашивающий ресурсы порциями\n");
        lr4::BankerSimulation sim(banker);
        for (const auto& e : sim.run(16)) std::printf("  P%d: %s\n", e.pid, e.text.c_str());
        std::printf("Итог: Available = %s (все ресурсы возвращены)\n", lr4::formatVec(sim.banker().available()).c_str());
    } catch (const std::exception& e) {
        std::cerr << "Ошибка во входных данных: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
