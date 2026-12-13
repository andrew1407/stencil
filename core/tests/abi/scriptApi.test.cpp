#include "doctest.h"

#include "cliApi.h"

#include <cstring>
#include <string>
#include <thread>
#include <vector>

// The extern "C" script surface, driven through its own prototypes. The wasm twin is
// emitted from the same abi/scriptShared.inc, so this also guards that body.
extern "C" {
  int stencil_scriptParse(const char*, int);
  void stencil_scriptDestroy(int);
  int stencil_scriptDiagRelated(int, int, int*, int*, int*);
}

namespace {

  const char* kScript =
      "@source a.png:\n  @crop 10%\n  @rect (10,10) (100,80)\n  @save out.png\n";

  struct Handle {
    int h;
    explicit Handle(const std::string& src)
        : h(stencil_cli_scriptParse(src.data(), static_cast<int>(src.size()))) {}
    ~Handle() { stencil_cli_scriptDestroy(h); }
  };

}  // namespace

TEST_CASE("stencil_cli_scriptParse returns a handle and reports no errors for a good script") {
  Handle s{kScript};
  CHECK(s.h > 0);
  CHECK(stencil_cli_scriptErrorCount(s.h) == 0);
  CHECK(stencil_cli_scriptBlockCount(s.h) == 1);
  CHECK(stencil_cli_scriptOpCount(s.h) == 4);
  CHECK(stencil_cli_scriptTokenCount(s.h) > 0);
}

TEST_CASE("an unknown handle is refused, never dereferenced") {
  CHECK(stencil_cli_scriptErrorCount(4242) == -1);
  CHECK(stencil_cli_scriptOpCount(4242) == -1);
  CHECK(stencil_cli_scriptBlockCount(4242) == -1);
  CHECK(stencil_cli_scriptDiagCount(4242) == -1);
  CHECK(stencil_cli_scriptDump(4242) == nullptr);
  CHECK(stencil_cli_scriptBlockAt(4242, 0, nullptr, nullptr, nullptr, nullptr) == nullptr);
  CHECK(stencil_cli_scriptOpStr(4242, 0, 0) == nullptr);
  CHECK(stencil_cli_scriptTokenAt(4242, 0, nullptr, nullptr, nullptr, nullptr) == 0);
  stencil_cli_scriptDestroy(4242);  // no-op, not a crash
  CHECK(stencil_cli_scriptParse(nullptr, 0) == 0);
}

TEST_CASE("a block reports its spec, kind and op range") {
  Handle s{kScript};
  int kind = -1, frame = -1, opStart = -1, opCount = -1;
  const char* spec = stencil_cli_scriptBlockAt(s.h, 0, &kind, &frame, &opStart, &opCount);
  REQUIRE(spec != nullptr);
  CHECK(std::strcmp(spec, "a.png") == 0);
  CHECK(kind == 1);  // SourceKind::FILE
  CHECK(frame == 0);
  CHECK(opStart == 0);
  CHECK(opCount == 4);
}

TEST_CASE("an op reports its kind, edit number and payload counts") {
  Handle s{kScript};
  int kind = -1, block = -1, edit = -1, line = -1, col = -1, strs = -1, nums = -1;
  REQUIRE(stencil_cli_scriptOpAt(s.h, 1, &kind, &block, &edit, &line, &col, &strs, &nums) == 1);
  CHECK(kind == 2);  // OpKind::CROP
  CHECK(block == 0);
  CHECK(edit == 1);
  CHECK(line == 2);
  CHECK(nums == 1);

  double v = -1.0;
  CHECK(stencil_cli_scriptOpNum(s.h, 1, 0, &v) == 1);
  CHECK(v == doctest::Approx(0.0));            // landscape off
  CHECK(stencil_cli_scriptOpNum(s.h, 1, 9, &v) == 0);  // out of range
  CHECK(stencil_cli_scriptOpAt(s.h, 99, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
                               nullptr) == 0);
}

TEST_CASE("scriptOpResolve turns length tokens into pixels for the size it is given") {
  Handle s{kScript};
  double out[16];
  const int n = stencil_cli_scriptOpResolve(s.h, 1, 200, 100, 37.795, 37.795, out, 16);
  REQUIRE(n == 4);
  CHECK(out[0] == doctest::Approx(20));
  CHECK(out[2] == doctest::Approx(160));
  CHECK(out[3] == doctest::Approx(80));

  // The same crop against a different image resolves differently — nothing is cached.
  const int m = stencil_cli_scriptOpResolve(s.h, 1, 400, 200, 37.795, 37.795, out, 16);
  REQUIRE(m == 4);
  CHECK(out[2] == doctest::Approx(320));

  CHECK(stencil_cli_scriptOpResolve(s.h, 2, 200, 100, 37.795, 37.795, out, 2) == -2);
  CHECK(stencil_cli_scriptOpResolve(s.h, 99, 200, 100, 37.795, 37.795, out, 16) == -1);
  CHECK(stencil_cli_scriptOpResolve(4242, 0, 200, 100, 37.795, 37.795, out, 16) == -1);
}

TEST_CASE("a diagnostic crosses with its severity, span and stable code") {
  const std::string bad = "@source a.png:\n  @crp 10%\n";
  Handle s{bad};
  REQUIRE(stencil_cli_scriptErrorCount(s.h) == 1);
  REQUIRE(stencil_cli_scriptDiagCount(s.h) == 1);

  int sev = -1, line = -1, col = -1, len = -1;
  const char* code = nullptr;
  const char* msg = stencil_cli_scriptDiagAt(s.h, 0, &sev, &line, &col, &len, &code);
  REQUIRE(msg != nullptr);
  REQUIRE(code != nullptr);
  CHECK(sev == 0);
  CHECK(line == 2);
  CHECK(col == 3);
  CHECK(len == 4);
  CHECK(std::strcmp(code, "E_UNKNOWN_DIRECTIVE") == 0);
  CHECK(std::string(msg).find("@crop") != std::string::npos);
  CHECK(stencil_cli_scriptDiagAt(s.h, 9, nullptr, nullptr, nullptr, nullptr, nullptr) == nullptr);
}

TEST_CASE("a template-body diagnostic crosses with its call site, under both spellings") {
  const std::string src = "@stencil bad:\n  @line (0,0)\n\n@source a.png:\n  @crp\n"
                          "  @use stencil bad\n";
  Handle s{src};
  REQUIRE(stencil_cli_scriptDiagCount(s.h) == 2);
  int line = -1, col = -1, len = -1;
  CHECK(stencil_cli_scriptDiagRelated(s.h, 0, &line, &col, &len) == 1);
  CHECK(line == 6);
  CHECK(col == 3);
  CHECK(len == 4);
  line = col = len = -1;
  CHECK(stencil_cli_scriptDiagRelated(s.h, 1, &line, &col, &len) == 0);  // @crp: written here
  CHECK(line == -1);
  CHECK(stencil_cli_scriptDiagRelated(s.h, 2, nullptr, nullptr, nullptr) == -1);
  CHECK(stencil_cli_scriptDiagRelated(4242, 0, nullptr, nullptr, nullptr) == -1);

  const int w = stencil_scriptParse(src.data(), static_cast<int>(src.size()));
  int wl = -1, wc = -1, wn = -1;
  CHECK(stencil_scriptDiagRelated(w, 0, &wl, &wc, &wn) == 1);
  CHECK((wl == 6 && wc == 3 && wn == 4));
  CHECK(stencil_scriptDiagRelated(w, 1, nullptr, nullptr, nullptr) == 0);
  stencil_scriptDestroy(w);
}

TEST_CASE("handle-owned strings stay valid for the life of the handle") {
  const int h = stencil_cli_scriptParse(kScript, static_cast<int>(std::strlen(kScript)));
  const char* dump = stencil_cli_scriptDump(h);
  const char* target = stencil_cli_scriptOpStr(h, 3, 0);
  REQUIRE(dump != nullptr);
  REQUIRE(target != nullptr);
  const std::string dumpCopy = dump;

  // Parsing another script must not disturb the first handle's memory.
  const int other = stencil_cli_scriptParse("@filter bw\n", 11);
  CHECK(std::string(stencil_cli_scriptDump(h)) == dumpCopy);
  CHECK(std::strcmp(stencil_cli_scriptOpStr(h, 3, 0), "out.png") == 0);
  stencil_cli_scriptDestroy(other);
  CHECK(std::string(stencil_cli_scriptDump(h)) == dumpCopy);

  stencil_cli_scriptDestroy(h);
  CHECK(stencil_cli_scriptDump(h) == nullptr);
}

TEST_CASE("the token stream carries spans an editor can colour") {
  Handle s{kScript};
  const int n = stencil_cli_scriptTokenCount(s.h);
  REQUIRE(n > 0);
  int directives = 0;
  for (int i = 0; i < n; ++i) {
    int kind = -1, line = -1, col = -1, len = -1;
    REQUIRE(stencil_cli_scriptTokenAt(s.h, i, &kind, &line, &col, &len) == 1);
    CHECK(line >= 1);
    CHECK(col >= 1);
    CHECK(len >= 0);
    if (kind == 1) ++directives;  // TokenKind::DIRECTIVE
  }
  CHECK(directives == 4);
}

TEST_CASE("scriptTokens reads the same stream in one call, truncated at cap") {
  Handle s{kScript};
  const int n = stencil_cli_scriptTokenCount(s.h);
  std::vector<int> bulk(static_cast<std::size_t>(4 * n) + 4, -7);
  REQUIRE(stencil_cli_scriptTokens(s.h, bulk.data(), n + 1) == n);
  for (int i = 0; i < n; ++i) {
    int at[4] = {-1, -1, -1, -1};
    REQUIRE(stencil_cli_scriptTokenAt(s.h, i, &at[0], &at[1], &at[2], &at[3]) == 1);
    for (int k = 0; k < 4; ++k) CHECK(bulk[static_cast<std::size_t>(4 * i + k)] == at[k]);
  }
  CHECK(bulk[static_cast<std::size_t>(4 * n)] == -7);
  std::vector<int> two(12, -7);
  CHECK(stencil_cli_scriptTokens(s.h, two.data(), 2) == 2);
  CHECK(two[8] == -7);
  CHECK(stencil_cli_scriptTokens(s.h, two.data(), -3) == 0);
  CHECK(stencil_cli_scriptTokens(s.h, nullptr, 5) == 0);
  CHECK(stencil_cli_scriptTokens(4242, two.data(), 2) == -1);
}

TEST_CASE("script ABI: the handle table and the dump memo survive concurrent callers") {
  const int shared = stencil_cli_scriptParse(kScript, static_cast<int>(std::strlen(kScript)));
  std::vector<std::thread> workers;
  std::vector<const char*> dumps(4, nullptr);
  std::vector<int> ok(4, 0);
  for (int t = 0; t < 4; ++t)
    workers.emplace_back([&, t] {
      dumps[static_cast<std::size_t>(t)] = stencil_cli_scriptDump(shared);
      for (int i = 0; i < 50; ++i) {
        const std::string src = "@source a.png:\n  @crop " + std::to_string(1 + i) +
                                "%\n  @rect (10,10) (100,80)\n  @save out.png\n";
        const int h = stencil_cli_scriptParse(src.data(), static_cast<int>(src.size()));
        const bool good = stencil_cli_scriptErrorCount(h) == 0 && stencil_cli_scriptOpCount(h) == 4 &&
                          stencil_cli_scriptDump(h) != nullptr;
        ok[static_cast<std::size_t>(t)] += good ? 1 : 0;
        stencil_cli_scriptDestroy(h);
      }
    });
  for (std::thread& w : workers) w.join();
  for (int n : ok) CHECK(n == 50);
  REQUIRE(dumps[0] != nullptr);
  for (const char* d : dumps) CHECK(d == dumps[0]);
  stencil_cli_scriptDestroy(shared);
}
