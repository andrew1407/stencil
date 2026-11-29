#pragma once
#include "models.hpp"
#include <string>

// Pixel <-> page (cm) conversion. Port of getPageDimensions / pixelToPageCoords
// from browser/js/core/drawingApp.js plus the PAGE_SIZES table from
// common/config/constants.json. Pure: formula transforms (see formulaParser)
// are composed by the caller, exactly as the browser app does.
namespace stencil::core {

  struct PageSize {
    double width = 0.0;   // cm
    double height = 0.0;  // cm
  };

  struct SizePx {
    int width = 0;
    int height = 0;
  };

  // "A0".."C10", case-sensitive; {0,0} for an unknown name.
  PageSize namedPageSize(const std::string& name);

  // Space-separated, in series order, excluding "custom". Static storage.
  const char* pageFormatNames();

  // How the image sits on the page (constants.json PAGE_FIT): CROP stretches each axis onto
  // the page oriented to the image; FIT_* stretch onto a forced orientation; PLACE_* keep the
  // aspect, fit inside the forced page and sit at a PageAnchor.
  enum class PageFit { CROP, FIT_PORTRAIT, FIT_LANDSCAPE, PLACE_PORTRAIT, PLACE_LANDSCAPE };
  enum class PageAnchor { CENTER, BOTTOM_LEFT, BOTTOM_RIGHT, TOP_LEFT, TOP_RIGHT,
                          BOTTOM_CENTER, TOP_CENTER, LEFT_CENTER, RIGHT_CENTER };

  // The PAGE_FIT names ("crop", "fitPortrait", …, "center", "bottomLeft", …) in any case; an
  // unknown name is CROP / CENTER.
  PageFit pageFitFromName(const std::string& name);
  PageAnchor pageAnchorFromName(const std::string& name);

  // page = (ox + sx * px, oy + sy * py) in cm, origin at the page's top-left.
  struct PageMap {
    double sx = 0.0, sy = 0.0, ox = 0.0, oy = 0.0;
  };

  // CROP swaps to landscape when the image is wider than tall and passes "custom" through;
  // the other modes orient the page (custom included) as they name it.
  PageSize pageDimensions(const std::string& name,
                          int canvasWidth, int canvasHeight,
                          double customWidth, double customHeight,
                          PageFit fit = PageFit::CROP);

  // {0,0,0,0} for an empty canvas.
  PageMap pageMapping(const PageSize& dims, int canvasWidth, int canvasHeight,
                      PageFit fit, PageAnchor anchor);

  // Before any f(x,y) formula transform.
  Point pixelToPageRaw(double x, double y,
                       const PageSize& dims, int canvasWidth, int canvasHeight);

  // Page (cm) at `dpi` (CSS 96), at least 1px per side. Port of defaultBlankSizePx
  // in browser/js/core/layout.js.
  SizePx defaultBlankSizePx(const PageSize& page, double dpi = 96.0);

}
