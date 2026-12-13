#include "cropSpec.hpp"

#include "lengthTokens.hpp"
#include "text.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace stencil::core {

  namespace {
    using CropField = std::optional<std::string> CropSpec::*;

    constexpr std::array<Keyed<CropField>, 5> CROP_FIELDS = {{
        {"x1", &CropSpec::x1},
        {"x2", &CropSpec::x2},
        {"y1", &CropSpec::y1},
        {"y2", &CropSpec::y2},
        {"aspect", &CropSpec::aspect},
    }};
  }  // namespace

  CropSpec parseCropSpec(const std::string& spec) {
    CropSpec out;

    // '=' is its own atom, so "x1=90", "x1 = 90" and "x1= 90" all reduce to ["x1", "=", "90"].
    std::vector<std::string> atoms;
    std::string cur;
    auto flush = [&]() { if (!cur.empty()) { atoms.push_back(cur); cur.clear(); } };
    for (char c : spec) {
      if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == ',') {
        flush();
      } else if (c == '=') {
        flush();
        atoms.emplace_back("=");
      } else {
        cur.push_back(c);
      }
    }
    flush();

    auto assign = [&](const std::string& key, const std::string& val) -> bool {
      const CropField field = lookup(CROP_FIELDS, toLowerAscii(key), CropField{nullptr});
      if (field == nullptr) return false;
      out.*field = val;
      return true;
    };

    std::size_t i = 0;
    while (i < atoms.size()) {
      const std::string key = atoms[i++];
      if (i >= atoms.size() || atoms[i] != "=") { out.valid = false; break; }
      ++i;  // consume '='
      if (i >= atoms.size() || atoms[i] == "=") { out.valid = false; break; }
      const std::string val = atoms[i++];
      if (!assign(key, val)) { out.valid = false; break; }
    }
    return out;
  }

  namespace {
    // "W:H" with positive integers -> W/H; 0.0 for anything else (zero, sign, junk).
    double parseAspectRatio(const std::string& s) {
      const std::size_t colon = s.find(':');
      if (colon == 0 || colon == std::string::npos || colon + 1 >= s.size()) return 0.0;
      const std::string parts[2] = {s.substr(0, colon), s.substr(colon + 1)};
      double vals[2] = {0.0, 0.0};
      for (int i = 0; i < 2; ++i) {
        for (char c : parts[i]) {
          if (c < '0' || c > '9') return 0.0;
          vals[i] = vals[i] * 10.0 + (c - '0');
        }
        if (vals[i] <= 0.0) return 0.0;
      }
      return vals[0] / vals[1];
    }
  }  // namespace

  std::optional<CropRect> resolveCropRect(const CropSpec& spec,
                                          const CropResolveParams& p, bool landscape) {
    bool ok = true;
    auto edge = [&](const std::optional<std::string>& tok, double cur,
                    double lengthPx, double pxPerCm) -> double {
      if (!tok) return cur;
      const auto r = resolveAxisPx(*tok, lengthPx, pxPerCm, cur);
      // Outside [0, length] is refused, never mirrored (cropApi.js's twin check).
      if (!r || *r < -CROP_EDGE_SLACK_PX || *r > lengthPx + CROP_EDGE_SLACK_PX) {
        ok = false;
        return cur;
      }
      return *r;
    };

    // The browser defaults an edge to the current crop; headless, that is the full image.
    double x1 = edge(spec.x1, 0.0, p.imageW, p.pxPerCmX);
    double x2 = edge(spec.x2, p.imageW, p.imageW, p.pxPerCmX);
    double y1 = edge(spec.y1, 0.0, p.imageH, p.pxPerCmY);
    double y2 = edge(spec.y2, p.imageH, p.imageH, p.pxPerCmY);
    if (!ok) return std::nullopt;

    const bool xGiven = spec.x1.has_value() || spec.x2.has_value();
    const bool yGiven = spec.y1.has_value() || spec.y2.has_value();
    if (xGiven != yGiven) {
      double aspect = cropAspect(p.pageWidth, p.pageHeight, landscape);  // width / height
      if (aspect <= 0.0) aspect = 1.0;
      if (xGiven) {            // have a width -> derive the height
        y1 = 0.0;
        y2 = std::abs(x2 - x1) / aspect;
      } else {                 // have a height -> derive the width
        x1 = 0.0;
        x2 = std::abs(y2 - y1) * aspect;
      }
    }

    CropRect rect;
    rect.x = std::min(x1, x2);
    rect.y = std::min(y1, y2);
    rect.width = std::abs(x2 - x1);
    rect.height = std::abs(y2 - y1);

    // Shrink ONE dimension about the centre — never grow, so the rect stays put.
    if (spec.aspect) {
      const double ratio = parseAspectRatio(*spec.aspect);  // width / height
      if (!std::isfinite(ratio) || ratio <= 0.0) return std::nullopt;
      double w = rect.width;
      double h = rect.height;
      if (h * ratio <= w) w = h * ratio;   // too wide  -> shrink the width
      else h = w / ratio;                  // too tall  -> shrink the height
      // Degenerate results keep at least 1px, but never grow past the resolved rect.
      w = std::min(rect.width, std::max(w, 1.0));
      h = std::min(rect.height, std::max(h, 1.0));
      rect.x += (rect.width - w) / 2.0;
      rect.y += (rect.height - h) / 2.0;
      rect.width = w;
      rect.height = h;
    }
    return rect;
  }

}  // namespace stencil::core
