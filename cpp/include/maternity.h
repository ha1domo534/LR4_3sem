#pragma once

// Задание 2, вариант 16. Сведения роддома: ФИО женщины, дата рождения женщины,
// дата рождения ребёнка. Найти средний возраст женщин, родивших в период от Д1 до Д2.
// Возраст считается полным числом лет на дату рождения ребёнка.

#include <optional>
#include <string>
#include <vector>

namespace lr4 {

struct Date {
    int day = 1;
    int month = 1;
    int year = 2000;

    [[nodiscard]] long long toDays() const;   // номер дня от 01.01.1970
    [[nodiscard]] std::string toString() const;
    static std::optional<Date> parse(const std::string& text);   // ДД.ММ.ГГГГ
    static bool isValid(int day, int month, int year);
};

bool operator<=(const Date& a, const Date& b);

struct MaternityRecord {
    std::string fullName;
    Date motherBirth;
    Date childBirth;
};

// Полных лет на дату date для человека, родившегося born.
int fullYears(const Date& born, const Date& date);

struct AgeStatistics {
    long long count = 0;          // число женщин, родивших в периоде
    long long ageSum = 0;         // сумма возрастов (полных лет)
    [[nodiscard]] double average() const { return count ? static_cast<double>(ageSum) / static_cast<double>(count) : 0.0; }
};

std::vector<MaternityRecord> generateRecords(std::size_t count, unsigned seed);

// Последовательная обработка элементов [begin; end).
AgeStatistics averageAgeSequential(const std::vector<MaternityRecord>& records, const Date& from, const Date& to,
                                   std::size_t begin = 0, std::size_t end = static_cast<std::size_t>(-1));

// Параллельная обработка: массив делится на threads равных частей, каждый поток считает
// свою частичную сумму без общих данных, затем частичные результаты складываются.
AgeStatistics averageAgeParallel(const std::vector<MaternityRecord>& records, const Date& from, const Date& to,
                                 int threads);

}  // namespace lr4
