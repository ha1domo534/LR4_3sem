// Package race — гонка горутин, записывающих случайные символы ASCII в общую трассу
// под защитой разных примитивов синхронизации.
package race

import (
	"math/rand"
	"strings"
	"sync"
	"sync/atomic"
	"time"

	"lr4/syncx"
)

// Primitive — используемый примитив синхронизации.
type Primitive int

// Примитивы в порядке сравнения.
const (
	Mutex Primitive = iota
	Semaphore
	Barrier
	SpinLock
	SpinWait
	Monitor
)

// All — все примитивы.
var All = []Primitive{Mutex, Semaphore, Barrier, SpinLock, SpinWait, Monitor}

var names = []string{"Mutex", "Semaphore", "Barrier", "SpinLock", "SpinWait", "Monitor"}

func (p Primitive) String() string { return names[p] }

// Parse находит примитив по имени без учёта регистра.
func Parse(name string) (Primitive, bool) {
	for i, n := range names {
		if strings.EqualFold(n, name) {
			return Primitive(i), true
		}
	}
	return 0, false
}

// Result — итог гонки.
type Result struct {
	Primitive   Primitive
	Elapsed     time.Duration
	Track       []byte
	Owners      []int
	FinishOrder []int
	Consistent  bool
}

// Switches — сколько раз трасса переходила от одной горутины к другой.
func (r Result) Switches() int {
	n := 0
	for i := 1; i < len(r.Owners); i++ {
		if r.Owners[i] != r.Owners[i-1] {
			n++
		}
	}
	return n
}

type track struct {
	chars  []byte
	owners []int
	finish []int
}

func (t *track) put(id int, c byte) {
	t.chars = append(t.chars, c)
	t.owners = append(t.owners, id)
}

func randomChar(r *rand.Rand) byte { return byte(33 + r.Intn(94)) }

func withLock(t *track, lock sync.Locker, threads, perThread int, seed int64) {
	var wg sync.WaitGroup
	for id := 0; id < threads; id++ {
		wg.Add(1)
		go func(id int) {
			defer wg.Done()
			rng := rand.New(rand.NewSource(seed + int64(id)))
			for i := 0; i < perThread; i++ {
				c := randomChar(rng) // генерация вне критической секции
				lock.Lock()
				t.put(id, c)
				lock.Unlock()
			}
			lock.Lock()
			t.finish = append(t.finish, id)
			lock.Unlock()
		}(id)
	}
	wg.Wait()
}

func withBarrier(t *track, threads, perThread int, seed int64) {
	slots := make([]byte, threads)
	b := syncx.NewBarrier(threads, func() {
		for id, c := range slots {
			t.put(id, c)
		}
	})
	var wg sync.WaitGroup
	for id := 0; id < threads; id++ {
		wg.Add(1)
		go func(id int) {
			defer wg.Done()
			rng := rand.New(rand.NewSource(seed + int64(id)))
			for i := 0; i < perThread; i++ {
				slots[id] = randomChar(rng)
				b.Await()
			}
		}(id)
	}
	wg.Wait()
	for id := 0; id < threads; id++ {
		t.finish = append(t.finish, id)
	}
}

func withMonitor(t *track, threads, perThread int, seed int64) {
	m := syncx.NewMonitor()
	turn := 0
	var wg sync.WaitGroup
	for id := 0; id < threads; id++ {
		wg.Add(1)
		go func(id int) {
			defer wg.Done()
			rng := rand.New(rand.NewSource(seed + int64(id)))
			for i := 0; i < perThread; i++ {
				c := randomChar(rng)
				m.Enter()
				m.WaitUntil(func() bool { return turn == id })
				t.put(id, c)
				if i == perThread-1 {
					t.finish = append(t.finish, id)
				}
				turn = (turn + 1) % threads
				m.PulseAll()
				m.Exit()
			}
		}(id)
	}
	wg.Wait()
}

// Run проводит гонку threads горутин по perThread символов.
func Run(p Primitive, threads, perThread int, seed int64) Result {
	t := &track{chars: make([]byte, 0, threads*perThread), owners: make([]int, 0, threads*perThread)}
	start := time.Now()
	switch p {
	case Mutex:
		withLock(t, &sync.Mutex{}, threads, perThread, seed)
	case Semaphore:
		withLock(t, syncx.NewSemaphore(1), threads, perThread, seed)
	case Barrier:
		withBarrier(t, threads, perThread, seed)
	case SpinLock:
		withLock(t, &syncx.SpinLock{}, threads, perThread, seed)
	case SpinWait:
		withLock(t, &syncx.SpinWait{}, threads, perThread, seed)
	case Monitor:
		withMonitor(t, threads, perThread, seed)
	}
	r := Result{Primitive: p, Elapsed: time.Since(start), Track: t.chars, Owners: t.owners, FinishOrder: t.finish}
	counts := make([]int, threads)
	for _, o := range r.Owners {
		counts[o]++
	}
	r.Consistent = len(r.Track) == threads*perThread && len(r.FinishOrder) == threads
	for _, c := range counts {
		r.Consistent = r.Consistent && c == perThread
	}
	return r
}

// LostUpdates — горутины увеличивают счётчик операцией «прочитать — записать» без
// критической секции. Чтение и запись атомарны по отдельности (гонки данных нет),
// но обновления теряются. Возвращает итоговое значение.
func LostUpdates(threads, perThread int) int64 {
	var counter atomic.Int64
	var wg sync.WaitGroup
	for i := 0; i < threads; i++ {
		wg.Add(1)
		go func() {
			defer wg.Done()
			for j := 0; j < perThread; j++ {
				v := counter.Load()
				counter.Store(v + 1)
			}
		}()
	}
	wg.Wait()
	return counter.Load()
}
