package redisbus

// An in-process Redis for the offline suites: AUTH, SELECT, PING, PUBLISH and SUBSCRIBE over
// RESP2, every command recorded, and a way to drop every connection the way a restart would.

import (
	"bufio"
	"net"
	"strconv"
	"sync"
	"testing"
)

func itoa(n int) string { return strconv.Itoa(n) }

type fakeRedis struct {
	ln       net.Listener
	password string

	mu       sync.Mutex // guards the maps and every write to a connection
	conns    map[net.Conn]bool
	subs     map[string][]*bufio.Writer
	commands [][]string
	peak     int
	// publishReply, when set, is what every PUBLISH is answered with instead of its count: raw wire, or
	// nothing at all for "".
	publishReply *string
}

func startFake(t *testing.T, password string) *fakeRedis {
	t.Helper()
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	f := &fakeRedis{ln: ln, password: password, conns: map[net.Conn]bool{}, subs: map[string][]*bufio.Writer{}}
	go f.accept()
	t.Cleanup(func() { ln.Close(); f.dropAll() })
	return f
}

// url names the fake with userinfo ("" or "user:pass@") and database 2.
func (f *fakeRedis) url(userinfo string) string {
	return "redis://" + userinfo + f.ln.Addr().String() + "/2"
}

func (f *fakeRedis) accept() {
	for {
		c, err := f.ln.Accept()
		if err != nil {
			return
		}
		f.mu.Lock()
		f.conns[c] = true
		f.peak = max(f.peak, len(f.conns))
		f.mu.Unlock()
		go f.serve(c)
	}
}

func (f *fakeRedis) serve(c net.Conn) {
	defer f.forget(c)
	r, w := bufio.NewReader(c), bufio.NewWriter(c)
	authed := f.password == ""
	for {
		cmd, err := readReply(r)
		if err != nil || len(cmd.elems) == 0 {
			return
		}
		args := make([]string, 0, len(cmd.elems))
		for _, e := range cmd.elems {
			args = append(args, e.str)
		}
		f.mu.Lock()
		f.commands = append(f.commands, args)
		override := f.publishReply
		f.mu.Unlock()
		answer := f.answer(args, &authed, w)
		if args[0] == "PUBLISH" && override != nil {
			answer = *override
		}
		f.mu.Lock()
		w.WriteString(answer)
		w.Flush()
		f.mu.Unlock()
	}
}

func (f *fakeRedis) answer(args []string, authed *bool, w *bufio.Writer) string {
	switch {
	case args[0] == "AUTH" && args[len(args)-1] == f.password:
		*authed = true
		return "+OK\r\n"
	case args[0] == "AUTH":
		return "-WRONGPASS invalid username-password pair\r\n"
	case !*authed:
		return "-NOAUTH Authentication required.\r\n"
	case args[0] == "SELECT", args[0] == "PING":
		return "+OK\r\n"
	case args[0] == "PUBLISH":
		return ":" + itoa(f.publish(args[1], args[2])) + "\r\n"
	case args[0] == "SUBSCRIBE":
		f.mu.Lock()
		f.subs[args[1]] = append(f.subs[args[1]], w)
		f.mu.Unlock()
		return "*3\r\n$9\r\nsubscribe\r\n$" + itoa(len(args[1])) + "\r\n" + args[1] + "\r\n:1\r\n"
	}
	return "-ERR unknown command\r\n"
}

func (f *fakeRedis) publish(channel, payload string) int {
	f.mu.Lock()
	defer f.mu.Unlock()
	for _, w := range f.subs[channel] {
		w.WriteString("*3\r\n$7\r\nmessage\r\n$" + itoa(len(channel)) + "\r\n" + channel + "\r\n")
		w.WriteString("$" + itoa(len(payload)) + "\r\n" + payload + "\r\n")
		w.Flush()
	}
	return len(f.subs[channel])
}

func (f *fakeRedis) forget(c net.Conn) {
	f.mu.Lock()
	defer f.mu.Unlock()
	delete(f.conns, c)
	c.Close()
}

// dropAll closes every connection and forgets every subscriber, as a Redis restart does.
func (f *fakeRedis) dropAll() {
	f.mu.Lock()
	defer f.mu.Unlock()
	for c := range f.conns {
		c.Close()
	}
	f.subs = map[string][]*bufio.Writer{}
}

func (f *fakeRedis) sent(command string) [][]string {
	f.mu.Lock()
	defer f.mu.Unlock()
	var out [][]string
	for _, args := range f.commands {
		if args[0] == command {
			out = append(out, args)
		}
	}
	return out
}

func (f *fakeRedis) open() (live, peak int) {
	f.mu.Lock()
	defer f.mu.Unlock()
	return len(f.conns), f.peak
}

// answerPublishWith makes every later PUBLISH get raw as its reply; "" leaves it unanswered.
func (f *fakeRedis) answerPublishWith(raw string) {
	f.mu.Lock()
	defer f.mu.Unlock()
	f.publishReply = &raw
}
