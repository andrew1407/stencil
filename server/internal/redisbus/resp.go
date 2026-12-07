// RESP2, the Redis wire: a command is an array of bulk strings, a reply one typed value. Both are
// pinned by common/fixtures/redis/ (commands.json, replies.json), shared with the bot's client.
package redisbus

import (
	"bufio"
	"errors"
	"fmt"
	"io"
	"strconv"
)

// Caps on what one reply may make this process hold: Redis's own bulk limit is 512 MiB, but no
// reply this bus reads is near 64 MiB, nor nests past an array of arrays.
const (
	maxBulkBytes   = 64 << 20
	maxArrayLength = 1 << 16
	maxDepth       = 4
)

// errProtocol marks a reply that is not RESP2; the connection that sent it is discarded.
var errProtocol = errors.New("redisbus: malformed reply")

// reply is one decoded RESP2 value. kind is its type byte: '+', '-', ':', '$' or '*'.
type reply struct {
	kind  byte
	str   string
	num   int64
	null  bool
	elems []reply
}

// redisError is a '-' reply: Redis refused the command, and the connection stays usable.
type redisError string

func (e redisError) Error() string { return "redis: " + string(e) }

// writeCommand encodes args as one RESP2 command into w; the caller flushes.
func writeCommand(w *bufio.Writer, args ...string) {
	w.WriteString("*" + strconv.Itoa(len(args)) + "\r\n")
	for _, arg := range args {
		w.WriteString("$" + strconv.Itoa(len(arg)) + "\r\n")
		w.WriteString(arg)
		w.WriteString("\r\n")
	}
}

// readReply decodes one reply from r.
func readReply(r *bufio.Reader) (reply, error) {
	return readValue(r, 0)
}

func readValue(r *bufio.Reader, depth int) (reply, error) {
	line, err := readLine(r)
	if err != nil {
		return reply{}, err
	}
	if len(line) == 0 {
		return reply{}, errProtocol
	}
	kind, body := line[0], string(line[1:])
	switch kind {
	case '+', '-':
		return reply{kind: kind, str: body}, nil
	case ':':
		n, err := strconv.ParseInt(body, 10, 64)
		if err != nil {
			return reply{}, errProtocol
		}
		return reply{kind: kind, num: n}, nil
	case '$':
		return readBulk(r, body)
	case '*':
		return readArray(r, body, depth)
	}
	return reply{}, fmt.Errorf("%w: type %q", errProtocol, kind)
}

func readBulk(r *bufio.Reader, length string) (reply, error) {
	n, err := strconv.Atoi(length)
	if err != nil || n < -1 || n > maxBulkBytes {
		return reply{}, errProtocol
	}
	if n == -1 {
		return reply{kind: '$', null: true}, nil
	}
	buf := make([]byte, n+2)
	if _, err := io.ReadFull(r, buf); err != nil {
		return reply{}, truncated(err)
	}
	if buf[n] != '\r' || buf[n+1] != '\n' {
		return reply{}, errProtocol
	}
	return reply{kind: '$', str: string(buf[:n])}, nil
}

func readArray(r *bufio.Reader, length string, depth int) (reply, error) {
	n, err := strconv.Atoi(length)
	if err != nil || n < -1 || n > maxArrayLength || depth >= maxDepth {
		return reply{}, errProtocol
	}
	if n == -1 {
		return reply{kind: '*', null: true}, nil
	}
	elems := make([]reply, 0, n)
	for range n {
		elem, err := readValue(r, depth+1)
		if err != nil {
			return reply{}, err
		}
		elems = append(elems, elem)
	}
	return reply{kind: '*', elems: elems}, nil
}

// readLine returns one CRLF-terminated line without its CRLF; a line past the reader's buffer,
// or ended by a bare LF, is malformed.
func readLine(r *bufio.Reader) ([]byte, error) {
	line, err := r.ReadSlice('\n')
	if errors.Is(err, bufio.ErrBufferFull) {
		return nil, errProtocol
	}
	if err != nil {
		return nil, truncated(err)
	}
	if len(line) < 2 || line[len(line)-2] != '\r' {
		return nil, errProtocol
	}
	return line[:len(line)-2], nil
}

// truncated reads a stream that ended mid-reply as a broken connection.
func truncated(err error) error {
	if errors.Is(err, io.EOF) {
		return io.ErrUnexpectedEOF
	}
	return err
}
