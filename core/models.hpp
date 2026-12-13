#pragma once
#include <array>
#include <string>
#include <string_view>
#include <vector>

// Shared data models. Mirrors the plain line objects of browser/js/core/drawingApp.js.
namespace stencil::core {

  // constants.json PAGE_FIT words, in its order: page/ indexes PageFit / PageAnchor by them and
  // script/ checks @fit against them (core/tests/page/pageFit.test.cpp, tests/script/scriptFit.test.cpp).
  constexpr std::array<std::string_view, 5> PAGE_FIT_MODES = {
      "crop", "fitPortrait", "fitLandscape", "placePortrait", "placeLandscape"};
  constexpr std::array<std::string_view, 9> PAGE_FIT_ANCHORS = {
      "center", "bottomLeft", "bottomRight", "topLeft", "topRight",
      "bottomCenter", "topCenter", "leftCenter", "rightCenter"};

  // Image-pixel space.
  struct Point {
    double x = 0.0;
    double y = 0.0;
  };

  struct Line {
    std::vector<Point> points;
    std::string color = "#FFFF00";
    double thickness = 2.0;
    double pointSize = 4.0;
    std::string style = "solid";        // solid | dashed | dotted
    bool locked = false;                // closed polygon (area) when true
    std::string fillColor = "transparent";
    // EMPTY MEANS INHERIT `color` (layouts written before the field existed carry
    // none). Read it through pointColorOr(), never directly.
    std::string pointColor = "";
    std::string name = "";              // the user's label for the line; empty = unnamed
    bool hidden = false;                // kept, but neither drawn nor hit
  };

  inline const std::string& pointColorOr(const Line& line) {
    return line.pointColor.empty() ? line.color : line.pointColor;
  }

  typedef std::vector<Line> Lines;

}
