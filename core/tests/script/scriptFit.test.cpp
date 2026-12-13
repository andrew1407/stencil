#include "doctest.h"

#include "jsonReader.hpp"
#include "scriptProgram.hpp"
#include "../repoFiles.hpp"

#include <string>

// @fit's word lists against constants.json PAGE_FIT. Mirrors browser/tests/core/script/scriptLower.test.js.
using namespace stencil::core;
using namespace stencil::core::script;

namespace {
  // A PAGE_FIT key as a script writes it: "placeLandscape" -> "place-landscape".
  std::string kebab(const std::string& camel) {
    std::string out;
    for (const char c : camel) {
      if (c >= 'A' && c <= 'Z') {
        out.push_back('-');
        out.push_back(static_cast<char>(c - 'A' + 'a'));
      } else {
        out.push_back(c);
      }
    }
    return out;
  }

  std::string lowered(const std::string& mode, const std::string& anchor) {
    const std::string src = "@fit " + mode + " " + anchor + "\n";
    const ScriptProgram p = ScriptProgram::parse(src.data(), static_cast<int>(src.size()));
    if (!p.getDiagnostics().empty() || p.getOps().size() != 1) return "?";
    return p.getOps()[0].strs[0] + "|" + p.getOps()[0].strs[1];
  }
}  // namespace

TEST_CASE("@fit takes every PAGE_FIT mode and anchor written kebab, and nothing else") {
  const json::ReadResult r = json::readJson(repoFiles::constantsJson());
  REQUIRE(r.status == json::ReadStatus::OK);
  const json::Value* fit = r.value.get("PAGE_FIT");
  REQUIRE(fit);
  const json::Value* modes = fit->get("modes");
  const json::Value* anchors = fit->get("anchors");
  REQUIRE((modes && anchors));
  for (const std::string& m : modes->keys)
    for (const std::string& a : anchors->keys) {
      CHECK(lowered(kebab(m), kebab(a)) == m + "|" + a);
      if (m != kebab(m) || a != kebab(a)) CHECK(lowered(m, a) == "?");   // the camel key is refused
    }
  CHECK(modes->keys.size() == 5);
  CHECK(anchors->keys.size() == 9);
  CHECK(lowered("stretch", "") == "?");
}
