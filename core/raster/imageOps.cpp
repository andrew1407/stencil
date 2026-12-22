#include "imageOps.hpp"

#include "rgba.hpp"  // rgbaOffset, copyPixel

#include <algorithm>
#include <cmath>
#include <cstring>  // memcpy / memset

namespace stencil::core {

  namespace { constexpr int ROTATE_TILE = 32; }  // 32x32 RGBA8 = 4 KB/side, both stay hot

  int normalizeQuarters(int quarters) {
    return ((quarters % 4) + 4) % 4;
  }

  void rotatedDims(int w, int h, int quarters, int& outW, int& outH) {
    if (normalizeQuarters(quarters) % 2 == 0) { outW = w; outH = h; }
    else { outW = h; outH = w; }
  }

  void cropImageRows(const std::uint8_t* src, int srcW, int srcH, int rx, int ry,
                     int rw, int rh, std::uint8_t* dst, int dy0, int dy1) {
    if (src == nullptr || dst == nullptr || rw <= 0 || rh <= 0) return;
    dy0 = std::max(0, dy0);
    dy1 = std::min(rh, dy1);
    // Destination columns inside the source (64-bit: a far rect can't overflow).
    const long long lo = std::max(0LL, -static_cast<long long>(rx));
    const long long hi = std::min(static_cast<long long>(rw),
                                  static_cast<long long>(srcW) - rx);
    const int x0 = static_cast<int>(std::min<long long>(lo, rw));
    const int x1 = static_cast<int>(std::max<long long>(hi, 0));
    const std::size_t rowBytes = static_cast<std::size_t>(rw) * RGBA_BYTES;
    for (int dy = dy0; dy < dy1; ++dy) {
      const long long sy = static_cast<long long>(ry) + dy;  // 64-bit, as the columns are
      std::uint8_t* o = dst + rgbaOffset(0, dy, rw);
      if (sy < 0 || sy >= srcH || x1 <= x0) {  // no source pixels on this row
        std::memset(o, 0, rowBytes);
        continue;
      }
      if (x0 > 0) std::memset(o, 0, static_cast<std::size_t>(x0) * RGBA_BYTES);
      std::memcpy(o + static_cast<std::size_t>(x0) * RGBA_BYTES,
                  src + rgbaOffset(rx + x0, static_cast<int>(sy), srcW),
                  static_cast<std::size_t>(x1 - x0) * RGBA_BYTES);
      if (x1 < rw) std::memset(o + static_cast<std::size_t>(x1) * RGBA_BYTES, 0,
                               static_cast<std::size_t>(rw - x1) * RGBA_BYTES);
    }
  }

  void cropImageRGBA(const std::uint8_t* src, int srcW, int srcH,
                     int rx, int ry, int rw, int rh, std::uint8_t* dst) {
    cropImageRows(src, srcW, srcH, rx, ry, rw, rh, dst, 0, rh);
  }

  void rotateImageRows(const std::uint8_t* src, int w, int h, int quarters,
                       std::uint8_t* dst, int oy0, int oy1) {
    if (src == nullptr || dst == nullptr || w <= 0 || h <= 0) return;
    const int q = normalizeQuarters(quarters);
    int outW = w, outH = h;
    rotatedDims(w, h, q, outW, outH);
    oy0 = std::max(0, oy0);
    oy1 = std::min(outH, oy1);
    if (q == 0) {  // identity: whole rows are contiguous on both sides
      for (int oy = oy0; oy < oy1; ++oy)
        std::memcpy(dst + rgbaOffset(0, oy, outW), src + rgbaOffset(0, oy, w),
                    static_cast<std::size_t>(w) * RGBA_BYTES);
      return;
    }
    if (q == 2) {  // 180°: source row reversed
      for (int oy = oy0; oy < oy1; ++oy) {
        std::uint8_t* o = dst + rgbaOffset(0, oy, outW);
        const std::uint8_t* s = src + rgbaOffset(w - 1, h - 1 - oy, w);
        for (int ox = 0; ox < outW; ++ox, o += RGBA_BYTES, s -= RGBA_BYTES) copyPixel(o, s);
      }
      return;
    }
    // 90°/270°: a transpose — source-order writes would scatter a row apart, so tile.
    for (int oyb = oy0; oyb < oy1; oyb += ROTATE_TILE) {
      const int oyEnd = std::min(oyb + ROTATE_TILE, oy1);
      for (int oxb = 0; oxb < outW; oxb += ROTATE_TILE) {
        const int oxEnd = std::min(oxb + ROTATE_TILE, outW);
        for (int oy = oyb; oy < oyEnd; ++oy) {
          // dst(ox,oy) reads one src column, walking y with the destination x.
          const std::uint8_t* col = src + rgbaOffset(q == 1 ? oy : w - 1 - oy, 0, w);
          const std::size_t stride = static_cast<std::size_t>(w) * RGBA_BYTES;
          std::uint8_t* o = dst + rgbaOffset(oxb, oy, outW);
          for (int ox = oxb; ox < oxEnd; ++ox, o += RGBA_BYTES)
            copyPixel(o, col + static_cast<std::size_t>(q == 1 ? h - 1 - ox : ox) * stride);
        }
      }
    }
  }

  void rotateImageRGBA(const std::uint8_t* src, int w, int h, int quarters,
                       std::uint8_t* dst) {
    int outW = w, outH = h;
    rotatedDims(w, h, quarters, outW, outH);
    rotateImageRows(src, w, h, quarters, dst, 0, outH);
  }

  void mirrorImageRows(const std::uint8_t* src, int w, int h, std::uint8_t* dst, int y0, int y1) {
    if (src == nullptr || dst == nullptr || w <= 0 || h <= 0) return;
    y0 = std::max(0, y0);
    y1 = std::min(h, y1);
    for (int y = y0; y < y1; ++y) {
      std::uint8_t* o = dst + rgbaOffset(0, y, w);
      const std::uint8_t* s = src + rgbaOffset(w - 1, y, w);
      for (int x = 0; x < w; ++x, o += RGBA_BYTES, s -= RGBA_BYTES) copyPixel(o, s);
    }
  }

  void mirrorImageRGBA(const std::uint8_t* src, int w, int h, std::uint8_t* dst) {
    mirrorImageRows(src, w, h, dst, 0, h);
  }

  void fillRGBA(std::uint8_t* dst, std::size_t pixelCount, int r, int g, int b, int a) {
    for (std::size_t i = 0; i < pixelCount; ++i) {
      std::uint8_t* o = dst + i * RGBA_BYTES;
      o[0] = static_cast<std::uint8_t>(r);
      o[1] = static_cast<std::uint8_t>(g);
      o[2] = static_cast<std::uint8_t>(b);
      o[3] = static_cast<std::uint8_t>(a);
    }
  }

  namespace {
    // Alpha-weighted, so a transparent neighbour fades the edge instead of darkening it.
    void sample(const std::uint8_t* src, int w, int h, double sx, double sy, std::uint8_t* out) {
      if (!(sx > -1.0 && sx < w && sy > -1.0 && sy < h)) { std::memset(out, 0, 4); return; }  // also NaN
      const double fx0 = std::floor(sx), fy0 = std::floor(sy);
      const double fx = sx - fx0, fy = sy - fy0;
      const long long x0 = static_cast<long long>(fx0), y0 = static_cast<long long>(fy0);
      double acc[4] = {0, 0, 0, 0};
      for (int k = 0; k < 4; ++k) {
        const long long x = x0 + (k & 1), y = y0 + (k >> 1);
        if (x < 0 || y < 0 || x >= w || y >= h) continue;
        const double wt = ((k & 1) ? fx : 1.0 - fx) * ((k >> 1) ? fy : 1.0 - fy);
        const std::uint8_t* p = src + (static_cast<std::size_t>(y) * w + x) * 4;
        const double wa = wt * p[3];
        acc[0] += wa * p[0];
        acc[1] += wa * p[1];
        acc[2] += wa * p[2];
        acc[3] += wa;
      }
      if (acc[3] <= 0.0) { std::memset(out, 0, 4); return; }
      for (int c = 0; c < 3; ++c) out[c] = static_cast<std::uint8_t>(std::clamp(std::lround(acc[c] / acc[3]), 0L, 255L));
      out[3] = static_cast<std::uint8_t>(std::clamp(std::lround(acc[3]), 0L, 255L));
    }
  }

  void turnImageRows(const std::uint8_t* src, int w, int h, const Turn& t, std::uint8_t* dst,
                     int y0, int y1) {
    if (src == nullptr || dst == nullptr || w <= 0 || h <= 0) return;
    y0 = std::max(0, y0);
    y1 = std::min(h, y1);
    const std::size_t row = static_cast<std::size_t>(w) * 4;
    if (!isTurned(t)) {
      for (int y = y0; y < y1; ++y) std::memcpy(dst + y * row, src + y * row, row);
      return;
    }
    // turnSource is affine: one source step per destination column.
    const Point o = turnSource(t, 0.0, 0.0, w, h);
    const Point ex = turnSource(t, 1.0, 0.0, w, h);
    const Point ey = turnSource(t, 0.0, 1.0, w, h);
    const double ux = ex.x - o.x, uy = ex.y - o.y, vx = ey.x - o.x, vy = ey.y - o.y;
    for (int y = y0; y < y1; ++y) {
      std::uint8_t* out = dst + y * row;
      for (int x = 0; x < w; ++x) {
        const double cx = x + 0.5, cy = y + 0.5;   // pixel centres
        sample(src, w, h, o.x + cx * ux + cy * vx - 0.5, o.y + cx * uy + cy * vy - 0.5, out + x * 4);
      }
    }
  }

  void turnImageRGBA(const std::uint8_t* src, int w, int h, const Turn& t, std::uint8_t* dst) {
    turnImageRows(src, w, h, t, dst, 0, h);
  }

}  // namespace stencil::core
