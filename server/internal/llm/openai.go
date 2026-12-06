package llm

// The OpenAI-compatible chat-completions mapping (llm-contract.md §6.2) — LM
// Studio, llama.cpp and anything else speaking the same route.

import (
	"context"
	"encoding/json"
	"fmt"
	"strings"

	"stencil/server/internal/protocol"
)

type openAIContent struct {
	Type     string `json:"type"`
	Text     string `json:"text,omitempty"`
	ImageURL *struct {
		URL string `json:"url"`
	} `json:"image_url,omitempty"`
}

type openAIMessage struct {
	Role string `json:"role"`
	// string for text-only turns, []openAIContent when images ride along —
	// the shape the API itself documents.
	Content any `json:"content"`
}

type openAIRequest struct {
	Model     string          `json:"model"`
	Stream    bool            `json:"stream"`
	MaxTokens int             `json:"max_tokens,omitempty"`
	Messages  []openAIMessage `json:"messages"`
}

type openAIResponse struct {
	Model   string `json:"model"`
	Choices []struct {
		Message struct {
			Content json.RawMessage `json:"content"` // a string, or an array of text, image_url and video_url parts
			Images  json.RawMessage `json:"images"`  // OpenRouter's pictures, image_url parts too
		} `json:"message"`
		FinishReason string `json:"finish_reason"`
	} `json:"choices"`
	Error struct {
		Message string `json:"message"`
		// type/code carry the machine-readable reason (invalid_api_key,
		// insufficient_quota, model_not_found) — more reliable than the prose.
		Type string `json:"type"`
		Code any    `json:"code"` // string on OpenAI, a number on some clones
	} `json:"error"`
}

// openAIMapping is the mapping for any OpenAI-compatible server.
type openAIMapping struct{}

func (openAIMapping) chat(ctx context.Context, c *Client, req protocol.LlmChatRequest, model string) (protocol.LlmChatResponse, error) {
	body := openAIRequest{Model: model, Stream: false, MaxTokens: c.tokens(req.MaxTokens),
		Messages: make([]openAIMessage, 0, 1+len(req.Messages))}
	if req.System != "" {
		body.Messages = append(body.Messages, openAIMessage{Role: "system", Content: req.System})
	}
	for _, m := range req.Messages {
		if len(m.Images) == 0 {
			body.Messages = append(body.Messages, openAIMessage{Role: m.Role, Content: m.Text})
			continue
		}
		parts := make([]openAIContent, 0, 1+len(m.Images))
		parts = append(parts, openAIContent{Type: "text", Text: m.Text})
		for _, img := range m.Images {
			part := openAIContent{Type: "image_url"}
			part.ImageURL = &struct {
				URL string `json:"url"`
			}{URL: "data:" + img.MediaType + ";base64," + img.Data}
			parts = append(parts, part)
		}
		body.Messages = append(body.Messages, openAIMessage{Role: m.Role, Content: parts})
	}
	headers := map[string]string{}
	if c.key != "" { // optional: LM Studio / llama.cpp need none
		headers["Authorization"] = "Bearer " + c.key
	}
	raw, status, err := c.postJSON(ctx, c.base+c.wires.of(ProviderOpenAI).ChatPath, body, headers)
	if err != nil {
		return protocol.LlmChatResponse{}, err
	}
	var parsed openAIResponse
	if status < 200 || status >= 300 {
		if json.Unmarshal(raw, &parsed) == nil && parsed.Error.Message != "" {
			errType := parsed.Error.Type
			if code, ok := parsed.Error.Code.(string); ok && code != "" {
				errType = strings.TrimSpace(errType + " " + code)
			}
			return protocol.LlmChatResponse{}, c.statusErr(status, errType, parsed.Error.Message)
		}
		return protocol.LlmChatResponse{}, c.statusErr(status, "", "")
	}
	if err := json.Unmarshal(raw, &parsed); err != nil {
		return protocol.LlmChatResponse{}, fmt.Errorf("llm: invalid response JSON: %w", err)
	}
	out := protocol.LlmChatResponse{Model: parsed.Model}
	if out.Model == "" {
		out.Model = model
	}
	if len(parsed.Choices) == 0 {
		return protocol.LlmChatResponse{}, c.badReply(status, openAINoContent)
	}
	choice := parsed.Choices[0]
	text, pictures := openAIReply(c.wires.ReplyImages, choice.Message.Content, choice.Message.Images)
	out.Images = c.wires.ReplyImages.keep(pictures)
	if text == nil && len(out.Images) == 0 {
		return protocol.LlmChatResponse{}, c.badReply(status, openAINoContent)
	}
	if text != nil {
		out.Text = *text
	}
	// Map the OpenAI finish reason onto the contract's stopReason vocabulary
	// so clients apply the SAME truncation rule for every provider (§6.3).
	switch strings.ToLower(choice.FinishReason) {
	case "length":
		out.StopReason = "max_tokens"
	case "content_filter":
		out.StopReason = "refusal"
	default:
		out.StopReason = "end_turn"
	}
	return out, nil
}

// openAINoContent is the bad-reply detail: no choice, or a null content with no picture kept (§6.6).
const openAINoContent = "malformed response (no choices[0].message.content)"

type openAIPart struct {
	Type     string          `json:"type"`
	Text     json.RawMessage `json:"text"`
	ImageURL json.RawMessage `json:"image_url"` // {url} or a bare string
	VideoURL json.RawMessage `json:"video_url"` // a clip's, the same shape
}

// url is the part's media URL: video_url's on a video_url part, image_url's otherwise.
func (p openAIPart) url() string {
	if p.Type == "video_url" {
		return openAIImageURL(p.VideoURL)
	}
	return openAIImageURL(p.ImageURL)
}

// openAIReply reads a message's text (the string, or its text parts joined; nil when neither) and its picture
// candidates: content's image_url and video_url parts, then images[], each only a data: URL (§6.6).
func openAIReply(caps ReplyImageCaps, content, images json.RawMessage) (*string, []*protocol.LlmImage) {
	var text *string
	if isJSONString(content) {
		s := stringOf(content)
		text = &s
	}
	var pictures []*protocol.LlmImage
	if parts := listOf(content); parts != nil {
		var joined strings.Builder
		for _, raw := range parts {
			var p openAIPart
			_ = json.Unmarshal(raw, &p)
			switch p.Type {
			case "text":
				joined.WriteString(stringOf(p.Text))
			case "image_url", "video_url":
				pictures = append(pictures, caps.ofURL(p.url()))
			}
		}
		s := joined.String()
		text = &s
	}
	for _, raw := range listOf(images) {
		var p openAIPart
		_ = json.Unmarshal(raw, &p)
		pictures = append(pictures, caps.ofURL(p.url()))
	}
	return text, pictures
}

func openAIImageURL(raw json.RawMessage) string {
	var obj struct {
		URL string `json:"url"`
	}
	if json.Unmarshal(raw, &obj) == nil && obj.URL != "" {
		return obj.URL
	}
	return stringOf(raw)
}
