#include "rounded.hpp"

#include <algorithm>
#include <cmath>

namespace stencil::support {

  std::vector<float> roundedShadowAlpha(int w, int h, double width, double height, double radius, double inset, double sigma) {
    const double root2 = std::sqrt(2.0), norm = 1 / (sigma * std::sqrt(2 * 3.14159265358979323846));
    const auto phi = [&](double t) { return 0.5 * std::erfc(-t / (sigma * root2)); };
    const double r = std::min(radius, std::min(width, height) / 2);
    std::vector<double> across(static_cast<size_t>(w)), xs(static_cast<size_t>(w)), ys(static_cast<size_t>(h)), sum(static_cast<size_t>(w) * static_cast<size_t>(h));
    for (int i = 0; i < w; ++i) xs[size_t(i)] = i + 0.5 - inset;
    for (int j = 0; j < h; ++j) ys[size_t(j)] = j + 0.5 - inset;
    // The straight band between the corners: a full-width span for every row from r to height - r.
    for (int i = 0; i < w; ++i) across[size_t(i)] = phi(width - xs[size_t(i)]) - phi(-xs[size_t(i)]);
    for (int j = 0; j < h; ++j) {
      const double down = phi(ys[size_t(j)] - r) - phi(ys[size_t(j)] - (height - r));
      for (int i = 0; i < w; ++i) sum[size_t(j) * size_t(w) + size_t(i)] = across[size_t(i)] * down;
    }
    // The corner rows v ∈ [0, r] and their mirror below, each the span r - √(r² - (r - v)²) to width minus that.
    const int n = 2 * std::max(8, int(std::ceil(r * 4)));
    const double step = r / n, reach = 6 * sigma;
    for (int k = 0; k <= n && r > 0; ++k) {
      const double v = k * step, cut = r - std::sqrt(std::max(0.0, r * r - (r - v) * (r - v)));
      const double weight = (k == 0 || k == n ? 1 : k % 2 ? 4 : 2) * step / 3;
      for (int i = 0; i < w; ++i) across[size_t(i)] = phi(width - cut - xs[size_t(i)]) - phi(cut - xs[size_t(i)]);
      for (const double row : {v, height - v}) {
        const int from = std::max(0, int(std::floor(row + inset - reach))), to = std::min(h - 1, int(std::ceil(row + inset + reach)));
        for (int j = from; j <= to; ++j) {
          const double d = ys[size_t(j)] - row, g = weight * norm * std::exp(-d * d / (2 * sigma * sigma));
          double* line = &sum[size_t(j) * size_t(w)];
          for (int i = 0; i < w; ++i) line[i] += g * across[size_t(i)];
        }
      }
    }
    return std::vector<float>(sum.begin(), sum.end());
  }

}  // namespace stencil::support
