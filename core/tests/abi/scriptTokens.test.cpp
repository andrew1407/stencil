// The bulk reads: the token stream of abi/scriptShared.inc in both spellings (the wasm export the
// browser's script editor reads and the CLI one pystencil reads answer the per-token reader's
// quadruples), and the wasm-only op pack, which carries every string by its length.
#include "doctest.h"
#include "cliApi.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

extern "C" {
  int stencil_scriptParse(const char*, int);
  void stencil_scriptDestroy(int);
  int stencil_scriptTokenCount(int);
  int stencil_scriptTokenAt(int, int, int*, int*, int*, int*);
  int stencil_scriptTokens(int, int*, int);
  int stencil_scriptOpCount(int);
  int stencil_scriptOpPack(int, int, unsigned char*, int);
}

TEST_CASE("scriptTokens: the wasm and CLI spellings read the same stream as the per-token reader") {
  const char* src = "@source a.png:\n  @filter #ccc # tail\n  @line (0,0) (10,5)\n";
  const int len = static_cast<int>(std::strlen(src));
  const int wasm = stencil_scriptParse(src, len);
  const int cli = stencil_cli_scriptParse(src, len);
  REQUIRE((wasm > 0 && cli > 0));
  const int n = stencil_scriptTokenCount(wasm);
  REQUIRE(n > 5);
  REQUIRE(stencil_cli_scriptTokenCount(cli) == n);
  std::vector<int> a(static_cast<std::size_t>(4 * n), -1), b(a.size(), -1);
  CHECK(stencil_scriptTokens(wasm, a.data(), n) == n);
  CHECK(stencil_cli_scriptTokens(cli, b.data(), n) == n);
  CHECK(a == b);
  for (int i = 0; i < n; ++i) {
    int q[4] = {-1, -1, -1, -1};
    REQUIRE(stencil_scriptTokenAt(wasm, i, &q[0], &q[1], &q[2], &q[3]) == 1);
    for (int k = 0; k < 4; ++k) CHECK(a[static_cast<std::size_t>(4 * i + k)] == q[k]);
  }
  CHECK(stencil_scriptTokens(4242, a.data(), n) == -1);
  stencil_scriptDestroy(wasm);
  stencil_cli_scriptDestroy(cli);
}

TEST_CASE("scriptOpPack: one op in one buffer, its strings by length so a NUL survives") {
  const std::string src = std::string("@source a.png:\n  @layout \"x") + '\0' + "y.json\" replace\n";
  const int h = stencil_scriptParse(src.data(), static_cast<int>(src.size()));
  REQUIRE(h > 0);
  REQUIRE(stencil_scriptOpCount(h) == 2);
  const int need = stencil_scriptOpPack(h, 1, nullptr, 0);
  REQUIRE(need > 32);
  std::vector<double> buf(static_cast<std::size_t>(need) / 8 + 1);
  auto* out = reinterpret_cast<unsigned char*>(buf.data());
  CHECK(stencil_scriptOpPack(h, 1, out, need - 1) == need);
  REQUIRE(stencil_scriptOpPack(h, 1, out, need) == need);
  std::int32_t head[8];
  std::memcpy(head, out, sizeof head);
  CHECK(head[3] == 2);  // line
  REQUIRE(head[5] >= 1);
  std::int32_t len0 = 0;
  std::memcpy(&len0, out + 32 + 8 * head[7], 4);
  CHECK(std::string(reinterpret_cast<const char*>(out) + 36 + 8 * head[7], static_cast<std::size_t>(len0)) ==
        std::string("x") + '\0' + "y.json");
  CHECK(stencil_scriptOpPack(h, 9, out, need) == -1);
  CHECK(stencil_scriptOpPack(4242, 0, out, need) == -1);
  stencil_scriptDestroy(h);
}
