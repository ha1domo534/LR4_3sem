#pragma once

#include <string>
#include <vector>

namespace lr4 {

enum class Primitive { Mutex, Semaphore, Barrier, SpinLock, SpinWait, Monitor };

const std::vector<Primitive>& allPrimitives();
std::string primitiveName(Primitive p);
bool parsePrimitive(const std::string& name, Primitive& out);

// Итог одной гонки.
struct RaceResult {
    Primitive primitive{};
    double milliseconds = 0;                 // время по секундомеру (steady_clock)
    std::string track;                       // общая «трасса»: символы в порядке записи
    std::vector<int> owners;                 // номер потока для каждого символа трассы
    std::vector<int> finishOrder;            // порядок финиша потоков
    bool consistent = false;                 // все символы записаны, ни один не потерян
};

// Гонка: threads потоков, каждый генерирует charsPerThread случайных печатных символов
// ASCII (коды 33–126) и дописывает их в общую трассу под защитой примитива.
RaceResult runRace(Primitive primitive, int threads, int charsPerThread, unsigned seed);

// Демонстрация проблемы без критической секции: потоки увеличивают общий счётчик
// операцией «прочитать — прибавить — записать», которая не атомарна как целое.
// Чтение и запись атомарны по отдельности, поэтому неопределённого поведения нет,
// но обновления теряются. Возвращает итоговое значение счётчика.
long long runLostUpdates(int threads, int incrementsPerThread);

}  // namespace lr4
