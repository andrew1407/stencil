#include "doctest.h"
#include "jsonReader.hpp"
#include "nameFold.hpp"
#include "ProjectsStore.hpp"
#include "../repoFiles.hpp"

using namespace stencil::core;

// The duplicate-name fold against the browser's own: every name in common/fixtures/text/nameFold.json
// with the String(name).trim().toLowerCase() Node gave it (browser/tests/core/project/meta/nameFold.test.js
// re-derives each on the browser's runtime).

TEST_CASE("foldName equals the browser's trim().toLowerCase() on every corpus name") {
  const json::ReadResult r = json::readJson(repoFiles::read(repoFiles::root() / "common" / "fixtures" / "text" / "nameFold.json"));
  REQUIRE(r.status == json::ReadStatus::OK);
  const json::Value* cases = r.value.get("cases");
  REQUIRE(cases);
  CHECK(cases->items.size() >= 30);
  for (const json::Value& c : cases->items) {
    const json::Value* name = c.get("name");
    const json::Value* fold = c.get("fold");
    REQUIRE((name && fold));
    const std::string got = foldName(name->text);
    if (got == fold->text) continue;
    std::size_t at = 0;
    while (at < got.size() && at < fold->text.size() && got[at] == fold->text[at]) ++at;
    FAIL_CHECK("fold differs at byte " << at << " of the case starting \"" << name->text.substr(0, 40) << "\"");
  }
}

TEST_CASE("bytes that are no UTF-8 pass through, and two different ones never fold equal") {
  CHECK(foldName("A\xFF" "B") == "a\xFF" "b");
  CHECK(foldName("\xC3") == "\xC3");
  CHECK(foldName("\xED\xA0\x80") == "\xED\xA0\x80");   // a UTF-8 surrogate is no code point
  CHECK(foldName("\xFE") != foldName("\xFF"));
  CHECK(trimName("\xC2\xA0 x \xE3\x80\x80") == "x");
}

TEST_CASE("nameExists folds as the browser does: Unicode case, JS trim, the final sigma") {
  ProjectsStore s;
  ProjectMeta a;
  a.id = "a";
  a.name = "\xCE\x9F\xCE\x94\xCE\x9F\xCE\xA3";   // ΟΔΟΣ
  ProjectMeta b;
  b.id = "b";
  b.name = "\xC3\x9C" "ber";   // Über
  s.load({a, b});
  CHECK(s.nameExists("\xCE\xBF\xCE\xB4\xCE\xBF\xCF\x82"));     // οδος (final sigma)
  CHECK_FALSE(s.nameExists("\xCE\xBF\xCE\xB4\xCE\xBF\xCF\x83"));  // οδοσ (medial sigma) is another name
  CHECK(s.nameExists("\xC2\xA0\xC3\xBC" "BER\xE3\x80\x80"));        // NBSP üBER ideographic space
  CHECK_FALSE(s.nameExists("\xC3\xBC" "ber", "b"));
  CHECK_FALSE(s.validateName("\xC2\xA0\xC2\xA0").ok);               // only spaces JS trim strips
}
