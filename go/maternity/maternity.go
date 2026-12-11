// Package maternity — задание 2, вариант 16: средний возраст женщин, родивших
// в период от Д1 до Д2 (полных лет на дату рождения ребёнка).
package maternity

import (
	"fmt"
	"math/rand"
	"regexp"
	"strconv"
	"sync"
	"time"
)

// Date — календарная дата.
type Date struct{ Day, Month, Year int }

func (d Date) String() string { return fmt.Sprintf("%02d.%02d.%04d", d.Day, d.Month, d.Year) }

// Days — номер дня от 01.01.1970.
func (d Date) Days() int64 {
	return time.Date(d.Year, time.Month(d.Month), d.Day, 0, 0, 0, 0, time.UTC).Unix() / 86400
}

var datePattern = regexp.MustCompile(`^(\d{2})\.(\d{2})\.(\d{4})$`)

// Parse разбирает дату ДД.ММ.ГГГГ и проверяет её существование.
func Parse(s string) (Date, error) {
	m := datePattern.FindStringSubmatch(s)
	if m == nil {
		return Date{}, fmt.Errorf("дата %q: ожидается ДД.ММ.ГГГГ", s)
	}
	d, _ := strconv.Atoi(m[1])
	mo, _ := strconv.Atoi(m[2])
	y, _ := strconv.Atoi(m[3])
	t := time.Date(y, time.Month(mo), d, 0, 0, 0, 0, time.UTC)
	if y < 1900 || y > 2100 || t.Day() != d || int(t.Month()) != mo {
		return Date{}, fmt.Errorf("дата %q не существует", s)
	}
	return Date{d, mo, y}, nil
}

// Record — сведения роддома.
type Record struct {
	FullName    string
	MotherBirth Date
	ChildBirth  Date
}

// FullYears — полных лет на дату at для родившегося born.
func FullYears(born, at Date) int {
	years := at.Year - born.Year
	if at.Month < born.Month || (at.Month == born.Month && at.Day < born.Day) {
		years--
	}
	return years
}

// Stats — число женщин и сумма их возрастов.
type Stats struct{ Count, AgeSum int64 }

// Average — средний возраст.
func (s Stats) Average() float64 {
	if s.Count == 0 {
		return 0
	}
	return float64(s.AgeSum) / float64(s.Count)
}

var (
	surnames    = []string{"Иванова", "Смирнова", "Кузнецова", "Попова", "Васильева", "Петрова", "Соколова", "Михайлова", "Новикова", "Фёдорова", "Морозова", "Волкова", "Алексеева", "Лебедева", "Семёнова", "Егорова", "Павлова", "Козлова", "Степанова", "Николаева"}
	firstNames  = []string{"Анна", "Мария", "Елена", "Ольга", "Наталья", "Ирина", "Татьяна", "Юлия", "Дарья", "Екатерина", "Светлана", "Ксения"}
	patronymics = []string{"Александровна", "Сергеевна", "Андреевна", "Игоревна", "Дмитриевна", "Викторовна", "Олеговна", "Павловна", "Михайловна", "Николаевна"}
)

func randomDate(r *rand.Rand, fromYear, toYear int) Date {
	y := fromYear + r.Intn(toYear-fromYear+1)
	m := 1 + r.Intn(12)
	days := time.Date(y, time.Month(m)+1, 0, 0, 0, 0, 0, time.UTC).Day()
	return Date{1 + r.Intn(days), m, y}
}

// Generate создаёт n случайных записей (возраст матери при родах 17–44 года).
func Generate(n int, seed int64) []Record {
	r := rand.New(rand.NewSource(seed))
	out := make([]Record, n)
	for i := range out {
		child := randomDate(r, 2015, 2026)
		age := 17 + r.Intn(28)
		out[i] = Record{
			FullName:    surnames[r.Intn(len(surnames))] + " " + firstNames[r.Intn(len(firstNames))] + " " + patronymics[r.Intn(len(patronymics))],
			MotherBirth: randomDate(r, child.Year-age-1, child.Year-age),
			ChildBirth:  child,
		}
	}
	return out
}

// Sequential обрабатывает records без многопоточности.
func Sequential(records []Record, from, to Date) Stats {
	lo, hi := from.Days(), to.Days()
	var s Stats
	for i := range records {
		d := records[i].ChildBirth.Days()
		if d < lo || d > hi {
			continue
		}
		s.Count++
		s.AgeSum += int64(FullYears(records[i].MotherBirth, records[i].ChildBirth))
	}
	return s
}

// Parallel делит массив на threads частей; каждая горутина считает свою частичную
// сумму в собственной ячейке, затем суммы складываются.
func Parallel(records []Record, from, to Date, threads int) Stats {
	if threads < 1 {
		threads = 1
	}
	partial := make([]Stats, threads)
	chunk := (len(records) + threads - 1) / threads
	var wg sync.WaitGroup
	for t := 0; t < threads; t++ {
		begin := min(t*chunk, len(records))
		end := min(begin+chunk, len(records))
		wg.Add(1)
		go func(t, begin, end int) {
			defer wg.Done()
			partial[t] = Sequential(records[begin:end], from, to)
		}(t, begin, end)
	}
	wg.Wait()
	var total Stats
	for _, p := range partial {
		total.Count += p.Count
		total.AgeSum += p.AgeSum
	}
	return total
}
