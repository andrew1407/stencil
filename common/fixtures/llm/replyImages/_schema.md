# replyImages fixtures — llm-providers.md §6.6 reply-picture conformance vectors

The pictures a model reply carries on each wire, checked against `providers.json` → `replyImages`.
Same case shape as [`../providerWire/_schema.md`](../providerWire/_schema.md), plus:

| field | req | meaning |
|---|---|---|
| `expectImages` | no | the kept pictures in reply order, each `{ mediaType, data }` (base64, whitespace removed); absent means `[]` |
| `expectDropped` | no | how many image parts failed a cap, the type allowlist, the signature or the base64 check, or were a non-`data:` URL; absent means `0` |
| `payloads` | no | `{ "<placeholder>": { "head": "<base64>", "bytes": N } }` — a payload too large to hold inline (the byte caps): the walker builds `N` bytes, `head`'s decoded bytes first and zeros after, base64-encodes them (standard, padded) and puts that text wherever a string in `response` or `expectImages` equals the placeholder |

Walked by the surfaces that read reply pictures — `browser/tests/llm/llmWireFixtures.test.js`,
the extension's `tests/llm/wireFixtures.test.js`, desktop's `llmWireFixtures.headless.cpp`, the server's
`server/internal/llm/replyimages_test.go`, the bot's `bot/tests/Stencil.TelegramBot.Tests/Llm/Wire/ReplyImagesFixtureWalkerTests.cs` (its three wires), mcp's `mcp/tests/llm_reply_images_fixtures_test.rs`, the cli's `cli/tests/llm/reply_images_fixtures_test.zig` and pystencil's `pystencil/tests/fixtures/test_fixture_replyimages.py`. A surface that reads text only never walks this family; its
`providerWire/` walk is unchanged.
