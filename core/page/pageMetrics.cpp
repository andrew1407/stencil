#include "pageMetrics.hpp"

#include <algorithm>
#include <array>
#include <string_view>

namespace stencil::core {

  namespace {
    // ISO 216 A/B + ISO 269 C, portrait cm, in the order every selector uses. Mirrors
    // PAGE_SIZES in common/config/constants.json (drift-tested by cli/tests).
    struct NamedSize {
      const char* name;
      PageSize size;
    };
    constexpr NamedSize PAGE_SIZES[] = {
        {"A0", {84.1, 118.9}}, {"A1", {59.4, 84.1}}, {"A2", {42.0, 59.4}},
        {"A3", {29.7, 42.0}},  {"A4", {21.0, 29.7}}, {"A5", {14.8, 21.0}},
        {"A6", {10.5, 14.8}},  {"A7", {7.4, 10.5}},  {"A8", {5.2, 7.4}},
        {"A9", {3.7, 5.2}},    {"A10", {2.6, 3.7}},
        {"B0", {100.0, 141.4}}, {"B1", {70.7, 100.0}}, {"B2", {50.0, 70.7}},
        {"B3", {35.3, 50.0}},   {"B4", {25.0, 35.3}},  {"B5", {17.6, 25.0}},
        {"B6", {12.5, 17.6}},   {"B7", {8.8, 12.5}},   {"B8", {6.2, 8.8}},
        {"B9", {4.4, 6.2}},     {"B10", {3.1, 4.4}},
        {"C0", {91.7, 129.7}}, {"C1", {64.8, 91.7}}, {"C2", {45.8, 64.8}},
        {"C3", {32.4, 45.8}},  {"C4", {22.9, 32.4}}, {"C5", {16.2, 22.9}},
        {"C6", {11.4, 16.2}},  {"C7", {8.1, 11.4}},  {"C8", {5.7, 8.1}},
        {"C9", {4.0, 5.7}},    {"C10", {2.8, 4.0}},
    };

    // constants.json PAGE_FIT, indexed by PageFit / PageAnchor (core/tests/page/pageFit.test.cpp).
    constexpr std::array<std::string_view, 5> FIT_NAMES = {
        "crop", "fitPortrait", "fitLandscape", "placePortrait", "placeLandscape"};
    constexpr std::array<std::string_view, 9> ANCHOR_NAMES = {
        "center", "bottomLeft", "bottomRight", "topLeft", "topRight",
        "bottomCenter", "topCenter", "leftCenter", "rightCenter"};

    enum class Orientation { BY_IMAGE, PORTRAIT, LANDSCAPE };
    struct FitRule {
      Orientation orientation;
      bool keepsAspect;
    };
    constexpr std::array<FitRule, 5> FIT_RULES = {{
        {Orientation::BY_IMAGE, false}, {Orientation::PORTRAIT, false},
        {Orientation::LANDSCAPE, false}, {Orientation::PORTRAIT, true},
        {Orientation::LANDSCAPE, true},
    }};

    bool equalsIgnoreCase(std::string_view a, std::string_view b) {
      const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
      return a.size() == b.size() &&
             std::equal(a.begin(), a.end(), b.begin(), [&](char x, char y) { return lower(x) == lower(y); });
    }

    // Share of the leftover page before the image: 0 = flush left/top, 1 = flush right/bottom.
    struct AnchorShare {
      double x, y;
    };
    constexpr std::array<AnchorShare, 9> ANCHOR_SHARES = {{
        {0.5, 0.5}, {0.0, 1.0}, {1.0, 1.0}, {0.0, 0.0}, {1.0, 0.0},
        {0.5, 1.0}, {0.5, 0.0}, {0.0, 0.5}, {1.0, 0.5},
    }};
  }

  PageSize namedPageSize(const std::string& name) {
    for (const NamedSize& ns : PAGE_SIZES)
      if (name == ns.name) return ns.size;
    return {0.0, 0.0};
  }

  const char* pageFormatNames() {
    static const std::string names = [] {
      std::string s;
      for (const NamedSize& ns : PAGE_SIZES) {
        if (!s.empty()) s += ' ';
        s += ns.name;
      }
      return s;
    }();
    return names.c_str();
  }

  PageFit pageFitFromName(const std::string& name) {
    const auto hit = std::find_if(FIT_NAMES.begin(), FIT_NAMES.end(),
                                  [&](std::string_view n) { return equalsIgnoreCase(n, name); });
    return hit == FIT_NAMES.end() ? PageFit::CROP
                                  : static_cast<PageFit>(hit - FIT_NAMES.begin());
  }

  PageAnchor pageAnchorFromName(const std::string& name) {
    const auto hit = std::find_if(ANCHOR_NAMES.begin(), ANCHOR_NAMES.end(),
                                  [&](std::string_view n) { return equalsIgnoreCase(n, name); });
    return hit == ANCHOR_NAMES.end() ? PageAnchor::CENTER
                                     : static_cast<PageAnchor>(hit - ANCHOR_NAMES.begin());
  }

  PageSize pageDimensions(const std::string& name,
                          int canvasWidth, int canvasHeight,
                          double customWidth, double customHeight, PageFit fit) {
    const PageSize ps = name == "custom" ? PageSize{customWidth, customHeight}
                                         : namedPageSize(name);
    const double lo = std::min(ps.width, ps.height), hi = std::max(ps.width, ps.height);
    switch (FIT_RULES[static_cast<std::size_t>(fit)].orientation) {
      case Orientation::PORTRAIT: return {lo, hi};
      case Orientation::LANDSCAPE: return {hi, lo};
      case Orientation::BY_IMAGE: break;
    }
    if (name == "custom" || canvasWidth <= canvasHeight) return ps;
    return {ps.height, ps.width};
  }

  PageMap pageMapping(const PageSize& dims, int canvasWidth, int canvasHeight,
                      PageFit fit, PageAnchor anchor) {
    if (canvasWidth <= 0 || canvasHeight <= 0) return {};
    const double sx = dims.width / canvasWidth, sy = dims.height / canvasHeight;
    if (!FIT_RULES[static_cast<std::size_t>(fit)].keepsAspect) return {sx, sy, 0.0, 0.0};
    const AnchorShare& share = ANCHOR_SHARES[static_cast<std::size_t>(anchor)];
    const double s = std::min(sx, sy);
    return {s, s, (dims.width - canvasWidth * s) * share.x, (dims.height - canvasHeight * s) * share.y};
  }

  SizePx defaultBlankSizePx(const PageSize& page, double dpi) {
    const auto toPx = [dpi](double cm) {
      const int px = static_cast<int>(cm / 2.54 * dpi + 0.5);
      return px < 1 ? 1 : px;
    };
    return {toPx(page.width), toPx(page.height)};
  }

  Point pixelToPageRaw(double x, double y,
                       const PageSize& dims, int canvasWidth, int canvasHeight) {
    Point p;
    p.x = (canvasWidth  != 0) ? (dims.width  / canvasWidth)  * x : 0.0;
    p.y = (canvasHeight != 0) ? (dims.height / canvasHeight) * y : 0.0;
    return p;
  }

}
