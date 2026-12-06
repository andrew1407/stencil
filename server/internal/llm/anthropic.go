package llm

// The Anthropic Messages API mapping (llm-contract.md §6.3).

import (
	"context"
	"encoding/json"
	"fmt"
	"strings"

	"stencil/server/internal/protocol"
)

type anthropicRequest struct {
	Model     string             `json:"model"`
	MaxTokens int                `json:"max_tokens"`
	System    string             `json:"system,omitempty"`
	Messages  []anthropicMessage `json:"messages"`
}

type anthropicMessage struct {
	Role    string             `json:"role"`
	Content []anthropicContent `json:"content"`
}

type anthropicContent struct {
	Type   string           `json:"type"` // "text" | "image"
	Text   string           `json:"text,omitempty"`
	Source *anthropicSource `json:"source,omitempty"`
}

type anthropicSource struct {
	Type      string `json:"type"` // always "base64"
	MediaType string `json:"media_type"`
	Data      string `json:"data"`
}

type anthropicResponse struct {
	Model      string `json:"model"`
	StopReason string `json:"stop_reason"`
	Content    []struct {
		Type   string          `json:"type"`
		Text   string          `json:"text"`
		Source json.RawMessage `json:"source"` // a "base64" source is a picture; a "url" one is never fetched
	} `json:"content"`
}

// anthropicError is the non-2xx envelope {type:"error",error:{type,message}}.
type anthropicError struct {
	Type  string `json:"type"`
	Error struct {
		Type    string `json:"type"`
		Message string `json:"message"`
	} `json:"error"`
}

// anthropicMapping is the default mapping (provider "" or "anthropic").
type anthropicMapping struct{}

// chat translates one protocol chat turn to the Anthropic Messages API and
// back. The request's MaxTokens is clamped to the server cap.
func (anthropicMapping) chat(ctx context.Context, c *Client, req protocol.LlmChatRequest, model string) (protocol.LlmChatResponse, error) {
	body := anthropicRequest{
		Model: model, MaxTokens: c.tokens(req.MaxTokens), System: req.System,
		Messages: make([]anthropicMessage, 0, len(req.Messages)),
	}
	for _, m := range req.Messages {
		msg := anthropicMessage{Role: m.Role, Content: make([]anthropicContent, 0, 1+len(m.Images))}
		if m.Text != "" {
			msg.Content = append(msg.Content, anthropicContent{Type: "text", Text: m.Text})
		}
		for _, img := range m.Images {
			msg.Content = append(msg.Content, anthropicContent{
				Type:   "image",
				Source: &anthropicSource{Type: "base64", MediaType: img.MediaType, Data: img.Data},
			})
		}
		body.Messages = append(body.Messages, msg)
	}
	headers := map[string]string{"x-api-key": c.key, "anthropic-version": c.wires.AnthropicUpstream.Version}
	raw, status, err := c.postJSON(ctx, c.base+c.wires.of(ProviderAnthropic).ChatPath, body, headers)
	if err != nil {
		return protocol.LlmChatResponse{}, err
	}

	if status < 200 || status >= 300 {
		// The {type,message} envelope is what says WHY (out of credits, bad key,
		// unknown model); classify it rather than collapsing to a status.
		var envelope anthropicError
		if json.Unmarshal(raw, &envelope) == nil && envelope.Error.Message != "" {
			return protocol.LlmChatResponse{}, c.statusErr(status, envelope.Error.Type, envelope.Error.Message)
		}
		return protocol.LlmChatResponse{}, c.statusErr(status, "", "")
	}

	var parsed anthropicResponse
	if err := json.Unmarshal(raw, &parsed); err != nil {
		return protocol.LlmChatResponse{}, fmt.Errorf("llm: invalid response JSON: %w", err)
	}
	var text strings.Builder
	var pictures []*protocol.LlmImage
	for _, block := range parsed.Content {
		switch block.Type {
		case "text":
			text.WriteString(block.Text)
		case "image":
			pictures = append(pictures, c.anthropicPicture(block.Source))
		}
	}
	outModel := parsed.Model
	if outModel == "" {
		outModel = model
	}
	return protocol.LlmChatResponse{Model: outModel, Text: text.String(), StopReason: parsed.StopReason,
		Images: c.wires.ReplyImages.keep(pictures)}, nil
}

func (c *Client) anthropicPicture(raw json.RawMessage) *protocol.LlmImage {
	var src anthropicSource
	if json.Unmarshal(raw, &src) != nil || src.Type != "base64" {
		return nil
	}
	return c.wires.ReplyImages.of(src.MediaType, src.Data)
}
