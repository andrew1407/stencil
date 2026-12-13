// RESP2, the Redis wire: a command is an array of bulk strings, a reply one typed value. Both are
// pinned by common/fixtures/redis/ (commands.json, replies.json), shared with the bot's client.
package redisbus

import (
	"bufio"
	"errors"
	"fmt"
	"io"
	"strconv"
	"strings"
)

// Caps on what one reply may make this process hold: Redis's own bulk limit is 512 MiB, but no
// reply this bus reads is near 64 MiB, nor nests past an array of arrays. maxReplyBytes counts every
// wire byte of one reply: a bulk at its cap, with room for its header and the frames around it.
const (
	maxBulkBytes   = 64 << 20
	maxArrayLength = 1 << 16
	maxDepth       = 4
	maxLineBytes   = 64 << 10 // the reader's buffer: a line, its CRLF included, fits in it
	maxReplyBytes  = maxBulkBytes + maxLineBytes
	growFrom       = 4 << 10 // the bytes a bulk starts with before its content arrives
	growElems      = 64      // the elements an array starts with
)

// errProtocol marks a reply that is not RESP2; the connection that sent it is discarded. errPastCap
// is the well-formed reply that passes one of the caps above, refused before its bytes are read.
var (
	errProtocol = errors.New("redisbus: malformed reply")
	errPastCap  = fmt.Errorf("%w: past a cap", errProtocol)
)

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

// replyReader is one reply's read: left is what remains of its maxReplyBytes.
type replyReader struct {
	r    *bufio.Reader
	left int
}

// readReply decodes one reply from r, whose buffer holds maxLineBytes.
func readReply(r *bufio.Reader) (reply, error) {
	rr := replyReader{r: r, left: maxReplyBytes}
	return rr.readValue(0)
}

func (rr *replyReader) readValue(depth int) (reply, error) {
	line, err := rr.readLine()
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
		return rr.readBulk(body)
	case '*':
		return rr.readArray(body, depth)
	}
	return reply{}, fmt.Errorf("%w: type %q", errProtocol, kind)
}

// Neither a bulk nor an array reserves its declared length: memory is taken as the bytes arrive, so a
// header alone pins nothing.
func (rr *replyReader) readBulk(length string) (reply, error) {
	n, err := strconv.Atoi(length)
	if err != nil || n < -1 {
		return reply{}, errProtocol
	}
	if n == -1 {
		return reply{kind: '$', null: true}, nil
	}
	if n > maxBulkBytes || n+2 > rr.left {
		return reply{}, errPastCap
	}
	rr.left -= n + 2
	var body strings.Builder
	body.Grow(min(n, growFrom))
	if _, err := io.CopyN(&body, rr.r, int64(n)); err != nil {
		return reply{}, truncated(err)
	}
	var end [2]byte
	if _, err := io.ReadFull(rr.r, end[:]); err != nil {
		return reply{}, truncated(err)
	}
	if end != [2]byte{'\r', '\n'} {
		return reply{}, errProtocol
	}
	return reply{kind: '$', str: body.String()}, nil
}

func (rr *replyReader) readArray(length string, depth int) (reply, error) {
	n, err := strconv.Atoi(length)
	if err != nil || n < -1 {
		return reply{}, errProtocol
	}
	if n > maxArrayLength || depth >= maxDepth {
		return reply{}, errPastCap
	}
	if n == -1 {
		return reply{kind: '*', null: true}, nil
	}
	elems := make([]reply, 0, min(n, growElems))
	for range n {
		elem, err := rr.readValue(depth + 1)
		if err != nil {
			return reply{}, err
		}
		elems = append(elems, elem)
	}
	return reply{kind: '*', elems: elems}, nil
}

// readLine returns one CRLF-terminated line without its CRLF; a line past the reader's buffer or the
// reply's budget is past a cap, one ended by a bare LF malformed.
func (rr *replyReader) readLine() ([]byte, error) {
	line, err := rr.r.ReadSlice('\n')
	if errors.Is(err, bufio.ErrBufferFull) {
		return nil, errPastCap
	}
	if err != nil {
		return nil, truncated(err)
	}
	if len(line) < 2 || line[len(line)-2] != '\r' {
		return nil, errProtocol
	}
	if rr.left -= len(line); rr.left < 0 {
		return nil, errPastCap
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
