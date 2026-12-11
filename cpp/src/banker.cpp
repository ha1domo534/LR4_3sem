#include "banker.h"

#include <algorithm>
#include <chrono>
#include <istream>
#include <random>
#include <stdexcept>
#include <thread>

namespace lr4 {

std::string requestResultName(RequestResult r) {
    switch (r) {
        case RequestResult::Granted: return "выделено";
        case RequestResult::ExceedsNeed: return "отказ: запрос больше заявленного максимума";
        case RequestResult::NotAvailable: return "ожидание: свободных ресурсов недостаточно";
        case RequestResult::Unsafe: return "ожидание: состояние стало бы небезопасным";
    }
    return "?";
}

std::string formatVec(const Vec& v) {
    std::string s = "(";
    for (std::size_t i = 0; i < v.size(); i++) s += (i ? " " : "") + std::to_string(v[i]);
    return s + ")";
}

Banker::Banker(Vec available, Matrix maximum, Matrix allocation)
    : available_(std::move(available)), max_(std::move(maximum)), allocation_(std::move(allocation)) {
    const std::size_t m = available_.size();
    if (m == 0 || max_.empty() || max_.size() != allocation_.size()) throw std::invalid_argument("bad dimensions");
    for (std::size_t i = 0; i < max_.size(); i++) {
        if (max_[i].size() != m || allocation_[i].size() != m) throw std::invalid_argument("bad dimensions");
        for (std::size_t j = 0; j < m; j++) {
            if (allocation_[i][j] < 0 || max_[i][j] < allocation_[i][j]) {
                throw std::invalid_argument("allocation must be within 0..max");
            }
        }
    }
    for (int a : available_) {
        if (a < 0) throw std::invalid_argument("available must be non-negative");
    }
}

Banker Banker::fromStream(std::istream& in) {
    int n = 0, m = 0;
    if (!(in >> n >> m) || n <= 0 || m <= 0 || n > 1000 || m > 100) throw std::invalid_argument("bad n or m");
    auto readVec = [&](std::size_t len) {
        Vec v(len);
        for (int& x : v) {
            if (!(in >> x)) throw std::invalid_argument("unexpected end of input");
        }
        return v;
    };
    Vec available = readVec(static_cast<std::size_t>(m));
    Matrix maximum, allocation;
    for (int i = 0; i < n; i++) maximum.push_back(readVec(static_cast<std::size_t>(m)));
    for (int i = 0; i < n; i++) allocation.push_back(readVec(static_cast<std::size_t>(m)));
    return Banker(std::move(available), std::move(maximum), std::move(allocation));
}

Matrix Banker::need() const {
    Matrix need = max_;
    for (std::size_t i = 0; i < need.size(); i++) {
        for (std::size_t j = 0; j < need[i].size(); j++) need[i][j] -= allocation_[i][j];
    }
    return need;
}

std::optional<std::vector<int>> Banker::safeSequence() const {
    const Matrix needM = need();
    Vec work = available_;
    std::vector<bool> finished(max_.size(), false);
    std::vector<int> order;
    // На каждом шаге ищем процесс, чью потребность можно удовлетворить из work;
    // он завершается и возвращает всё, что удерживает.
    for (std::size_t step = 0; step < max_.size(); step++) {
        bool progress = false;
        for (std::size_t i = 0; i < max_.size(); i++) {
            if (finished[i]) continue;
            bool fits = true;
            for (std::size_t j = 0; j < work.size(); j++) fits = fits && needM[i][j] <= work[j];
            if (!fits) continue;
            for (std::size_t j = 0; j < work.size(); j++) work[j] += allocation_[i][j];
            finished[i] = true;
            order.push_back(static_cast<int>(i));
            progress = true;
            break;
        }
        if (!progress) return std::nullopt;
    }
    return order;
}

RequestResult Banker::request(int pid, const Vec& req) {
    const std::size_t p = static_cast<std::size_t>(pid);
    if (pid < 0 || p >= max_.size() || req.size() != available_.size()) throw std::out_of_range("bad request");
    for (std::size_t j = 0; j < req.size(); j++) {
        if (req[j] < 0 || req[j] > max_[p][j] - allocation_[p][j]) return RequestResult::ExceedsNeed;
    }
    for (std::size_t j = 0; j < req.size(); j++) {
        if (req[j] > available_[j]) return RequestResult::NotAvailable;
    }
    // Пробное выделение и проверка безопасности; если небезопасно — откат.
    for (std::size_t j = 0; j < req.size(); j++) {
        available_[j] -= req[j];
        allocation_[p][j] += req[j];
    }
    if (safeSequence()) return RequestResult::Granted;
    for (std::size_t j = 0; j < req.size(); j++) {
        available_[j] += req[j];
        allocation_[p][j] -= req[j];
    }
    return RequestResult::Unsafe;
}

void Banker::releaseAll(int pid) {
    const std::size_t p = static_cast<std::size_t>(pid);
    for (std::size_t j = 0; j < available_.size(); j++) {
        available_[j] += allocation_[p][j];
        allocation_[p][j] = 0;
    }
}

void BankerSimulation::log(int pid, std::string text) { events_.push_back({pid, std::move(text)}); }

std::vector<SimulationEvent> BankerSimulation::run(unsigned seed) {
    events_.clear();
    std::vector<std::thread> pool;
    for (int pid = 0; pid < banker_.processes(); pid++) {
        pool.emplace_back([this, pid, seed] {
            std::mt19937 rng(seed + static_cast<unsigned>(pid));
            std::unique_lock<std::mutex> lock(mutex_);
            while (true) {
                const Vec need = banker_.need()[static_cast<std::size_t>(pid)];
                if (std::all_of(need.begin(), need.end(), [](int x) { return x == 0; })) break;
                // Случайная порция от 1 до оставшейся потребности по каждому ресурсу.
                Vec req(need.size());
                for (std::size_t j = 0; j < need.size(); j++) {
                    req[j] = need[j] == 0 ? 0 : std::uniform_int_distribution<int>(1, need[j])(rng);
                }
                RequestResult r = banker_.request(pid, req);
                log(pid, "запрос " + formatVec(req) + " — " + requestResultName(r));
                if (r != RequestResult::Granted) {
                    // Ждём освобождения ресурсов, но не дольше 2 мс: иначе, если отказ получил
                    // последний активный поток, а остальные уже ждут, разбудить их было бы некому.
                    // Состояние безопасно, поэтому при повторе хотя бы один процесс продвинется.
                    changed_.wait_for(lock, std::chrono::milliseconds(2));
                    continue;
                }
                lock.unlock();
                std::this_thread::sleep_for(std::chrono::milliseconds(1));   // «работа» с ресурсами
                lock.lock();
            }
            log(pid, "получил максимум " + formatVec(banker_.maximum()[static_cast<std::size_t>(pid)]) +
                         ", завершился и освободил ресурсы");
            banker_.releaseAll(pid);
            changed_.notify_all();
        });
    }
    for (auto& th : pool) th.join();
    return events_;
}

}  // namespace lr4
