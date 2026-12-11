// Package banker — задание 3, вариант 1: алгоритм банкира Дейкстры.
package banker

import (
	"bufio"
	"errors"
	"fmt"
	"io"
	"math/rand"
	"strconv"
	"strings"
	"sync"
	"time"
)

// Result — итог запроса ресурсов.
type Result int

// Возможные исходы запроса.
const (
	Granted Result = iota
	ExceedsNeed
	NotAvailable
	Unsafe
)

func (r Result) String() string {
	return [...]string{"выделено", "отказ: запрос больше заявленного максимума",
		"ожидание: свободных ресурсов недостаточно", "ожидание: состояние стало бы небезопасным"}[r]
}

// Banker хранит векторы и матрицы алгоритма.
type Banker struct {
	Available  []int
	Max        [][]int
	Allocation [][]int
}

// ErrInput — ошибка во входных данных.
var ErrInput = errors.New("неверные входные данные")

// Read читает n m, Available, Max (n×m), Allocation (n×m).
func Read(r io.Reader) (*Banker, error) {
	sc := bufio.NewScanner(r)
	sc.Split(bufio.ScanWords)
	next := func() (int, error) {
		if !sc.Scan() {
			return 0, fmt.Errorf("%w: данные закончились", ErrInput)
		}
		v, err := strconv.Atoi(sc.Text())
		if err != nil {
			return 0, fmt.Errorf("%w: %q не число", ErrInput, sc.Text())
		}
		return v, nil
	}
	n, err := next()
	if err != nil {
		return nil, err
	}
	m, err := next()
	if err != nil {
		return nil, err
	}
	if n <= 0 || m <= 0 || n > 1000 || m > 100 {
		return nil, fmt.Errorf("%w: n и m вне допустимого диапазона", ErrInput)
	}
	vec := func() ([]int, error) {
		v := make([]int, m)
		for i := range v {
			if v[i], err = next(); err != nil {
				return nil, err
			}
		}
		return v, nil
	}
	b := &Banker{}
	if b.Available, err = vec(); err != nil {
		return nil, err
	}
	for _, target := range []*[][]int{&b.Max, &b.Allocation} {
		for i := 0; i < n; i++ {
			row, err := vec()
			if err != nil {
				return nil, err
			}
			*target = append(*target, row)
		}
	}
	for i := range b.Max {
		for j := range b.Max[i] {
			if b.Allocation[i][j] < 0 || b.Allocation[i][j] > b.Max[i][j] {
				return nil, fmt.Errorf("%w: Allocation должна быть от 0 до Max", ErrInput)
			}
		}
	}
	for _, a := range b.Available {
		if a < 0 {
			return nil, fmt.Errorf("%w: Available отрицательно", ErrInput)
		}
	}
	return b, nil
}

// Need = Max − Allocation.
func (b *Banker) Need() [][]int {
	need := make([][]int, len(b.Max))
	for i := range b.Max {
		need[i] = make([]int, len(b.Available))
		for j := range need[i] {
			need[i][j] = b.Max[i][j] - b.Allocation[i][j]
		}
	}
	return need
}

// SafeSequence — безопасная последовательность или nil, если состояние небезопасно.
func (b *Banker) SafeSequence() []int {
	need := b.Need()
	work := append([]int(nil), b.Available...)
	finished := make([]bool, len(b.Max))
	var order []int
	for step := 0; step < len(b.Max); step++ {
		progress := false
		for i := range b.Max {
			if finished[i] {
				continue
			}
			fits := true
			for j := range work {
				fits = fits && need[i][j] <= work[j]
			}
			if !fits {
				continue
			}
			for j := range work {
				work[j] += b.Allocation[i][j]
			}
			finished[i] = true
			order = append(order, i)
			progress = true
			break
		}
		if !progress {
			return nil
		}
	}
	return order
}

// Request пытается выделить ресурсы процессу pid без ожидания.
func (b *Banker) Request(pid int, req []int) Result {
	for j, r := range req {
		if r < 0 || r > b.Max[pid][j]-b.Allocation[pid][j] {
			return ExceedsNeed
		}
	}
	for j, r := range req {
		if r > b.Available[j] {
			return NotAvailable
		}
	}
	for j, r := range req {
		b.Available[j] -= r
		b.Allocation[pid][j] += r
	}
	if b.SafeSequence() != nil {
		return Granted
	}
	for j, r := range req {
		b.Available[j] += r
		b.Allocation[pid][j] -= r
	}
	return Unsafe
}

// ReleaseAll возвращает все ресурсы процесса.
func (b *Banker) ReleaseAll(pid int) {
	for j := range b.Available {
		b.Available[j] += b.Allocation[pid][j]
		b.Allocation[pid][j] = 0
	}
}

// Format — вектор в виде (a b c).
func Format(v []int) string {
	parts := make([]string, len(v))
	for i, x := range v {
		parts[i] = strconv.Itoa(x)
	}
	return "(" + strings.Join(parts, " ") + ")"
}

// Event — запись журнала моделирования.
type Event struct {
	PID  int
	Text string
}

// Simulate запускает по горутине на процесс. Горутина запрашивает недостающие ресурсы
// случайными порциями; при отказе ждёт освобождения (не дольше 2 мс, затем повторяет).
// Возвращает журнал событий; по окончании все ресурсы свободны.
func Simulate(b *Banker, seed int64) []Event {
	var mu sync.Mutex
	changed := make(chan struct{}, len(b.Max))
	var events []Event
	var wg sync.WaitGroup
	for pid := range b.Max {
		wg.Add(1)
		go func(pid int) {
			defer wg.Done()
			rng := rand.New(rand.NewSource(seed + int64(pid)))
			for {
				mu.Lock()
				need := b.Need()[pid]
				done := true
				req := make([]int, len(need))
				for j, n := range need {
					if n > 0 {
						done = false
						req[j] = 1 + rng.Intn(n)
					}
				}
				if done {
					events = append(events, Event{pid, "получил максимум " + Format(b.Max[pid]) + ", завершился и освободил ресурсы"})
					b.ReleaseAll(pid)
					mu.Unlock()
					for range b.Max { // будим ожидающих
						select {
						case changed <- struct{}{}:
						default:
						}
					}
					return
				}
				r := b.Request(pid, req)
				events = append(events, Event{pid, "запрос " + Format(req) + " — " + r.String()})
				mu.Unlock()
				if r == Granted {
					time.Sleep(time.Millisecond) // «работа» с ресурсами
					continue
				}
				select {
				case <-changed:
				case <-time.After(2 * time.Millisecond):
				}
			}
		}(pid)
	}
	wg.Wait()
	return events
}
