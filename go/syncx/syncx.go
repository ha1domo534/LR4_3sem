// Package syncx — примитивы синхронизации, которых нет в стандартной библиотеке Go
// в готовом виде: семафор, циклический барьер, спин-блокировка, SpinWait и монитор.
package syncx

import (
	"runtime"
	"sync"
	"sync/atomic"
)

// Semaphore — счётный семафор на буферизованном канале: в канале столько мест,
// сколько потоков одновременно может находиться в защищённой области.
type Semaphore struct{ slots chan struct{} }

// NewSemaphore создаёт семафор с n разрешениями.
func NewSemaphore(n int) *Semaphore { return &Semaphore{slots: make(chan struct{}, n)} }

// Acquire занимает разрешение, при отсутствии свободных — ждёт.
func (s *Semaphore) Acquire() { s.slots <- struct{}{} }

// Release возвращает разрешение.
func (s *Semaphore) Release() { <-s.slots }

// Lock и Unlock позволяют использовать двоичный семафор как sync.Locker.
func (s *Semaphore) Lock()   { s.Acquire() }
func (s *Semaphore) Unlock() { s.Release() } //nolint:revive

// Barrier — циклический барьер: n горутин ждут друг друга, затем одна из них
// выполняет action, после чего все продолжают; барьер можно использовать повторно.
type Barrier struct {
	mu         sync.Mutex
	cond       *sync.Cond
	parties    int
	waiting    int
	generation int
	action     func()
}

// NewBarrier создаёт барьер на n участников; action выполняется в конце каждой фазы.
func NewBarrier(n int, action func()) *Barrier {
	b := &Barrier{parties: n, action: action}
	b.cond = sync.NewCond(&b.mu)
	return b
}

// Await блокирует горутину, пока все участники не дойдут до барьера.
func (b *Barrier) Await() {
	b.mu.Lock()
	defer b.mu.Unlock()
	gen := b.generation
	b.waiting++
	if b.waiting == b.parties {
		if b.action != nil {
			b.action()
		}
		b.waiting = 0
		b.generation++
		b.cond.Broadcast()
		return
	}
	for gen == b.generation {
		b.cond.Wait()
	}
}

// SpinLock — активное ожидание на атомарной переменной (CAS).
type SpinLock struct{ state atomic.Int32 }

// Lock крутится, пока не захватит блокировку.
func (l *SpinLock) Lock() {
	for !l.state.CompareAndSwap(0, 1) {
		for l.state.Load() != 0 { //nolint:revive // активное ожидание — суть спин-блокировки
		}
	}
}

// Unlock освобождает блокировку.
func (l *SpinLock) Unlock() { l.state.Store(0) }

// SpinWaitLimit — число попыток активного ожидания до уступки процессора.
const SpinWaitLimit = 64

// SpinWait — первые попытки активные, затем горутина уступает процессор (runtime.Gosched),
// по аналогии с System.Threading.SpinWait в .NET.
type SpinWait struct{ state atomic.Int32 }

// Lock захватывает блокировку.
func (l *SpinWait) Lock() {
	for spins := 0; !l.state.CompareAndSwap(0, 1); spins++ {
		if spins >= SpinWaitLimit {
			runtime.Gosched()
		}
	}
}

// Unlock освобождает блокировку.
func (l *SpinWait) Unlock() { l.state.Store(0) }

// Monitor — взаимное исключение и ожидание условия внутри критической секции
// (аналог Monitor.Enter/Wait/PulseAll в .NET).
type Monitor struct {
	mu   sync.Mutex
	cond *sync.Cond
}

// NewMonitor создаёт монитор.
func NewMonitor() *Monitor {
	m := &Monitor{}
	m.cond = sync.NewCond(&m.mu)
	return m
}

// Enter входит в монитор.
func (m *Monitor) Enter() { m.mu.Lock() }

// Exit выходит из монитора.
func (m *Monitor) Exit() { m.mu.Unlock() }

// WaitUntil ждёт выполнения условия, временно освобождая монитор. Вызывать внутри Enter/Exit.
func (m *Monitor) WaitUntil(cond func() bool) {
	for !cond() {
		m.cond.Wait()
	}
}

// PulseAll будит всех ожидающих.
func (m *Monitor) PulseAll() { m.cond.Broadcast() }
