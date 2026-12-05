#pragma once
// How an image point reads on its page, at the seam: the page size, the point under the fit and the
// formulas, the unit it shows in, and the tooltip rows the core builds from them. app/ reaches them here.
#include "pageMetrics.hpp"
#include "tooltipRows.hpp"

#include <functional>

namespace stencil::model {

  struct PageReadout {
    std::function<core::PageSize()> page;
    std::function<core::Point(double imageX, double imageY)> at;
    std::function<core::UnitFormat()> unit;
  };

}  // namespace stencil::model
