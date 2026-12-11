# ЛР4 «Многопоточность» — Кучаева Я. А., АБс-526, вариант 16

Требуется: CMake ≥ 3.20, компилятор C++20 (clang/gcc), Go ≥ 1.24.
Google Test и Google Benchmark скачиваются CMake автоматически при первой сборке.

Отчёт — файл .docx рядом с этим README. В Word обновите поле содержания: правая кнопка → «Обновить поле».

## ЛР4 «Многопоточность»
C++:
    cd code/cpp
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j
    ./build/task1_race [потоков] [символов] [mutex|semaphore|barrier|spinlock|spinwait|monitor|all]
    ./build/task2_maternity [размер] [потоков] [ДД.ММ.ГГГГ] [ДД.ММ.ГГГГ]
    ./build/task3_banker [data/banker.txt]
    ./build/lr4_tests          # тесты
    ./build/sync_bench         # бенчмарки
Go:
    cd code/go
    go run ./cmd/task1_race 6 20000
    go run ./cmd/task2_maternity
    go run ./cmd/task3_banker
    go test -race ./...  ;  go test -run='^$' -bench=. -benchmem ./...

