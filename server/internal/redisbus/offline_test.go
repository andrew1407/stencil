package redisbus

// What New refuses without a live Redis: a malformed URL, and an unreachable server, whose client is
// closed on the failing return so nothing of it outlives the error.

import (
	"context"
	"net"
	"runtime"
	"testing"
	"time"
)

func TestNewRefusesAMalformedURL(t *testing.T) {
	if b, err := New(context.Background(), "http://not-redis"); err == nil {
		b.Close()
		t.Fatal("a non-redis URL was accepted")
	}
}

func TestNewAgainstAnUnreachableServerLeavesNothingRunning(t *testing.T) {
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	addr := ln.Addr().String()
	ln.Close() // nothing answers there now
	base := runtime.NumGoroutine()
	b, err := NewWithOptions(context.Background(), "redis://"+addr+"/0", Options{DialTimeout: 200 * time.Millisecond})
	if err == nil {
		b.Close()
		t.Fatal("an unreachable Redis was accepted")
	}
	deadline := time.Now().Add(3 * time.Second)
	for runtime.NumGoroutine() > base {
		if time.Now().After(deadline) {
			t.Fatalf("%d goroutines after the failed connect, baseline %d", runtime.NumGoroutine(), base)
		}
		time.Sleep(10 * time.Millisecond)
	}
}
