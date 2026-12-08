package redisbus

// Fuzzes the RESP2 reader, seeded with the shared corpus's wires: any bytes are either refused
// or read as a reply inside the caps that, written back canonically, reads as itself.

import (
	"bufio"
	"bytes"
	"reflect"
	"strconv"
	"testing"

	"stencil/server/internal/testutil"
)

// readerBytes is the buffer conn.go reads through, so the line cap is the production one.
const readerBytes = 64 << 10

// appendReply writes r in RESP2's canonical form: no sign or leading zero a reader would drop.
func appendReply(b []byte, r reply) []byte {
	b = append(b, r.kind)
	switch {
	case r.kind == '+' || r.kind == '-':
		b = append(b, r.str...)
	case r.kind == ':':
		b = strconv.AppendInt(b, r.num, 10)
	case r.null:
		b = append(b, "-1"...)
	case r.kind == '$':
		b = strconv.AppendInt(b, int64(len(r.str)), 10)
		b = append(append(b, "\r\n"...), r.str...)
	default:
		b = strconv.AppendInt(b, int64(len(r.elems)), 10)
		b = append(b, "\r\n"...)
		for _, e := range r.elems {
			b = appendReply(b, e)
		}
		return b
	}
	return append(b, "\r\n"...)
}

// withinCaps reports whether r, an array's element at depth, holds nothing past the reader's caps.
func withinCaps(r reply, depth int) bool {
	if len(r.str) > maxBulkBytes || len(r.elems) > maxArrayLength {
		return false
	}
	if r.kind == '*' && depth >= maxDepth {
		return false
	}
	for _, e := range r.elems {
		if !withinCaps(e, depth+1) {
			return false
		}
	}
	return true
}

func FuzzReadReply(f *testing.F) {
	var corpus []struct {
		Wire string `json:"wire"`
	}
	testutil.ReadFixture(f, "redis/replies.json", &corpus)
	for _, c := range corpus {
		f.Add([]byte(c.Wire))
	}
	f.Fuzz(func(t *testing.T, wire []byte) {
		got, err := readReply(bufio.NewReaderSize(bytes.NewReader(wire), readerBytes))
		if err != nil {
			return
		}
		if !withinCaps(got, 0) {
			t.Fatalf("read a reply past the caps from %q", wire)
		}
		canonical := appendReply(nil, got)
		again, err := readReply(bufio.NewReaderSize(bytes.NewReader(canonical), readerBytes))
		if err != nil {
			t.Fatalf("%q read once, but its canonical form %q is refused: %v", wire, canonical, err)
		}
		if !reflect.DeepEqual(again, got) {
			t.Fatalf("%q read as %+v, its canonical form %q as %+v", wire, got, canonical, again)
		}
	})
}
