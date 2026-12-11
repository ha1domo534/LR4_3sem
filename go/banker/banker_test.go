package banker

import (
	"errors"
	"reflect"
	"strings"
	"testing"
)

const classic = "5 3  3 3 2  7 5 3  3 2 2  9 0 2  2 2 2  4 3 3  0 1 0  2 0 0  3 0 2  2 1 1  0 0 2"

func load(t *testing.T) *Banker {
	b, err := Read(strings.NewReader(classic))
	if err != nil {
		t.Fatal(err)
	}
	return b
}

func TestSafeSequence(t *testing.T) {
	if got := load(t).SafeSequence(); !reflect.DeepEqual(got, []int{1, 3, 0, 2, 4}) {
		t.Fatalf("got %v", got)
	}
}

func TestRequests(t *testing.T) {
	b := load(t)
	cases := []struct {
		pid  int
		req  []int
		want Result
	}{{1, []int{1, 0, 2}, Granted}, {4, []int{3, 3, 0}, NotAvailable}, {0, []int{0, 2, 0}, Unsafe}, {2, []int{7, 0, 0}, ExceedsNeed}}
	for _, c := range cases {
		if got := b.Request(c.pid, c.req); got != c.want {
			t.Fatalf("P%d %v: %v, want %v", c.pid, c.req, got, c.want)
		}
	}
	if !reflect.DeepEqual(b.Available, []int{2, 3, 0}) {
		t.Fatalf("available %v", b.Available)
	}
}

func TestSimulationReturnsEverything(t *testing.T) {
	for seed := int64(1); seed <= 5; seed++ {
		b := load(t)
		if len(Simulate(b, seed)) == 0 {
			t.Fatal("пустой журнал")
		}
		if !reflect.DeepEqual(b.Available, []int{10, 5, 7}) {
			t.Fatalf("seed %d: available %v", seed, b.Available)
		}
	}
}

func TestReadRejectsBadInput(t *testing.T) {
	for _, in := range []string{"2 2  1 1  1 1  1 1  2 0  0 0", "2 2  1 1  1 1", "x"} {
		if _, err := Read(strings.NewReader(in)); !errors.Is(err, ErrInput) {
			t.Fatalf("%q: %v", in, err)
		}
	}
}
