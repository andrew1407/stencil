package llm

// The reply-picture relay (llm-providers.md §6.6): the shared replyImages corpus walked over the three
// upstream wires, the server cases as the relay shape a client re-checks, and the caps on their own.

import (
	"encoding/base64"
	"encoding/json"
	"errors"
	"reflect"
	"strings"
	"testing"

	"stencil/server/internal/protocol"
)

type replyImageCase struct {
	wireCase
	ExpectImages  []protocol.LlmImage `json:"expectImages"`
	ExpectDropped int                 `json:"expectDropped"`
	Payloads      map[string]payload  `json:"payloads"`
}

// payload is a corpus `payloads` entry: `Bytes` bytes, the head's decoded bytes first and zeros after.
type payload struct {
	Head  string `json:"head"`
	Bytes int    `json:"bytes"`
}

// withPayloads puts each generated payload's base64 wherever its placeholder stands in the case.
func withPayloads(t *testing.T, c replyImageCase) replyImageCase {
	t.Helper()
	for name, p := range c.Payloads {
		head, err := base64.StdEncoding.DecodeString(p.Head)
		if err != nil {
			t.Fatalf("%s: payload %s: %v", c.Name, name, err)
		}
		raw := make([]byte, p.Bytes)
		copy(raw, head)
		text := base64.StdEncoding.EncodeToString(raw)
		c.Response = json.RawMessage(strings.ReplaceAll(string(c.Response), `"`+name+`"`, `"`+text+`"`))
		for i := range c.ExpectImages {
			if c.ExpectImages[i].Data == name {
				c.ExpectImages[i].Data = text
			}
		}
	}
	return c
}

func TestReplyImageFixtures(t *testing.T) {
	var cases []replyImageCase
	readCorpus(t, "replyImages/cases.json", &cases)
	walked := map[string]int{}
	for _, c := range cases {
		c = withPayloads(t, c)
		if c.Provider == "server" {
			checkRelayShape(t, c)
			walked["server"]++
			continue
		}
		provider, ok := wireProvider[c.Provider]
		if !ok {
			t.Fatalf("%s: unknown provider %q", c.Name, c.Provider)
		}
		walkWireCase(t, provider, c.wireCase)
		reply, err := providerClient(provider, "", &mockDoer{status: 200, resp: string(c.Response)}).
			Chat(t.Context(), protocol.LlmChatRequest{Messages: c.Chat.Messages})
		checkReplyImages(t, c, reply, err)
		walked[c.Provider]++
	}
	for _, p := range []string{"ollama", "openai", "anthropic", "server"} {
		if walked[p] == 0 {
			t.Errorf("no %s reply-picture case was walked", p)
		}
	}
}

func checkReplyImages(t *testing.T, c replyImageCase, reply protocol.LlmChatResponse, err error) {
	t.Helper()
	if c.ExpectError != nil && c.ExpectError.Kind == "badReply" {
		var up *UpstreamError
		if !errors.As(err, &up) || !strings.Contains(up.ClientMessage(), "malformed response") {
			t.Errorf("%s: err %v, want a bad-reply upstream error", c.Name, err)
		}
		return
	}
	if err != nil {
		t.Errorf("%s: %v", c.Name, err)
		return
	}
	if !reflect.DeepEqual(reply.Images, nilIfEmpty(c.ExpectImages)) {
		t.Errorf("%s: images\n got %v\nwant %v", c.Name, reply.Images, c.ExpectImages)
	}
}

// checkRelayShape decodes a server case's body as the relay's own DTO and re-checks it as a client does.
func checkRelayShape(t *testing.T, c replyImageCase) {
	t.Helper()
	var relay protocol.LlmChatResponse
	if err := json.Unmarshal(c.Response, &relay); err != nil {
		t.Fatalf("%s: %v", c.Name, err)
	}
	if c.ExpectReply != nil && relay.Text != *c.ExpectReply {
		t.Errorf("%s: text %q, want %q", c.Name, relay.Text, *c.ExpectReply)
	}
	var candidates []*protocol.LlmImage
	for _, img := range relay.Images {
		candidates = append(candidates, testWires.ReplyImages.of(img.MediaType, img.Data))
	}
	kept := testWires.ReplyImages.keep(candidates)
	if !reflect.DeepEqual(kept, nilIfEmpty(c.ExpectImages)) || len(candidates)-len(kept) != c.ExpectDropped {
		t.Errorf("%s: kept %v (dropped %d), want %v (dropped %d)",
			c.Name, kept, len(candidates)-len(kept), c.ExpectImages, c.ExpectDropped)
	}
}

func nilIfEmpty(images []protocol.LlmImage) []protocol.LlmImage {
	if len(images) == 0 {
		return nil
	}
	return images
}

const tinyPNG = "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg=="

func TestReplyImageCapsCheckEveryCandidate(t *testing.T) {
	caps := testWires.ReplyImages
	spaced := tinyPNG[:20] + " \n\t" + tinyPNG[20:]
	if got := caps.of("IMAGE/PNG", spaced); got == nil || got.Data != tinyPNG || got.MediaType != "image/png" {
		t.Fatalf("whitespace is stripped and the declared type matched case-blind: %+v", got)
	}
	for name, data := range map[string]string{
		"unpadded":  strings.TrimRight(tinyPNG, "="),
		"not b64":   "!!!!" + tinyPNG[4:],
		"short":     "iVBORw0KGgo=",
		"gif8ha":    "R0lGOGhhAQABAMKAAAAAAAA=",
		"heic ftyp": "AAAAGGZ0eXBoZWljAAAAAG1pZjE=",
		"truncated": tinyPNG[:len(tinyPNG)-4] + "A===",
	} {
		if caps.of("", data) != nil {
			t.Errorf("%s: kept", name)
		}
	}
	if caps.of("image/jpeg", tinyPNG) != nil {
		t.Error("a declared type the bytes disagree with must drop the picture")
	}
	small := caps
	small.MaxBytes = 60
	if small.of("", tinyPNG) != nil {
		t.Error("a picture past maxBytes decoded must be dropped")
	}
	if caps.ofURL("https://cdn.example.test/cat.png") != nil || caps.ofURL(" data:image/png;base64,"+tinyPNG+" ") == nil {
		t.Error("only a data: URL yields a picture")
	}
	many := make([]*protocol.LlmImage, caps.MaxCount+2)
	for i := range many {
		many[i] = caps.of("", tinyPNG)
	}
	many[0] = nil
	if got := caps.keep(many); len(got) != caps.MaxCount {
		t.Errorf("kept %d, want maxCount %d", len(got), caps.MaxCount)
	}
}

// mp4Clip is an ftyp box with the isom brand, padded with zeros to n bytes, as base64.
func mp4Clip(n int) string {
	raw := make([]byte, n)
	copy(raw, "\x00\x00\x00\x18ftypisom\x00\x00\x02\x00")
	return base64.StdEncoding.EncodeToString(raw)
}

func TestReplyImageCapsClipBudget(t *testing.T) {
	caps := testWires.ReplyImages
	if got := caps.of("video/mp4", mp4Clip(caps.MaxBytes+1)); got == nil || got.MediaType != "video/mp4" {
		t.Error("a clip past maxBytes but within maxClipBytes must be kept")
	}
	if caps.of("", mp4Clip(caps.MaxClipBytes+1)) != nil {
		t.Error("a clip past maxClipBytes must be dropped")
	}
	png := make([]byte, caps.MaxBytes+1)
	copy(png, "\x89PNG\r\n\x1a\n")
	if caps.of("", base64.StdEncoding.EncodeToString(png)) != nil {
		t.Error("a picture past maxBytes must be dropped though a clip that size is kept")
	}
}

// The upstream read and the relay carry the largest clip §6.6 keeps (base64 ≈ 4/3 of maxClipBytes).
func TestLargestClipCrossesTheRelay(t *testing.T) {
	clip := mp4Clip(testWires.ReplyImages.MaxClipBytes)
	body := `{"choices":[{"message":{"content":[{"type":"text","text":"a clip"},` +
		`{"type":"video_url","video_url":{"url":"data:video/mp4;base64,` + clip + `"}}]}}]}`
	got, err := providerClient(ProviderOpenAI, "", &mockDoer{status: 200, resp: body}).
		Chat(t.Context(), protocol.LlmChatRequest{})
	if err != nil || len(got.Images) != 1 || len(got.Images[0].Data) != len(clip) {
		t.Fatalf("largest clip: %d images, %v", len(got.Images), err)
	}
}

func TestParseWiresRefusesMissingReplyImageCaps(t *testing.T) {
	table := string(mustRead(t))
	for _, swap := range [][2]string{{`"replyImages"`, `"replyImagesGone"`}, {`"video/webm"`, `"video/ogg"`},
		{`"maxClipBytes"`, `"maxClipBytesGone"`}, {`"mp4Brands"`, `"mp4BrandsGone"`}} {
		at := strings.LastIndex(table, swap[0]) // the last webm is replyImages.clipTypes' own
		raw := table[:at] + swap[1] + table[at+len(swap[0]):]
		if _, err := ParseWires([]byte(raw)); err == nil || !strings.Contains(err.Error(), "replyImages") {
			t.Errorf("%s → %s must be refused, got %v", swap[0], swap[1], err)
		}
	}
}

func TestOpenAIPicturedNullContentIsBlankAndTextPartsJoin(t *testing.T) {
	body := `{"choices":[{"message":{"content":null,"images":[{"type":"image_url","image_url":{"url":"data:image/png;base64,` +
		tinyPNG + `"}}]}}]}`
	got, err := providerClient(ProviderOpenAI, "", &mockDoer{status: 200, resp: body}).Chat(t.Context(), protocol.LlmChatRequest{})
	if err != nil || got.Text != "" || len(got.Images) != 1 {
		t.Fatalf("pictured null content: %+v, %v", got, err)
	}
	body = `{"choices":[{"message":{"content":[{"type":"text","text":"a "},{"type":"image_url","image_url":"data:image/png;base64,` +
		tinyPNG + `"},{"type":"text","text":"cat"}]}}]}`
	got, err = providerClient(ProviderOpenAI, "", &mockDoer{status: 200, resp: body}).Chat(t.Context(), protocol.LlmChatRequest{})
	if err != nil || got.Text != "a cat" || len(got.Images) != 1 {
		t.Fatalf("content parts: %+v, %v", got, err)
	}
}
