package llm

// The Ollama native chat mapping (llm-contract.md §6.1).

import (
	"context"
	"encoding/json"
	"fmt"

	"stencil/server/internal/protocol"
)

type ollamaMessage struct {
	Role    string   `json:"role"`
	Content string   `json:"content"`
	Images  []string `json:"images,omitempty"` // bare base64, no data: prefix
}

// ollamaOptions carries num_predict, Ollama's name for max_tokens.
type ollamaOptions struct {
	NumPredict int `json:"num_predict,omitempty"`
}

type ollamaRequest struct {
	Model    string          `json:"model"`
	Stream   bool            `json:"stream"`
	Options  *ollamaOptions  `json:"options,omitempty"`
	Messages []ollamaMessage `json:"messages"`
}

type ollamaResponse struct {
	Model   string `json:"model"`
	Message struct {
		Content string          `json:"content"`
		Images  json.RawMessage `json:"images"` // bare base64, type sniffed (§6.6)
	} `json:"message"`
	DoneReason string `json:"done_reason"`
	Error      string `json:"error"`
}

// ollamaMapping is the mapping for a local Ollama server.
type ollamaMapping struct{}

func (ollamaMapping) chat(ctx context.Context, c *Client, req protocol.LlmChatRequest, model string) (protocol.LlmChatResponse, error) {
	body := ollamaRequest{Model: model, Stream: false, Options: &ollamaOptions{NumPredict: c.tokens(req.MaxTokens)},
		Messages: make([]ollamaMessage, 0, 1+len(req.Messages))}
	if req.System != "" {
		body.Messages = append(body.Messages, ollamaMessage{Role: "system", Content: req.System})
	}
	for _, m := range req.Messages {
		msg := ollamaMessage{Role: m.Role, Content: m.Text}
		for _, img := range m.Images {
			msg.Images = append(msg.Images, img.Data)
		}
		body.Messages = append(body.Messages, msg)
	}
	raw, status, err := c.postJSON(ctx, c.base+c.wires.of(ProviderOllama).ChatPath, body, nil)
	if err != nil {
		return protocol.LlmChatResponse{}, err
	}
	var parsed ollamaResponse
	if status < 200 || status >= 300 {
		// Ollama reports failures as {"error":"…"} with no type field — surface it
		// so a missing model reads as itself, not as a bare status code.
		if json.Unmarshal(raw, &parsed) == nil && parsed.Error != "" {
			return protocol.LlmChatResponse{}, c.statusErr(status, "", parsed.Error)
		}
		return protocol.LlmChatResponse{}, c.statusErr(status, "", "")
	}
	if err := json.Unmarshal(raw, &parsed); err != nil {
		return protocol.LlmChatResponse{}, fmt.Errorf("llm: invalid response JSON: %w", err)
	}
	outModel := parsed.Model
	if outModel == "" {
		outModel = model
	}
	// Ollama's done_reason "length" is a truncation; any other completed turn is an ordinary end_turn.
	stop := "end_turn"
	if parsed.DoneReason == "length" {
		stop = "max_tokens"
	}
	var pictures []*protocol.LlmImage
	for _, entry := range listOf(parsed.Message.Images) {
		pictures = append(pictures, c.wires.ReplyImages.of("", stringOf(entry)))
	}
	return protocol.LlmChatResponse{Model: outModel, Text: parsed.Message.Content, StopReason: stop,
		Images: c.wires.ReplyImages.keep(pictures)}, nil
}
