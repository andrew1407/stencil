#include "doctest.h"
#include "jsonReader.hpp"
#include "pageMetrics.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>

using namespace stencil::core;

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
}  // namespace

TEST_CASE("PAGE_FIT names in constants.json resolve in table order, both ways") {
  const json::ReadResult r = json::readJson(constantsJson());
  REQUIRE(r.status == json::ReadStatus::OK);
  const json::Value* fit = r.value.get("PAGE_FIT");
  REQUIRE(fit);
  const json::Value* modes = fit->get("modes");
  const json::Value* anchors = fit->get("anchors");
  REQUIRE((modes && anchors));
  REQUIRE(modes->keys.size() == 5);
  REQUIRE(anchors->keys.size() == 9);
  for (std::size_t i = 0; i < modes->keys.size(); ++i)
    CHECK_MESSAGE(static_cast<std::size_t>(pageFitFromName(modes->keys[i])) == i, modes->keys[i]);
  const PageSize unit{1.0, 1.0};
  for (std::size_t i = 0; i < anchors->keys.size(); ++i) {
    const std::string& name = anchors->keys[i];
    CHECK_MESSAGE(static_cast<std::size_t>(pageAnchorFromName(name)) == i, name);
    // A 1x1 page over a 1x2 image: half the width is left over, so ox is that share of 0.5.
    const PageMap m = pageMapping(unit, 1, 2, PageFit::PLACE_PORTRAIT, pageAnchorFromName(name));
    CHECK_MESSAGE(m.ox == doctest::Approx(0.5 * anchors->items[i].items[0].number), name);
  }
  CHECK(fit->get("default")->text == "crop");
  CHECK(fit->get("defaultAnchor")->text == "center");
  CHECK(pageFitFromName("nope") == PageFit::CROP);
  CHECK(pageFitFromName("PLACEportrait") == PageFit::PLACE_PORTRAIT);
  CHECK(pageAnchorFromName("bottomleft") == PageAnchor::BOTTOM_LEFT);
  CHECK(pageAnchorFromName("") == PageAnchor::CENTER);
}

TEST_CASE("crop keeps today's orientation rule; fit and place force it") {
  const PageSize land = pageDimensions("A3", 200, 100, 0, 0);
  CHECK(land.width == doctest::Approx(42.0));
  CHECK(pageDimensions("A3", 200, 100, 0, 0, PageFit::FIT_PORTRAIT).width == doctest::Approx(29.7));
  CHECK(pageDimensions("A3", 100, 200, 0, 0, PageFit::PLACE_LANDSCAPE).width == doctest::Approx(42.0));
  CHECK(pageDimensions("custom", 200, 100, 30, 10).width == doctest::Approx(30.0));
  CHECK(pageDimensions("custom", 200, 100, 30, 10, PageFit::FIT_PORTRAIT).width == doctest::Approx(10.0));
}

TEST_CASE("crop and fit stretch each axis; place keeps the aspect at its anchor") {
  const PageSize a3{29.7, 42.0};
  const PageMap fit = pageMapping(a3, 120, 141, PageFit::FIT_PORTRAIT, PageAnchor::CENTER);
  CHECK(fit.sx * 120 == doctest::Approx(29.7));
  CHECK(fit.sy * 141 == doctest::Approx(42.0));
  CHECK(fit.ox == 0.0);
  // A square on A3 portrait: full width, centred by height.
  const PageMap c = pageMapping(a3, 100, 100, PageFit::PLACE_PORTRAIT, PageAnchor::CENTER);
  CHECK(c.sx == doctest::Approx(0.297));
  CHECK(c.sy == doctest::Approx(0.297));
  CHECK(c.ox == doctest::Approx(0.0));
  CHECK(c.oy == doctest::Approx((42.0 - 29.7) / 2));
  const PageMap bl = pageMapping(a3, 100, 100, PageFit::PLACE_PORTRAIT, PageAnchor::BOTTOM_LEFT);
  CHECK(bl.oy == doctest::Approx(42.0 - 29.7));
  const PageMap tr = pageMapping(a3, 100, 100, PageFit::PLACE_PORTRAIT, PageAnchor::TOP_RIGHT);
  CHECK(tr.oy == 0.0);
  // A tall strip fits by height and sits right.
  const PageMap rc = pageMapping(a3, 10, 100, PageFit::PLACE_PORTRAIT, PageAnchor::RIGHT_CENTER);
  CHECK(rc.sy * 100 == doctest::Approx(42.0));
  CHECK(rc.ox + rc.sx * 10 == doctest::Approx(29.7));
  const PageMap none = pageMapping(a3, 0, 10, PageFit::CROP, PageAnchor::CENTER);
  CHECK(none.sx == 0.0);
}
