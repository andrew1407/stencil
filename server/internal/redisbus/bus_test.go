package redisbus

// The bus against the in-process fake: authentication and the database on every connection, a
// round trip, a subscription that survives a Redis restart, the publish pool's bound, and every
// goroutine and connection given back on unsubscribe and Close.

import (
	"context"
	"fmt"
	"runtime"
	"strings"
	"sync"
	"testing"
	"time"

	"stencil/server/internal/eventbus"
	"stencil/server/internal/protocol"
)

func envelope(data string) eventbus.Envelope {
	return eventbus.Envelope{Type: protocol.WSProjectEv, Data: []byte(data)}
}

func receive(t *testing.T, ch <-chan eventbus.Envelope) eventbus.Envelope {
	t.Helper()
	select {
	case env := <-ch:
		return env
	case <-time.After(3 * time.Second):
		t.Fatal("no delivery")
	}
	return eventbus.Envelope{}
}

// eventually polls cond until it holds, failing with what() once the wait passes.
func eventually(t *testing.T, wait time.Duration, cond func() bool, what func() string) {
	t.Helper()
	deadline := time.Now().Add(wait)
	for !cond() {
		if time.Now().After(deadline) {
			t.Fatal(what())
		}
		time.Sleep(10 * time.Millisecond)
	}
}

// settle waits for the goroutine count to fall back to base.
func settle(t *testing.T, base int) {
	t.Helper()
	eventually(t, 3*time.Second, func() bool { return runtime.NumGoroutine() <= base },
		func() string { return fmt.Sprintf("%d goroutines, baseline %d", runtime.NumGoroutine(), base) })
}

func TestEveryConnectionAuthenticatesAndSelectsItsDatabase(t *testing.T) {
	f := startFake(t, "s3cr3t")
	b, err := New(context.Background(), f.url("alice:s3cr3t@"))
	if err != nil {
		t.Fatal(err)
	}
	defer b.Close()
	ch, unsubscribe := b.Subscribe("proj:1")
	defer unsubscribe()
	if err := b.Publish(context.Background(), "proj:1", envelope(`{"n":1}`)); err != nil {
		t.Fatal(err)
	}
	if got := receive(t, ch); string(got.Data) != `{"n":1}` || got.Type != protocol.WSProjectEv {
		t.Fatalf("got %+v", got)
	}
	auths, selects := f.sent("AUTH"), f.sent("SELECT")
	if len(auths) != 2 || strings.Join(auths[0], " ") != "AUTH alice s3cr3t" || len(selects) != 2 || selects[0][1] != "2" {
		t.Fatalf("AUTH %v, SELECT %v: want both on the publish and the subscribe connection", auths, selects)
	}
}

func TestAWrongPasswordIsRefusedAtNewAndLeavesNothingOpen(t *testing.T) {
	f := startFake(t, "s3cr3t")
	base := runtime.NumGoroutine()
	b, err := New(context.Background(), f.url(":wrong@"))
	if err == nil {
		b.Close()
		t.Fatal("a wrong password was accepted")
	}
	if !strings.Contains(err.Error(), "WRONGPASS") || strings.Contains(err.Error(), "wrong@") {
		t.Fatalf("error %q", err)
	}
	settle(t, base+2) // the fake's accept loop and its server side of the closed connection at most
}

func TestASubscriptionRedialsAfterARedisRestart(t *testing.T) {
	f := startFake(t, "")
	b, err := New(context.Background(), f.url(""))
	if err != nil {
		t.Fatal(err)
	}
	defer b.Close()
	ch, unsubscribe := b.Subscribe("proj:2")
	defer unsubscribe()
	f.dropAll()
	eventually(t, 5*time.Second, func() bool { return len(f.sent("SUBSCRIBE")) >= 2 },
		func() string { return "the subscription never redialled" })
	if err := b.Publish(context.Background(), "proj:2", envelope(`{"n":2}`)); err != nil {
		t.Fatalf("the publish after the restart: %v", err)
	}
	if got := receive(t, ch); string(got.Data) != `{"n":2}` {
		t.Fatalf("got %+v", got)
	}
}

func TestNoPublishIsLostToAnIdleConnectionARestartClosed(t *testing.T) {
	f := startFake(t, "")
	b, err := New(context.Background(), f.url(""))
	if err != nil {
		t.Fatal(err)
	}
	defer b.Close()
	var wg sync.WaitGroup
	for range 8 {
		wg.Go(func() { b.Publish(context.Background(), "c", envelope(`{}`)) })
	}
	wg.Wait()
	pool := b.(*redisBus).publish
	idle := len(pool.idle)
	f.dropAll()
	for i := range idle + 1 {
		if err := b.Publish(context.Background(), "c", envelope(`{}`)); err != nil {
			t.Fatalf("publish %d of %d after the restart: %v", i+1, idle+1, err)
		}
	}
	if len(pool.idle) != idle || len(pool.slots) != idle {
		t.Fatalf("%d idle and %d slots after redialling %d connections", len(pool.idle), len(pool.slots), idle)
	}
}

func TestUnsubscribeAndCloseGiveBackEveryGoroutineAndConnection(t *testing.T) {
	f := startFake(t, "")
	base := runtime.NumGoroutine()
	b, err := NewWithOptions(context.Background(), f.url(""), Options{PoolSize: 2})
	if err != nil {
		t.Fatal(err)
	}
	ch, unsubscribe := b.Subscribe("proj:3")
	_, kept := b.Subscribe("proj:4")
	defer kept()
	unsubscribe()
	if _, open := <-ch; open {
		t.Fatal("the channel stayed open after unsubscribe")
	}
	b.Close()
	settle(t, base)
	live := func() int { n, _ := f.open(); return n }
	eventually(t, 3*time.Second, func() bool { return live() == 0 },
		func() string { return fmt.Sprintf("%d connections still open at the fake", live()) })
}

func TestConcurrentPublishesStayWithinThePool(t *testing.T) {
	f := startFake(t, "")
	b, err := NewWithOptions(context.Background(), f.url(""), Options{PoolSize: 3})
	if err != nil {
		t.Fatal(err)
	}
	defer b.Close()
	done := make(chan error)
	for range 40 {
		go func() { done <- b.Publish(context.Background(), "proj:5", envelope(`{}`)) }()
	}
	for range 40 {
		if err := <-done; err != nil {
			t.Fatal(err)
		}
	}
	if _, peak := f.open(); peak > 3 {
		t.Fatalf("%d connections at once, pool size 3", peak)
	}
}

func TestAPublishHonoursItsContext(t *testing.T) {
	f := startFake(t, "")
	b, err := NewWithOptions(context.Background(), f.url(""), Options{PoolSize: 1})
	if err != nil {
		t.Fatal(err)
	}
	defer b.Close()
	ctx, cancel := context.WithCancel(context.Background())
	cancel()
	if err := b.Publish(ctx, "proj:6", envelope(`{}`)); err == nil {
		t.Fatal("a cancelled publish succeeded")
	}
}
