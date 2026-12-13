# userEcho fixtures — the §10 user-echo guard's reading of the user's text

`openUrl`, the console `openFile` and a `save` op's `path` accept only what the user wrote
themselves (`contracts/llm/llm-profiles.md`, "The user-echo guard"). These vectors pin how every
surface reads one piece of the user's own text; which turns count as the user's own (never the
assistant's, a paired peer's, a restored document's or a note the surface wrote) is each surface's
own test.

`cases.json` is an array of:

| field | req | meaning |
|---|---|---|
| `name` | yes | unique |
| `text` | yes | text the user typed in this conversation |
| `value` | yes | the URL or path the plan names |
| `kind` | yes | `url` — the value itself must be echoed; `path` — the value, or a folder it sits in |
| `echoed` | yes | whether the guard lets the op run |

The rule. A value is echoed when it stands in the text as a **whole word**: it starts at the
start of the text or after whitespace, a quote or an angle bracket (opening brackets `([{` may
stand between), and it is followed — after any run of `)]}.,;:!?` — by the end of the text,
whitespace, a quote or an angle bracket. So a prefix of a longer URL, host or path is never an
echo, and an empty value never is. A `path` is also echoed when a folder it sits in was written
as a whole word, with or without its trailing slash — unless the path holds `..`, and never for
the root alone. Whitespace here is ASCII; matching is byte for byte.

Walked by `cli/tests/llm/user_echo_fixtures_test.zig` and
`desktop/tests/llm/plan/executor/userEchoFixtures.headless.cpp`, and — their `url` cases, as they run no path op — by
`pystencil/tests/fixtures/test_fixture_userecho.py`, `browser/tests/llm/plan/opPlanOpenUrl.test.js`,
`bot/tests/Stencil.TelegramBot.Tests/Llm/Plan/UserEchoFixtureWalkerTests.cs` and
`browser-extension/tests/llm/plan/openUrlEcho.test.js`.
