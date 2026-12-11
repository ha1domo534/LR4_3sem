package race

import (
	"sync"
	"testing"

	"lr4/syncx"
)

func TestEveryPrimitiveKeepsAllCharacters(t *testing.T) {
	for _, p := range All {
		r := Run(p, 4, 2000, 7)
		if !r.Consistent || len(r.Track) != 8000 {
			t.Fatalf("%s: потеря данных", p)
		}
		for _, c := range r.Track {
			if c < 33 || c > 126 {
				t.Fatalf("%s: символ вне диапазона %d", p, c)
			}
		}
	}
}

func TestMonitorAndBarrierAlternate(t *testing.T) {
	for _, p := range []Primitive{Monitor, Barrier} {
		r := Run(p, 3, 40, 1)
		for i, o := range r.Owners {
			if o != i%3 {
				t.Fatalf("%s: позиция %d записана горутиной %d", p, i, o)
			}
		}
	}
}

func TestParse(t *testing.T) {
	for _, p := range All {
		if q, ok := Parse(p.String()); !ok || q != p {
			t.Fatalf("Parse(%s)", p)
		}
	}
	if _, ok := Parse("rwlock"); ok {
		t.Fatal("rwlock не должен распознаваться")
	}
}

// Бенчмарки примитивов (аналог BenchmarkDotNet): RunParallel запускает
// GOMAXPROCS горутин, конкурирующих за один примитив.
var counter int64

func benchLocker(b *testing.B, l sync.Locker) {
	b.RunParallel(func(pb *testing.PB) {
		for pb.Next() {
			l.Lock()
			counter++
			l.Unlock()
		}
	})
}

func BenchmarkMutex(b *testing.B)     { benchLocker(b, &sync.Mutex{}) }
func BenchmarkSemaphore(b *testing.B) { benchLocker(b, syncx.NewSemaphore(1)) }
func BenchmarkSpinLock(b *testing.B)  { benchLocker(b, &syncx.SpinLock{}) }
func BenchmarkSpinWait(b *testing.B)  { benchLocker(b, &syncx.SpinWait{}) }

func BenchmarkMonitor(b *testing.B) {
	m := syncx.NewMonitor()
	b.RunParallel(func(pb *testing.PB) {
		for pb.Next() {
			m.Enter()
			counter++
			m.PulseAll()
			m.Exit()
		}
	})
}

func BenchmarkBarrierRound6(b *testing.B) {
	for i := 0; i < b.N; i++ {
		bar := syncx.NewBarrier(6, nil)
		var wg sync.WaitGroup
		for g := 0; g < 6; g++ {
			wg.Add(1)
			go func() {
				defer wg.Done()
				for k := 0; k < 1000; k++ {
					bar.Await()
				}
			}()
		}
		wg.Wait()
	}
}

func BenchmarkRace(b *testing.B) {
	for _, p := range All {
		b.Run(p.String(), func(b *testing.B) {
			for i := 0; i < b.N; i++ {
				Run(p, 6, 5000, 1)
			}
		})
	}
}
