#pragma once

// Задание 3, вариант 1. Алгоритм банкира Дейкстры — предотвращение взаимоблокировок.
// Запрос ресурсов удовлетворяется, только если после него система остаётся
// в безопасном состоянии: существует порядок, в котором все процессы могут
// получить свой максимум и завершиться.

#include <condition_variable>
#include <iosfwd>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace lr4 {

using Vec = std::vector<int>;
using Matrix = std::vector<Vec>;

enum class RequestResult { Granted, ExceedsNeed, NotAvailable, Unsafe };
std::string requestResultName(RequestResult r);

class Banker {
public:
    Banker(Vec available, Matrix maximum, Matrix allocation);

    // Чтение из потока: n m, затем Available (m чисел), Max (n×m), Allocation (n×m).
    static Banker fromStream(std::istream& in);

    [[nodiscard]] int processes() const { return static_cast<int>(max_.size()); }
    [[nodiscard]] int resources() const { return static_cast<int>(available_.size()); }
    [[nodiscard]] const Vec& available() const { return available_; }
    [[nodiscard]] const Matrix& allocation() const { return allocation_; }
    [[nodiscard]] const Matrix& maximum() const { return max_; }
    [[nodiscard]] Matrix need() const;

    // Алгоритм безопасности: безопасная последовательность или nullopt. O(n²·m).
    [[nodiscard]] std::optional<std::vector<int>> safeSequence() const;

    // Попытка выделить ресурсы процессу pid (без ожидания).
    RequestResult request(int pid, const Vec& req);
    // Процесс возвращает все удерживаемые ресурсы.
    void releaseAll(int pid);

private:
    Vec available_;
    Matrix max_;
    Matrix allocation_;
};

// Многопоточная модель: каждый процесс — отдельный поток, который случайными порциями
// запрашивает недостающие ресурсы, а получив свой максимум, «работает» и освобождает всё.
// Если запрос нельзя удовлетворить сейчас, поток ждёт на условной переменной.
struct SimulationEvent {
    int pid;
    std::string text;
};

class BankerSimulation {
public:
    explicit BankerSimulation(Banker banker) : banker_(std::move(banker)) {}

    // Возвращает журнал событий. После завершения всех потоков все ресурсы свободны.
    std::vector<SimulationEvent> run(unsigned seed);
    [[nodiscard]] const Banker& banker() const { return banker_; }

private:
    void log(int pid, std::string text);

    Banker banker_;
    std::mutex mutex_;
    std::condition_variable changed_;
    std::vector<SimulationEvent> events_;
};

std::string formatVec(const Vec& v);

}  // namespace lr4
