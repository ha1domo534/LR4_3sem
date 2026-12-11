// Бенчмарк примитивов синхронизации (Google Benchmark — аналог BenchmarkDotNet).
// Каждая итерация: захват примитива, увеличение общего счётчика, освобождение.
// Замер выполняется для 1, 2, 4 и 6 потоков, чтобы увидеть влияние конкуренции.

#include "maternity.h"
#include "race.h"
#include "sync_primitives.h"

#include <benchmark/benchmark.h>

#include <barrier>
#include <mutex>
#include <semaphore>

namespace {

long long counter = 0;
std::mutex gMutex;
std::binary_semaphore gSemaphore{1};
lr4::SpinLock gSpin;
lr4::SpinWaitLock gSpinWait;
lr4::Monitor gMonitor;

void BM_Mutex(benchmark::State& state) {
    for (auto _ : state) {
        std::lock_guard<std::mutex> g(gMutex);
        benchmark::DoNotOptimize(++counter);
    }
}

void BM_Semaphore(benchmark::State& state) {
    for (auto _ : state) {
        gSemaphore.acquire();
        benchmark::DoNotOptimize(++counter);
        gSemaphore.release();
    }
}

void BM_SpinLock(benchmark::State& state) {
    for (auto _ : state) {
        std::lock_guard<lr4::SpinLock> g(gSpin);
        benchmark::DoNotOptimize(++counter);
    }
}

void BM_SpinWait(benchmark::State& state) {
    for (auto _ : state) {
        std::lock_guard<lr4::SpinWaitLock> g(gSpinWait);
        benchmark::DoNotOptimize(++counter);
    }
}

void BM_Monitor(benchmark::State& state) {
    for (auto _ : state) {
        auto g = gMonitor.enter();
        benchmark::DoNotOptimize(++counter);
        g.pulseAll();
    }
}

// Барьер нельзя сравнивать как замок: каждая итерация — полный раунд синхронизации всех потоков.
void BM_BarrierRound(benchmark::State& state) {
    const int threads = static_cast<int>(state.range(0));
    for (auto _ : state) {
        std::barrier sync(threads);
        std::vector<std::thread> pool;
        for (int t = 0; t < threads; t++) {
            pool.emplace_back([&] {
                for (int i = 0; i < 1000; i++) sync.arrive_and_wait();
            });
        }
        for (auto& th : pool) th.join();
    }
    state.SetItemsProcessed(state.iterations() * 1000);
}

// Гонка целиком (как в task1_race) для каждого примитива.
void BM_Race(benchmark::State& state) {
    const auto p = lr4::allPrimitives()[static_cast<std::size_t>(state.range(0))];
    state.SetLabel(lr4::primitiveName(p));
    for (auto _ : state) benchmark::DoNotOptimize(lr4::runRace(p, 6, 5000, 1).track.size());
}

// Задание 2: последовательная и параллельная обработка 2·10^6 записей.
const std::vector<lr4::MaternityRecord>& records() {
    static const auto data = lr4::generateRecords(2'000'000, 16);
    return data;
}

void BM_MaternitySequential(benchmark::State& state) {
    (void)records();   // генерация данных не входит в замер
    for (auto _ : state) {
        benchmark::DoNotOptimize(lr4::averageAgeSequential(records(), {1, 1, 2020}, {31, 12, 2023}).count);
    }
}

void BM_MaternityParallel(benchmark::State& state) {
    for (auto _ : state) {
        benchmark::DoNotOptimize(
            lr4::averageAgeParallel(records(), {1, 1, 2020}, {31, 12, 2023}, static_cast<int>(state.range(0))).count);
    }
}

}  // namespace

BENCHMARK(BM_Mutex)->ThreadRange(1, 4)->Threads(6)->UseRealTime();
BENCHMARK(BM_Semaphore)->ThreadRange(1, 4)->Threads(6)->UseRealTime();
BENCHMARK(BM_SpinLock)->ThreadRange(1, 4)->Threads(6)->UseRealTime();
BENCHMARK(BM_SpinWait)->ThreadRange(1, 4)->Threads(6)->UseRealTime();
BENCHMARK(BM_Monitor)->ThreadRange(1, 4)->Threads(6)->UseRealTime();
BENCHMARK(BM_BarrierRound)->Arg(2)->Arg(6)->UseRealTime()->Unit(benchmark::kMillisecond);
BENCHMARK(BM_Race)->DenseRange(0, 5)->UseRealTime()->Unit(benchmark::kMillisecond);
BENCHMARK(BM_MaternitySequential)->UseRealTime()->Unit(benchmark::kMillisecond);
BENCHMARK(BM_MaternityParallel)->Arg(2)->Arg(4)->Arg(6)->Arg(12)->UseRealTime()->Unit(benchmark::kMillisecond);
