#include "maternity.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <random>
#include <regex>
#include <thread>

namespace lr4 {

namespace {

bool isLeap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

int daysInMonth(int m, int y) {
    static constexpr std::array<int, 12> days = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m == 2 && isLeap(y) ? 29 : days[static_cast<std::size_t>(m - 1)];
}

}  // namespace

// Алгоритм Говарда Хиннанта (days_from_civil): дата -> номер дня, O(1).
long long Date::toDays() const {
    const int y = month <= 2 ? year - 1 : year;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned mp = static_cast<unsigned>(month + (month > 2 ? -3 : 9));
    const unsigned doy = (153 * mp + 2) / 5 + static_cast<unsigned>(day) - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return static_cast<long long>(era) * 146097 + static_cast<long long>(doe) - 719468;
}

std::string Date::toString() const {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d.%02d.%04d", day, month, year);
    return buf;
}

bool Date::isValid(int d, int m, int y) {
    return y >= 1900 && y <= 2100 && m >= 1 && m <= 12 && d >= 1 && d <= daysInMonth(m, y);
}

std::optional<Date> Date::parse(const std::string& text) {
    static const std::regex pattern(R"((\d{2})\.(\d{2})\.(\d{4}))");
    std::smatch m;
    if (!std::regex_match(text, m, pattern)) return std::nullopt;
    const int d = std::stoi(m[1]), mo = std::stoi(m[2]), y = std::stoi(m[3]);
    if (!isValid(d, mo, y)) return std::nullopt;
    return Date{d, mo, y};
}

bool operator<=(const Date& a, const Date& b) { return a.toDays() <= b.toDays(); }

int fullYears(const Date& born, const Date& date) {
    int years = date.year - born.year;
    if (date.month < born.month || (date.month == born.month && date.day < born.day)) years--;
    return years;
}

std::vector<MaternityRecord> generateRecords(std::size_t count, unsigned seed) {
    static const std::array<const char*, 20> surnames = {
        "Иванова", "Смирнова", "Кузнецова", "Попова", "Васильева", "Петрова", "Соколова", "Михайлова", "Новикова",
        "Фёдорова", "Морозова", "Волкова", "Алексеева", "Лебедева", "Семёнова", "Егорова", "Павлова", "Козлова",
        "Степанова", "Николаева"};
    static const std::array<const char*, 12> names = {"Анна",   "Мария",  "Елена", "Ольга",    "Наталья", "Ирина",
                                                      "Татьяна", "Юлия", "Дарья", "Екатерина", "Светлана", "Ксения"};
    static const std::array<const char*, 10> patronymics = {"Александровна", "Сергеевна",  "Андреевна", "Игоревна",
                                                            "Дмитриевна",   "Викторовна", "Олеговна",  "Павловна",
                                                            "Михайловна",   "Николаевна"};
    std::mt19937 rng(seed);
    auto pick = [&rng](std::size_t n) { return std::uniform_int_distribution<std::size_t>(0, n - 1)(rng); };
    auto randomDate = [&rng](int fromYear, int toYear) {
        const int y = std::uniform_int_distribution<int>(fromYear, toYear)(rng);
        const int m = std::uniform_int_distribution<int>(1, 12)(rng);
        const int d = std::uniform_int_distribution<int>(1, daysInMonth(m, y))(rng);
        return Date{d, m, y};
    };

    std::vector<MaternityRecord> records;
    records.reserve(count);
    for (std::size_t i = 0; i < count; i++) {
        MaternityRecord r;
        r.fullName = std::string(surnames[pick(surnames.size())]) + " " + names[pick(names.size())] + " " +
                     patronymics[pick(patronymics.size())];
        r.childBirth = randomDate(2015, 2026);
        // Возраст матери при родах — от 17 до 44 лет.
        const int age = std::uniform_int_distribution<int>(17, 44)(rng);
        Date mother = randomDate(r.childBirth.year - age - 1, r.childBirth.year - age);
        r.motherBirth = mother;
        records.push_back(std::move(r));
    }
    return records;
}

AgeStatistics averageAgeSequential(const std::vector<MaternityRecord>& records, const Date& from, const Date& to,
                                   std::size_t begin, std::size_t end) {
    end = std::min(end, records.size());
    const long long lo = from.toDays();
    const long long hi = to.toDays();
    AgeStatistics s;
    for (std::size_t i = begin; i < end; i++) {
        const MaternityRecord& r = records[i];
        const long long day = r.childBirth.toDays();
        if (day < lo || day > hi) continue;
        s.count++;
        s.ageSum += fullYears(r.motherBirth, r.childBirth);
    }
    return s;
}

AgeStatistics averageAgeParallel(const std::vector<MaternityRecord>& records, const Date& from, const Date& to,
                                 int threads) {
    threads = std::max(1, threads);
    std::vector<AgeStatistics> partial(static_cast<std::size_t>(threads));
    std::vector<std::thread> pool;
    const std::size_t chunk = (records.size() + static_cast<std::size_t>(threads) - 1) / static_cast<std::size_t>(threads);
    for (int t = 0; t < threads; t++) {
        const std::size_t begin = static_cast<std::size_t>(t) * chunk;
        const std::size_t end = std::min(records.size(), begin + chunk);
        // Каждый поток пишет только в свой элемент partial — синхронизация не нужна.
        pool.emplace_back([&, t, begin, end] {
            partial[static_cast<std::size_t>(t)] = averageAgeSequential(records, from, to, begin, end);
        });
    }
    for (auto& th : pool) th.join();
    AgeStatistics total;
    for (const auto& p : partial) {
        total.count += p.count;
        total.ageSum += p.ageSum;
    }
    return total;
}

}  // namespace lr4
