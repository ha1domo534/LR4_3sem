// Задание 1. Гонка горутин со случайными символами ASCII и сравнение примитивов.
//
//	task1_race [горутин] [символов на горутину] [примитив|all]
//
// Время гонки — time.Since (аналог Stopwatch); подробный замер — go test -bench (аналог BenchmarkDotNet).
package main

import (
	"fmt"
	"os"
	"strconv"

	"lr4/race"
)

func parse(s string, maxValue int) (int, bool) {
	v, err := strconv.Atoi(s)
	return v, err == nil && v >= 1 && v <= maxValue
}

func print(r race.Result) {
	status := "все символы на месте"
	if !r.Consistent {
		status = "ПОТЕРЯ ДАННЫХ"
	}
	fmt.Printf("\n=== %s: %.2f мс, целостность: %s\n", r.Primitive, float64(r.Elapsed.Microseconds())/1000, status)
	fmt.Printf("  смен владельца трассы: %d из %d записей\n", r.Switches(), len(r.Owners))
	shown := min(48, len(r.Track))
	from := (len(r.Track) - shown) / 2
	fmt.Printf("  трасса:  %s\n  потоки:  ", r.Track[from:from+shown])
	for _, o := range r.Owners[from : from+shown] {
		fmt.Print(o)
	}
	fmt.Print("\n  финиш:   ")
	for i, id := range r.FinishOrder {
		if i > 0 {
			fmt.Print(", ")
		}
		fmt.Printf("%d-й поток %d", i+1, id)
	}
	fmt.Println()
}

func main() {
	threads, perThread, which := 6, 20000, "all"
	ok := true
	if len(os.Args) > 1 {
		threads, ok = parse(os.Args[1], 64)
	}
	if ok && len(os.Args) > 2 {
		perThread, ok = parse(os.Args[2], 10_000_000)
	}
	if !ok {
		fmt.Fprintln(os.Stderr, "Использование: task1_race [горутин 1..64] [символов 1..10^7] [примитив|all]")
		os.Exit(1)
	}
	if len(os.Args) > 3 {
		which = os.Args[3]
	}
	fmt.Printf("Гонка: %d горутин, по %d случайных символов ASCII (33–126)\n", threads, perThread)
	if which == "all" {
		for _, p := range race.All {
			print(race.Run(p, threads, perThread, 2026))
		}
	} else {
		p, found := race.Parse(which)
		if !found {
			fmt.Fprintln(os.Stderr, "Неизвестный примитив:", which, "(mutex, semaphore, barrier, spinlock, spinwait, monitor, all)")
			os.Exit(1)
		}
		print(race.Run(p, threads, perThread, 2026))
	}
	expected := int64(threads * perThread)
	got := race.LostUpdates(threads, perThread)
	fmt.Printf("\nБез синхронизации: ожидалось %d увеличений счётчика, получено %d (потеряно %d)\n", expected, got, expected-got)
}
