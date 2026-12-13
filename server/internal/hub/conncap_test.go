package hub

// The whole-server cap beside the per-IP one, and the refusal summary that replaces a log line per socket.

import (
	"bytes"
	"errors"
	"io"
	"log"
	"strings"
	"sync"
	"testing"
	"time"
)

func TestServerCapRefusesPastTheTotal(t *testing.T) {
	c := newIPCounter(2, 3)
	for _, ip := range []string{"a", "a", "b"} {
		if err := c.take(ip); err != nil {
			t.Fatalf("take %s: %v", ip, err)
		}
	}
	if err := c.take("c"); !errors.Is(err, errServerFull) {
		t.Fatalf("a fourth connection: %v, want the server cap", err)
	}
	c.drop("b")
	if err := c.take("a"); !errors.Is(err, errTooManyConns) {
		t.Fatalf("a third from one address: %v, want the per-IP cap", err)
	}
	if err := c.take("c"); err != nil {
		t.Fatalf("a freed slot should admit another address: %v", err)
	}
}

func TestDefaultServerCapAndItsOption(t *testing.T) {
	if got := newTestHub(t).perIP.total; got != defaultMaxConns {
		t.Fatalf("default server cap %d, want %d", got, defaultMaxConns)
	}
	if h := newTestHub(t, WithMaxConns(0), WithMaxConnsPerIP(0)); h.perIP.take("x") != nil || h.perIP.total != 0 {
		t.Fatal("WithMaxConns(0) should lift the server cap")
	}
}

// logSink collects the lines the log writes from any goroutine, a refusal window's timer among them.
type logSink struct {
	mu  sync.Mutex
	buf bytes.Buffer
}

func (s *logSink) Write(p []byte) (int, error) {
	s.mu.Lock()
	defer s.mu.Unlock()
	return s.buf.Write(p)
}

func (s *logSink) String() string {
	s.mu.Lock()
	defer s.mu.Unlock()
	return s.buf.String()
}

func captureLog(t *testing.T) *logSink {
	t.Helper()
	out, prev := &logSink{}, log.Writer()
	log.SetOutput(out)
	t.Cleanup(func() { log.SetOutput(prev) })
	return out
}

func TestRefusalsAreSummedNotLoggedEach(t *testing.T) {
	out := captureLog(t)
	r := refusalLog{every: time.Hour}
	refusals := []error{errHelloThrottled, errTooManyConns, errServerFull, errors.Join(errNotHello, io.ErrUnexpectedEOF)}
	for i := 0; i < 52; i++ {
		if !r.refused(refusals[i%len(refusals)]) {
			t.Fatalf("%v is a refusal", refusals[i%len(refusals)])
		}
	}
	if r.refused(errors.New("peer went away")) {
		t.Fatal("an ordinary end is not a refusal")
	}
	if got := out.String(); got != "" {
		t.Fatalf("logged inside the window: %q", got)
	}
	r.flush()
	r.flush() // nothing counted since: no second line
	if got := out.String(); strings.Count(got, "\n") != 1 || !strings.Contains(got, "52 connections refused") {
		t.Fatalf("one summary line expected, got %q", got)
	}
}

// A burst that quiet follows is reported when its window ends: no later refusal has to arrive first.
func TestARefusalBurstIsReportedWhenItsWindowEnds(t *testing.T) {
	out := captureLog(t)
	r := refusalLog{every: 20 * time.Millisecond}
	for i := 0; i < 3; i++ {
		r.refused(errTooManyConns)
	}
	waitFor(t, func() bool { return strings.Contains(out.String(), "3 connections refused") })
	r.refused(errServerFull)
	waitFor(t, func() bool { return strings.Contains(out.String(), "1 connections refused") })
}

// A closing hub reports the refusals of the window it ends in.
func TestACloseReportsThePendingRefusals(t *testing.T) {
	out := captureLog(t)
	h := newTestHub(t)
	h.refusals.refused(errTooManyConns)
	h.Close()
	if got := out.String(); !strings.Contains(got, "1 connections refused") {
		t.Fatalf("the closing hub logged %q, want its pending refusal", got)
	}
}
