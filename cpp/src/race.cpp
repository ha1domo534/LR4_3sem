#include "race.h"

#include "sync_primitives.h"

#include <atomic>
#include <cctype>
#include <barrier>
#include <chrono>
#include <mutex>
#include <random>
#include <semaphore>
#include <thread>

namespace lr4 {

const std::vector<Primitive>& allPrimitives() {
    static const std::vector<Primitive> all = {Primitive::Mutex,    Primitive::Semaphore, Primitive::Barrier,
                                               Primitive::SpinLock, Primitive::SpinWait,  Primitive::Monitor};
    return all;
}

std::string primitiveName(Primitive p) {
    switch (p) {
        case Primitive::Mutex: return "Mutex";
        case Primitive::Semaphore: return "Semaphore";
        case Primitive::Barrier: return "Barrier";
        case Primitive::SpinLock: return "SpinLock";
        case Primitive::SpinWait: return "SpinWait";
        case Primitive::Monitor: return "Monitor";
    }
    return "?";
}

bool parsePrimitive(const std::string& name, Primitive& out) {
    for (Primitive p : allPrimitives()) {
        std::string n = primitiveName(p);
        std::string lower;
        for (char c : n) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (name == n || name == lower) {
            out = p;
            return true;
        }
    }
    return false;
}

namespace {

// Общие данные гонки. Доступ к ним всегда под защитой выбранного примитива.
struct Track {
    std::string chars;
    std::vector<int> owners;
    std::vector<int> finishOrder;

    void put(int thread, char c) {
        chars.push_back(c);
        owners.push_back(thread);
    }
};

char randomChar(std::mt19937& rng) {
    return static_cast<char>(std::uniform_int_distribution<int>(33, 126)(rng));
}

// Гонка с «замком»: lock/unlock вокруг записи каждого символа.
template <typename Lock>
void raceWithLock(Track& track, int threads, int perThread, unsigned seed) {
    Lock lock;
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; t++) {
        pool.emplace_back([&, t] {
            std::mt19937 rng(seed + static_cast<unsigned>(t));
            for (int i = 0; i < perThread; i++) {
                char c = randomChar(rng);   // генерация — вне критической секции
                std::lock_guard<Lock> guard(lock);
                track.put(t, c);
            }
            std::lock_guard<Lock> guard(lock);
            track.finishOrder.push_back(t);
        });
    }
    for (auto& th : pool) th.join();
}

// Обёртка двоичного семафора под интерфейс lock/unlock.
class SemaphoreLock {
public:
    void lock() { sem_.acquire(); }
    void unlock() { sem_.release(); }

private:
    std::binary_semaphore sem_{1};
};

// Барьер: гонка идёт раундами. В каждом раунде поток кладёт свой символ в свою ячейку
// и ждёт остальных; функция завершения фазы (выполняется одним потоком) переносит
// символы раунда в трассу. Все потоки финишируют одновременно — в последнем раунде.
void raceWithBarrier(Track& track, int threads, int perThread, unsigned seed) {
    std::vector<char> slots(static_cast<size_t>(threads));
    auto onPhase = [&]() noexcept {
        for (int t = 0; t < threads; t++) track.put(t, slots[static_cast<size_t>(t)]);
    };
    std::barrier sync(threads, onPhase);
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; t++) {
        pool.emplace_back([&, t] {
            std::mt19937 rng(seed + static_cast<unsigned>(t));
            for (int i = 0; i < perThread; i++) {
                slots[static_cast<size_t>(t)] = randomChar(rng);
                sync.arrive_and_wait();
            }
        });
    }
    for (auto& th : pool) th.join();
    for (int t = 0; t < threads; t++) track.finishOrder.push_back(t);
}

// Монитор: потоки пишут строго по очереди (0, 1, 2, ... 0, 1, ...). Поток ждёт внутри
// монитора, пока не наступит его очередь, затем будит остальных.
void raceWithMonitor(Track& track, int threads, int perThread, unsigned seed) {
    Monitor monitor;
    int turn = 0;
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; t++) {
        pool.emplace_back([&, t] {
            std::mt19937 rng(seed + static_cast<unsigned>(t));
            for (int i = 0; i < perThread; i++) {
                char c = randomChar(rng);
                auto guard = monitor.enter();
                guard.wait([&] { return turn == t; });
                track.put(t, c);
                if (i == perThread - 1) track.finishOrder.push_back(t);
                turn = (turn + 1) % threads;
                guard.pulseAll();
            }
        });
    }
    for (auto& th : pool) th.join();
}

}  // namespace

RaceResult runRace(Primitive primitive, int threads, int charsPerThread, unsigned seed) {
    Track track;
    track.chars.reserve(static_cast<size_t>(threads) * static_cast<size_t>(charsPerThread));
    auto start = std::chrono::steady_clock::now();
    switch (primitive) {
        case Primitive::Mutex: raceWithLock<std::mutex>(track, threads, charsPerThread, seed); break;
        case Primitive::Semaphore: raceWithLock<SemaphoreLock>(track, threads, charsPerThread, seed); break;
        case Primitive::Barrier: raceWithBarrier(track, threads, charsPerThread, seed); break;
        case Primitive::SpinLock: raceWithLock<SpinLock>(track, threads, charsPerThread, seed); break;
        case Primitive::SpinWait: raceWithLock<SpinWaitLock>(track, threads, charsPerThread, seed); break;
        case Primitive::Monitor: raceWithMonitor(track, threads, charsPerThread, seed); break;
    }
    auto finish = std::chrono::steady_clock::now();

    RaceResult r;
    r.primitive = primitive;
    r.milliseconds = std::chrono::duration<double, std::milli>(finish - start).count();
    r.track = std::move(track.chars);
    r.owners = std::move(track.owners);
    r.finishOrder = std::move(track.finishOrder);

    std::vector<int> perThread(static_cast<size_t>(threads), 0);
    for (int o : r.owners) perThread[static_cast<size_t>(o)]++;
    r.consistent = r.track.size() == static_cast<size_t>(threads) * static_cast<size_t>(charsPerThread) &&
                   static_cast<int>(r.finishOrder.size()) == threads;
    for (int c : perThread) r.consistent = r.consistent && c == charsPerThread;
    return r;
}

long long runLostUpdates(int threads, int incrementsPerThread) {
    std::atomic<long long> counter{0};
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; t++) {
        pool.emplace_back([&] {
            for (int i = 0; i < incrementsPerThread; i++) {
                long long v = counter.load(std::memory_order_relaxed);   // прочитать
                counter.store(v + 1, std::memory_order_relaxed);         // записать: между ними мог влезть другой поток
            }
        });
    }
    for (auto& th : pool) th.join();
    return counter.load();
}

}  // namespace lr4
