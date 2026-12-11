#pragma once
// How an image point reads on its page, at the seam: the page size, the point under the fit and the
// formulas, the unit it shows in, and the tooltip rows the core builds from them. app/ reaches them here.
#include "pageMetrics.hpp"
#include "tooltipRows.hpp"

#include <QString>
#include <functional>

namespace stencil::model {

  // A page length in the shown unit, as the core's tooltip rows print it.
  inline QString lengthText(double cm, const core::UnitFormat& unit) {
    return QString::fromStdString(core::fixedLength(cm * unit.factor));
  }

  struct PageReadout {
    std::function<core::PageSize()> page;
    std::function<core::Point(double imageX, double imageY)> at;
    std::function<core::UnitFormat()> unit;
  };

}  // namespace stencil::model
