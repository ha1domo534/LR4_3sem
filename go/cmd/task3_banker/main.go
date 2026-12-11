// Задание 3, вариант 1. Алгоритм банкира.
//
//	task3_banker [файл]   (по умолчанию data/banker.txt)
package main

import (
	"fmt"
	"os"
	"strings"

	"lr4/banker"
)

func printState(b *banker.Banker) {
	need := b.Need()
	fmt.Println("Процесс   Allocation   Max          Need")
	for i := range b.Max {
		fmt.Printf("P%-8d %-12s %-12s %s\n", i, banker.Format(b.Allocation[i]), banker.Format(b.Max[i]), banker.Format(need[i]))
	}
	fmt.Println("Available:", banker.Format(b.Available))
}

func printSafety(b *banker.Banker) {
	seq := b.SafeSequence()
	if seq == nil {
		fmt.Println("Состояние НЕБЕЗОПАСНО")
		return
	}
	parts := make([]string, len(seq))
	for i, p := range seq {
		parts[i] = fmt.Sprintf("P%d", p)
	}
	fmt.Println("Состояние безопасно, последовательность:", strings.Join(parts, " -> "))
}

func main() {
	path := "data/banker.txt"
	if len(os.Args) > 1 {
		path = os.Args[1]
	}
	f, err := os.Open(path)
	if err != nil {
		fmt.Fprintln(os.Stderr, "Не удалось открыть", path)
		os.Exit(1)
	}
	b, err := banker.Read(f)
	_ = f.Close()
	if err != nil {
		fmt.Fprintln(os.Stderr, "Ошибка во входных данных:", err)
		os.Exit(1)
	}
	fmt.Printf("Исходное состояние (%s):\n", path)
	printState(b)
	printSafety(b)

	fmt.Println("\nПроверка отдельных запросов:")
	probes := []struct {
		pid int
		req []int
	}{{1, []int{1, 0, 2}}, {4, []int{3, 3, 0}}, {0, []int{0, 2, 0}}, {2, []int{7, 0, 0}}}
	for _, p := range probes {
		if len(p.req) != len(b.Available) || p.pid >= len(b.Max) {
			continue
		}
		fmt.Printf("  P%d запрашивает %s: %s\n", p.pid, banker.Format(p.req), b.Request(p.pid, p.req))
	}
	printSafety(b)

	fmt.Println("\nМногопоточная модель: каждый процесс — горутина, запрашивающая ресурсы порциями")
	for _, e := range banker.Simulate(b, 16) {
		fmt.Printf("  P%d: %s\n", e.PID, e.Text)
	}
	fmt.Println("Итог: Available =", banker.Format(b.Available), "(все ресурсы возвращены)")
}
