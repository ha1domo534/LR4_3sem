package maternity

import (
	"strconv"
	"testing"
)

func TestParse(t *testing.T) {
	if _, err := Parse("29.02.2024"); err != nil {
		t.Fatal(err)
	}
	for _, bad := range []string{"29.02.2023", "32.12.2020", "1.1.2020", "abc"} {
		if _, err := Parse(bad); err == nil {
			t.Fatalf("%s должна быть ошибкой", bad)
		}
	}
}

func TestFullYears(t *testing.T) {
	if FullYears(Date{15, 6, 1990}, Date{14, 6, 2020}) != 29 || FullYears(Date{15, 6, 1990}, Date{15, 6, 2020}) != 30 {
		t.Fatal("FullYears")
	}
}

func TestKnownRecords(t *testing.T) {
	data := []Record{
		{"А", Date{10, 5, 1990}, Date{9, 5, 2020}},
		{"Б", Date{1, 1, 2000}, Date{1, 1, 2021}},
		{"В", Date{1, 1, 1980}, Date{1, 1, 2019}},
	}
	s := Sequential(data, Date{1, 1, 2020}, Date{31, 12, 2021})
	if s.Count != 2 || s.Average() != 25 {
		t.Fatalf("got %+v", s)
	}
}

func TestParallelEqualsSequential(t *testing.T) {
	data := Generate(100_003, 5)
	from, to := Date{1, 1, 2018}, Date{31, 12, 2021}
	seq := Sequential(data, from, to)
	for _, n := range []int{1, 2, 3, 7, 16} {
		if par := Parallel(data, from, to, n); par != seq {
			t.Fatalf("%d горутин: %+v != %+v", n, par, seq)
		}
	}
}

var sink Stats

func BenchmarkSequential(b *testing.B) {
	data := Generate(2_000_000, 16)
	b.ResetTimer()
	for i := 0; i < b.N; i++ {
		sink = Sequential(data, Date{1, 1, 2020}, Date{31, 12, 2023})
	}
}

func BenchmarkParallel(b *testing.B) {
	data := Generate(2_000_000, 16)
	for _, n := range []int{2, 4, 6, 12} {
		b.Run(strconv.Itoa(n), func(b *testing.B) {
			for i := 0; i < b.N; i++ {
				sink = Parallel(data, Date{1, 1, 2020}, Date{31, 12, 2023}, n)
			}
		})
	}
}
