#include "doctest.h"

#include "jsonReader.hpp"
#include "scriptProgram.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

// @fit's word lists against constants.json PAGE_FIT. Mirrors browser/tests/core/script/scriptLower.test.js.
using namespace stencil::core;
using namespace stencil::core::script;

namespace {
  std::string constantsJson() {
    std::filesystem::path dir = std::filesystem::current_path();
    for (int i = 0; i < 16 && !std::filesystem::exists(dir / "CLAUDE.md") && dir.has_parent_path(); ++i)
      dir = dir.parent_path();
    std::ifstream in(dir / "common" / "config" / "constants.json", std::ios::binary);
    std::stringstream buf;
    buf << in.rdbuf();
    return buf.str();
  }

  std::string lowered(const std::string& mode, const std::string& anchor) {
    const std::string src = "@fit " + mode + " " + anchor + "\n";
    const ScriptProgram p = ScriptProgram::parse(src.data(), static_cast<int>(src.size()));
    if (!p.getDiagnostics().empty() || p.getOps().size() != 1) return "?";
    return p.getOps()[0].strs[0] + "|" + p.getOps()[0].strs[1];
  }
}  // namespace

TEST_CASE("@fit takes every PAGE_FIT mode and anchor, and nothing else") {
  const json::ReadResult r = json::readJson(constantsJson());
  REQUIRE(r.status == json::ReadStatus::OK);
  const json::Value* fit = r.value.get("PAGE_FIT");
  REQUIRE(fit);
  const json::Value* modes = fit->get("modes");
  const json::Value* anchors = fit->get("anchors");
  REQUIRE((modes && anchors));
  for (const std::string& m : modes->keys)
    for (const std::string& a : anchors->keys) CHECK(lowered(m, a) == m + "|" + a);
  CHECK(modes->keys.size() == 5);
  CHECK(anchors->keys.size() == 9);
  CHECK(lowered("stretch", "") == "?");
}
