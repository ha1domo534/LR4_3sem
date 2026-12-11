#pragma once

// Примитивы синхронизации, которых нет в стандартной библиотеке C++ в готовом виде:
// SpinLock, SpinWait (спин с уступкой процессора) и Monitor (мьютекс + условная переменная).
// Mutex, Semaphore и Barrier берутся из стандартной библиотеки C++20.

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace lr4 {

// Спин-блокировка: поток не засыпает, а в цикле проверяет флаг.
// Выгодна при очень коротких критических секциях, расходует процессор при ожидании.
class SpinLock {
public:
    void lock() noexcept {
        while (flag_.test_and_set(std::memory_order_acquire)) {
            // Пока флаг занят, читаем его без записи — так меньше трафика кэша.
            while (flag_.test(std::memory_order_relaxed)) {
            }
        }
    }
    bool try_lock() noexcept { return !flag_.test_and_set(std::memory_order_acquire); }
    void unlock() noexcept { flag_.clear(std::memory_order_release); }

private:
    std::atomic_flag flag_ = ATOMIC_FLAG_INIT;
};

// SpinWait (по аналогии с System.Threading.SpinWait в .NET): первые попытки — активное
// ожидание, затем поток уступает процессор (yield), чтобы не занимать его зря.
class SpinWaitLock {
public:
    void lock() noexcept {
        int spins = 0;
        while (flag_.test_and_set(std::memory_order_acquire)) {
            if (++spins < kSpinLimit) continue;
            std::this_thread::yield();
        }
    }
    void unlock() noexcept { flag_.clear(std::memory_order_release); }

    static constexpr int kSpinLimit = 64;

private:
    std::atomic_flag flag_ = ATOMIC_FLAG_INIT;
};

// Монитор: взаимное исключение плюс возможность ждать условия внутри критической секции
// (аналог Monitor.Enter/Wait/PulseAll в .NET и synchronized/wait/notifyAll в Java).
class Monitor {
public:
    class Guard {
    public:
        explicit Guard(Monitor& m) : monitor_(m), lock_(m.mutex_) {}
        // Ждать, пока предикат не станет истинным; мьютекс на время ожидания освобождается.
        template <typename Predicate>
        void wait(Predicate pred) {
            monitor_.cv_.wait(lock_, pred);
        }
        void pulseAll() { monitor_.cv_.notify_all(); }

    private:
        Monitor& monitor_;
        std::unique_lock<std::mutex> lock_;
    };

    Guard enter() { return Guard(*this); }

private:
    std::mutex mutex_;
    std::condition_variable cv_;
};

}  // namespace lr4
