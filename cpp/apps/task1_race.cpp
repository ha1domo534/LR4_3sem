// Задание 1. Гонка потоков со случайными символами ASCII и сравнение примитивов синхронизации.
//
//   ./task1_race [потоков] [символов на поток] [примитив|all]
//   по умолчанию: 6 потоков, 20000 символов, все примитивы
//
// Время каждой гонки измеряется секундомером (std::chrono::steady_clock — аналог Stopwatch).
// Подробный бенчмарк — программа sync_bench (Google Benchmark — аналог BenchmarkDotNet).

#include "race.h"

#include <cstdio>
#include <iostream>
#include <string>

namespace {

bool parsePositive(const char* text, int maxValue, int& out) {
    try {
        std::size_t used = 0;
        const long v = std::stol(text, &used);
        if (used != std::string(text).size() || v < 1 || v > maxValue) return false;
        out = static_cast<int>(v);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

void printRace(const lr4::RaceResult& r, int threads) {
    std::printf("\n=== %s: %.2f мс, целостность: %s\n", lr4::primitiveName(r.primitive).c_str(), r.milliseconds,
                r.consistent ? "все символы на месте" : "ПОТЕРЯ ДАННЫХ");
    // Участок из середины трассы: какой поток какой символ записал.
    const std::size_t shown = std::min<std::size_t>(r.track.size(), 48);
    const std::size_t from = (r.track.size() - shown) / 2;
    std::size_t switches = 0;
    for (std::size_t i = 1; i < r.owners.size(); i++) switches += r.owners[i] != r.owners[i - 1] ? 1 : 0;
    std::printf("  смен владельца трассы: %zu из %zu записей\n", switches, r.owners.size());
    std::printf("  трасса:  %s\n  потоки:  ", r.track.substr(from, shown).c_str());
    for (std::size_t i = from; i < from + shown; i++) std::printf("%d", r.owners[i]);
    std::printf("\n  финиш:   ");
    for (std::size_t i = 0; i < r.finishOrder.size(); i++) {
        std::printf("%s%d-й поток %d", i ? ", " : "", static_cast<int>(i) + 1, r.finishOrder[i]);
    }
    std::printf("\n");
    (void)threads;
}

}  // namespace

int main(int argc, char* argv[]) {
    int threads = 6, perThread = 20000;
    std::string which = "all";
    if ((argc > 1 && !parsePositive(argv[1], 64, threads)) || (argc > 2 && !parsePositive(argv[2], 10000000, perThread))) {
        std::cerr << "Использование: " << argv[0] << " [потоков 1..64] [символов 1..10^7] [примитив|all]\n";
        return 1;
    }
    if (argc > 3) which = argv[3];

    std::printf("Гонка: %d потоков, по %d случайных символов ASCII (33–126)\n", threads, perThread);
    if (which == "all") {
        for (lr4::Primitive p : lr4::allPrimitives()) printRace(lr4::runRace(p, threads, perThread, 2026), threads);
    } else {
        lr4::Primitive p{};
        if (!lr4::parsePrimitive(which, p)) {
            std::cerr << "Неизвестный примитив: " << which
                      << " (mutex, semaphore, barrier, spinlock, spinwait, monitor, all)\n";
            return 1;
        }
        printRace(lr4::runRace(p, threads, perThread, 2026), threads);
    }

    // Что будет без критической секции.
    const long long expected = static_cast<long long>(threads) * perThread;
    const long long got = lr4::runLostUpdates(threads, perThread);
    std::printf("\nБез синхронизации: ожидалось %lld увеличений счётчика, получено %lld (потеряно %lld)\n", expected,
                got, expected - got);
    return 0;
}
