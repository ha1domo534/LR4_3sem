// Задание 2, вариант 16. Средний возраст женщин, родивших в период от Д1 до Д2.
//
//   ./task2_maternity [размер массива] [потоков] [Д1] [Д2]
//   по умолчанию: 5000000 записей, 6 потоков, 01.01.2020 — 31.12.2023

#include "maternity.h"

#include <chrono>
#include <cstdio>
#include <iostream>
#include <string>

namespace {

bool parseCount(const char* text, long long lo, long long hi, long long& out) {
    try {
        std::size_t used = 0;
        const long long v = std::stoll(text, &used);
        if (used != std::string(text).size() || v < lo || v > hi) return false;
        out = v;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

template <typename F>
double measureMs(F&& f) {
    const auto start = std::chrono::steady_clock::now();
    f();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

}  // namespace

int main(int argc, char* argv[]) {
    long long size = 5'000'000, threads = 6;
    std::optional<lr4::Date> from = lr4::Date{1, 1, 2020}, to = lr4::Date{31, 12, 2023};
    if ((argc > 1 && !parseCount(argv[1], 1, 50'000'000, size)) || (argc > 2 && !parseCount(argv[2], 1, 256, threads))) {
        std::cerr << "Использование: " << argv[0] << " [размер 1..5·10^7] [потоков 1..256] [ДД.ММ.ГГГГ] [ДД.ММ.ГГГГ]\n";
        return 1;
    }
    if (argc > 3) from = lr4::Date::parse(argv[3]);
    if (argc > 4) to = lr4::Date::parse(argv[4]);
    if (!from || !to || !(*from <= *to)) {
        std::cerr << "Ошибка: даты в формате ДД.ММ.ГГГГ, начало периода не позже конца\n";
        return 1;
    }

    std::printf("Записей: %lld, потоков: %lld, период: %s — %s\n", size, threads, from->toString().c_str(),
                to->toString().c_str());
    std::vector<lr4::MaternityRecord> records;
    const double genMs = measureMs([&] { records = lr4::generateRecords(static_cast<std::size_t>(size), 16); });
    std::printf("Генерация данных: %.1f мс\n", genMs);
    std::printf("Пример записи: %s, род. %s, ребёнок %s\n", records[0].fullName.c_str(),
                records[0].motherBirth.toString().c_str(), records[0].childBirth.toString().c_str());

    lr4::AgeStatistics seq, par;
    const double seqMs = measureMs([&] { seq = lr4::averageAgeSequential(records, *from, *to); });
    const double parMs = measureMs([&] { par = lr4::averageAgeParallel(records, *from, *to, static_cast<int>(threads)); });

    std::printf("\nБез многопоточности: %.2f мс — родивших %lld, средний возраст %.4f лет\n", seqMs, seq.count,
                seq.average());
    std::printf("С многопоточностью:  %.2f мс — родивших %lld, средний возраст %.4f лет\n", parMs, par.count,
                par.average());
    std::printf("Ускорение: %.2f раза; результаты %s\n", seqMs / parMs,
                seq.count == par.count && seq.ageSum == par.ageSum ? "совпадают" : "РАЗЛИЧАЮТСЯ");
    return 0;
}
