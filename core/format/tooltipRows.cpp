#include "tooltipRows.hpp"
#include <cmath>
#include <sstream>

namespace stencil::core {

  namespace {
    // Matches Math.round.
    std::string pxPair(double x, double y) {
      std::ostringstream os;
      os << static_cast<long long>(std::llround(x)) << ", "
         << static_cast<long long>(std::llround(y));
      return os.str();
    }
    // `factor` scales cm into the display unit.
    std::string lenPair(double x, double y, double factor) {
      return fixedLength(x * factor) + ", " + fixedLength(y * factor);
    }
  }  // namespace

  std::string fixedLength(double value) {
    std::ostringstream os;
    os.setf(std::ios::fixed);
    os.precision(2);
    os << value;
    std::string text = os.str();
    return text == "-0.00" ? "0.00" : text;
  }

  std::vector<std::pair<std::string, std::string>> buildTooltipRows(
      const Point& pixel, const Point& page, const PageSize& dims,
      const TooltipRowFlags& flags, const UnitFormat& unit) {
    std::vector<std::pair<std::string, std::string>> rows;
    if (flags.showScreen)
      rows.emplace_back("Pixel", pxPair(pixel.x, pixel.y));
    if (flags.showPage)
      rows.emplace_back("Page (" + unit.label + ")",
                        lenPair(page.x, page.y, unit.factor));
    if (flags.showCoords)  // tailX = ps.width - pageX, tailY = ps.height - pageY
      rows.emplace_back("To edge (" + unit.label + ")",
                        lenPair(dims.width - page.x, dims.height - page.y,
                                unit.factor));
    return rows;
  }

}
