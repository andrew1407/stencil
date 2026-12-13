#include "cliApi.h"

#include "HandleTable.hpp"
#include "marshal.hpp"
#include "colorNames.hpp"
#include "scriptProgram.hpp"
#include "cropSpec.hpp"
#include "cropSnap.hpp"
#include "DurationParser.hpp"
#include "downscale.hpp"
#include "formulaParser.hpp"
#include "HistoryStack.hpp"
#include "imageFilter.hpp"
#include "imageOps.hpp"
#include "lineMerge.hpp"
#include "linesCodec.hpp"
#include "logoBanner.hpp"
#include "pageMetrics.hpp"
#include "planSchema.hpp"
#include "planWalk.hpp"
#include "rasterize.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace stencil::core;

namespace {
  FilterMode modeOf(const char* mode) {
    return filterModeFromString(mode ? std::string(mode) : std::string());
  }
}

extern "C" {

  int stencil_cli_parseColor(const char* spec, int* r, int* g, int* b, int* a) {
    const auto c = parseColor(spec ? std::string(spec) : std::string());
    if (!c) return 0;
    if (r) *r = c->r;
    if (g) *g = c->g;
    if (b) *b = c->b;
    if (a) *a = c->a;
    return 1;
  }

  int stencil_cli_namedPageSize(const char* name, double* wcm, double* hcm) {
    const PageSize ps = namedPageSize(name ? std::string(name) : std::string());
    if (ps.width <= 0.0 || ps.height <= 0.0) return 0;
    if (wcm) *wcm = ps.width;
    if (hcm) *hcm = ps.height;
    return 1;
  }

  void stencil_cli_defaultBlankSizePx(double pageWcm, double pageHcm, double dpi,
                                      int* outW, int* outH) {
    const SizePx s = defaultBlankSizePx(PageSize{pageWcm, pageHcm}, dpi);
    if (outW) *outW = s.width;
    if (outH) *outH = s.height;
  }

  int stencil_cli_resolveCrop(const char* spec, double imageW, double imageH,
                              double pxPerCmX, double pxPerCmY,
                              double pageWcm, double pageHcm, int landscape,
                              int* outX, int* outY, int* outW, int* outH) {
    const CropSpec cs = parseCropSpec(spec ? std::string(spec) : std::string());
    if (!cs.valid) return 0;

    CropResolveParams p;
    p.imageW = imageW;
    p.imageH = imageH;
    p.pxPerCmX = pxPerCmX;
    p.pxPerCmY = pxPerCmY;
    p.pageWidth = pageWcm;
    p.pageHeight = pageHcm;

    const auto rect = resolveCropRect(cs, p, landscape != 0);
    if (!rect) return 0;

    const int iw = static_cast<int>(std::lround(imageW));
    const int ih = static_cast<int>(std::lround(imageH));
    int x = std::clamp(static_cast<int>(std::lround(rect->x)), 0, std::max(0, iw));
    int y = std::clamp(static_cast<int>(std::lround(rect->y)), 0, std::max(0, ih));
    int w = std::clamp(static_cast<int>(std::lround(rect->width)), 0, iw - x);
    int h = std::clamp(static_cast<int>(std::lround(rect->height)), 0, ih - y);
    if (w <= 0 || h <= 0) return -1;  // parsed, but nothing is left to keep

    if (outX) *outX = x;
    if (outY) *outY = y;
    if (outW) *outW = w;
    if (outH) *outH = h;
    return 1;
  }

  void stencil_cli_cropImageRGBA(const uint8_t* src, int srcW, int srcH,
                                 int rx, int ry, int rw, int rh, uint8_t* dst) {
    cropImageRGBA(src, srcW, srcH, rx, ry, rw, rh, dst);
  }

  int stencil_cli_normalizeQuarters(int quarters) {
    return normalizeQuarters(quarters);
  }

  void stencil_cli_rotatedDims(int w, int h, int quarters, int* outW, int* outH) {
    int ow = w, oh = h;
    rotatedDims(w, h, quarters, ow, oh);
    if (outW) *outW = ow;
    if (outH) *outH = oh;
  }

  void stencil_cli_mirrorImageRows(const uint8_t* src, int w, int h, uint8_t* dst, int y0, int y1) {
    mirrorImageRows(src, w, h, dst, y0, y1);
  }

  void stencil_cli_rotateImageRGBA(const uint8_t* src, int w, int h, int quarters,
                                   uint8_t* dst) {
    rotateImageRGBA(src, w, h, quarters, dst);
  }

  void stencil_cli_fillRGBA(uint8_t* dst, int pixelCount, int r, int g, int b, int a) {
    if (pixelCount < 0) return;
    fillRGBA(dst, static_cast<std::size_t>(pixelCount), r, g, b, a);
  }

  void stencil_cli_thumbnailDims(int w, int h, int maxSide, int* outW, int* outH) {
    int ow = w, oh = h;
    thumbnailDims(w, h, maxSide, ow, oh);
    if (outW) *outW = ow;
    if (outH) *outH = oh;
  }

  int stencil_cli_downscaleRGBA(const uint8_t* src, int srcW, int srcH, uint8_t* dst,
                                int dstW, int dstH) {
    return downscaleRGBA(src, srcW, srcH, dst, dstW, dstH) ? 1 : 0;
  }

  void stencil_cli_applyFilter(const char* mode, uint8_t* data, int pixelCount,
                               int tintR, int tintG, int tintB) {
    if (pixelCount <= 0) return;
    applyFilterRGBA(modeOf(mode), data, static_cast<std::size_t>(pixelCount), tintR, tintG, tintB);
  }

  void stencil_cli_cropImageRows(const uint8_t* src, int srcW, int srcH,
                                 int rx, int ry, int rw, int rh, uint8_t* dst,
                                 int dy0, int dy1) {
    cropImageRows(src, srcW, srcH, rx, ry, rw, rh, dst, dy0, dy1);
  }

  void stencil_cli_rotateImageRows(const uint8_t* src, int w, int h, int quarters,
                                   uint8_t* dst, int oy0, int oy1) {
    rotateImageRows(src, w, h, quarters, dst, oy0, oy1);
  }

  void stencil_cli_applyFilterRows(const char* mode, uint8_t* data, int width,
                                   int y0, int y1, int tintR, int tintG, int tintB) {
    applyFilterRows(modeOf(mode), data, width, y0, y1, tintR, tintG, tintB);
  }

  void stencil_cli_buildLumaRows(const uint8_t* data, int width, int height,
                                 int y0, int y1, uint8_t* luma) {
    buildLumaRows(data, width, height, y0, y1, luma);
  }

  void stencil_cli_sobelRows(const uint8_t* luma, uint8_t* data, int width, int height,
                             int y0, int y1) {
    sobelRows(luma, data, width, height, y0, y1);
  }

  // `pointColor` NULL or "" inherits the stroke colour — see Line::pointColor.
  void stencil_cli_rasterizeLine(uint8_t* buf, int w, int h,
                                 const double* pts, int nPts,
                                 const char* color, double thickness, double pointSize,
                                 const char* style, int locked, const char* fillColor,
                                 const char* pointColor) {
    if (nPts <= 0 || pts == nullptr) return;
    Line line;
    line.points = abi::toPoints(pts, nPts);
    if (color) line.color = color;
    line.thickness = thickness;
    line.pointSize = pointSize;
    if (style) line.style = style;
    line.locked = locked != 0;
    if (fillColor) line.fillColor = fillColor;
    if (pointColor) line.pointColor = pointColor;
    rasterizeLine(buf, w, h, line);
  }

  void stencil_cli_layoutCaps(int* lines, int* linePoints, int* points, int* bytes) {
    if (lines) *lines = abi::MAX_LAYOUT_LINES;
    if (linePoints) *linePoints = abi::MAX_LINE_POINTS;
    if (points) *points = abi::MAX_LAYOUT_POINTS;
    if (bytes) *bytes = abi::MAX_LAYOUT_BYTES;
  }

  void stencil_cli_historyCaps(int* steps, int* points) {
    if (steps) *steps = static_cast<int>(HistoryStack::MAX_STEPS);
    if (points) *points = static_cast<int>(HistoryStack::MAX_POINTS);
  }

  const char* stencil_cli_filterName(const char* mode) { return mode ? filterModeName(mode) : nullptr; }

  int stencil_cli_colorNameCount(void) { return static_cast<int>(colorNameCount()); }

  const char* stencil_cli_colorNameAt(int index, unsigned int* rgb) {
    if (index < 0) return nullptr;
    unsigned v = 0;
    const char* name = colorNameAt(static_cast<std::size_t>(index), &v);
    if (name && rgb) *rgb = v;
    return name;
  }

  const char* stencil_cli_durationUnits(void) { return DurationParser::unitNames(); }

  const char* stencil_cli_durationOffAliases(void) { return DurationParser::offAliases(); }

  // The rest come from abi/shared.inc, scriptShared.inc and opplanShared.inc, verbatim with the wasm ABI.
#define STENCIL_ABI(wasmName, cliName) stencil_cli_##cliName
#include "shared.inc"
#include "scriptShared.inc"
#include "opplanShared.inc"
#undef STENCIL_ABI

}  // extern "C"
