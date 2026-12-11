// Задание 2, вариант 16. Средний возраст женщин, родивших в период от Д1 до Д2.
//
//	task2_maternity [размер массива] [горутин] [Д1] [Д2]
package main

import (
	"fmt"
	"os"
	"strconv"
	"time"

	"lr4/maternity"
)

func fail(msg string) {
	fmt.Fprintln(os.Stderr, "Ошибка:", msg)
	fmt.Fprintln(os.Stderr, "Использование: task2_maternity [размер 1..5·10^7] [горутин 1..256] [ДД.ММ.ГГГГ] [ДД.ММ.ГГГГ]")
	os.Exit(1)
}

func main() {
	size, threads := 5_000_000, 6
	from, to := maternity.Date{Day: 1, Month: 1, Year: 2020}, maternity.Date{Day: 31, Month: 12, Year: 2023}
	var err error
	if len(os.Args) > 1 {
		if size, err = strconv.Atoi(os.Args[1]); err != nil || size < 1 || size > 50_000_000 {
			fail("неверный размер массива")
		}
	}
	if len(os.Args) > 2 {
		if threads, err = strconv.Atoi(os.Args[2]); err != nil || threads < 1 || threads > 256 {
			fail("неверное число горутин")
		}
	}
	if len(os.Args) > 3 {
		if from, err = maternity.Parse(os.Args[3]); err != nil {
			fail(err.Error())
		}
	}
	if len(os.Args) > 4 {
		if to, err = maternity.Parse(os.Args[4]); err != nil {
			fail(err.Error())
		}
	}
	if from.Days() > to.Days() {
		fail("начало периода позже конца")
	}

	fmt.Printf("Записей: %d, горутин: %d, период: %s — %s\n", size, threads, from, to)
	start := time.Now()
	records := maternity.Generate(size, 16)
	fmt.Printf("Генерация данных: %.1f мс\n", float64(time.Since(start).Microseconds())/1000)
	fmt.Printf("Пример записи: %s, род. %s, ребёнок %s\n", records[0].FullName, records[0].MotherBirth, records[0].ChildBirth)

	start = time.Now()
	seq := maternity.Sequential(records, from, to)
	seqTime := time.Since(start)
	start = time.Now()
	par := maternity.Parallel(records, from, to, threads)
	parTime := time.Since(start)

	ms := func(d time.Duration) float64 { return float64(d.Microseconds()) / 1000 }
	fmt.Printf("\nБез многопоточности: %.2f мс — родивших %d, средний возраст %.4f лет\n", ms(seqTime), seq.Count, seq.Average())
	fmt.Printf("С многопоточностью:  %.2f мс — родивших %d, средний возраст %.4f лет\n", ms(parTime), par.Count, par.Average())
	same := "совпадают"
	if seq != par {
		same = "РАЗЛИЧАЮТСЯ"
	}
	fmt.Printf("Ускорение: %.2f раза; результаты %s\n", ms(seqTime)/ms(parTime), same)
}
