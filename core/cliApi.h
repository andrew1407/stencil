#pragma once

/* extern "C" surface over the shared core for the Zig CLI (cli/) and pystencil: the native
 * counterpart of the wasm*Api.cpp units, over caller-owned interleaved RGBA8 buffers and C
 * strings. It bounds-checks nothing; the buffer, ownership, string, handle and thread contract
 * it trusts is "The C ABI contract" in core/ARCHITECTURE.md. No browser twin. */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* CSS colour (named / #rgb / #rgba / #rrggbb / #rrggbbaa / "transparent") -> 0..255
 * channels. 1 on success, 0 if unrecognized. */
int stencil_cli_parseColor(const char* spec, int* r, int* g, int* b, int* a);

/* ISO A/B/C page name -> cm. 1 if known, else 0. */
int stencil_cli_namedPageSize(const char* name, double* wcm, double* hcm);

/* Space-separated page-format names in A/B/C-series order, no "custom". */
const char* stencil_cli_pageFormats(void);

/* Page cm under a PAGE_FIT mode name ("crop" when unknown); "custom" reads custom*. */
void stencil_cli_pageFitDimensions(const char* name, int canvasW, int canvasH, double customW,
                                   double customH, const char* fit, double* outW, double* outH);

/* Pixel -> page map out[4] = {sx, sy, ox, oy}: page cm = o + s * pixel. */
void stencil_cli_pageMapping(double dimW, double dimH, int canvasW, int canvasH,
                             const char* fit, const char* anchor, double* out);

/* Page (cm) rendered at `dpi` (CSS 96 default). */
void stencil_cli_defaultBlankSizePx(double pageWcm, double pageHcm, double dpi,
                                    int* outW, int* outH);

/* Crop string ("x1 = .. x2 = .. y1 = .. y2 = ..") -> clamped integer pixel rect;
 * `landscape` (0/1) drives single-axis derivation. 1 on success, 0 on a bad spec or an edge
 * outside the image, -1 when the rect it resolves to is empty. */
int stencil_cli_resolveCrop(const char* spec, double imageW, double imageH,
                            double pxPerCmX, double pxPerCmY,
                            double pageWcm, double pageHcm, int landscape,
                            int* outX, int* outY, int* outW, int* outH);

/* dst is rw*rh*4 bytes and always written in full: the rect may hang off src, and
 * pixels outside it are zero-filled (transparent). */
void stencil_cli_cropImageRGBA(const uint8_t* src, int srcW, int srcH,
                               int rx, int ry, int rw, int rh, uint8_t* dst);

/* Signed quarter-turn count -> 0..3 clockwise. */
int stencil_cli_normalizeQuarters(int quarters);

void stencil_cli_rotatedDims(int w, int h, int quarters, int* outW, int* outH);

/* A crop window committed to integer pixels inside imageW x imageH: out[0..3] = x, y, w, h. */
void stencil_cli_snapCropRect(double x, double y, double w, double h, double imageW,
                              double imageH, double* out);

/* What moving a crop window from old to new does to its lines: out[0] = orientation changed
 * (0/1), out[1] = the width ratio they scale by (1 on a flip). */
void stencil_cli_cropChange(double oldX, double oldY, double oldW, double oldH, double newX,
                            double newY, double newW, double newH, double* out);

/* One quarter-turn of an edit's window over the unturned original: out[0..3] = the snapped
 * rect in the turned space, out[4] = the wrapped 0..3 count. */
void stencil_cli_rotateEditQuarter(double x, double y, double w, double h, int quarters,
                                   double originalW, double originalH, int clockwise,
                                   double* out);

/* A left-right flip of the shown edit: out[0..3] = the reflected, snapped window, out[4] = the
 * negated 0..3 count; the caller toggles its mirror flag. */
void stencil_cli_mirrorEdit(double x, double y, double w, double h, int quarters,
                            double originalW, double originalH, double* out);

/* Left-right, rows [y0,y1) of it; dst is w*h*4 bytes and must not alias src. */
void stencil_cli_mirrorImageRows(const uint8_t* src, int w, int h, uint8_t* dst, int y0, int y1);

/* dst is sized by stencil_cli_rotatedDims: still w*h*4 bytes, dims swapped on odd turns. */
void stencil_cli_rotateImageRGBA(const uint8_t* src, int w, int h, int quarters,
                                 uint8_t* dst);

void stencil_cli_fillRGBA(uint8_t* dst, int pixelCount, int r, int g, int b, int a);

/* The size whose longer side is at most maxSide, aspect kept; never upscales. */
void stencil_cli_thumbnailDims(int w, int h, int maxSide, int* outW, int* outH);

/* Area-average downscale, premultiplied; dst is dstW*dstH*4 bytes. 1 on success, 0 (dst
 * untouched) unless 1 <= dstW <= srcW and 1 <= dstH <= srcH. */
int stencil_cli_downscaleRGBA(const uint8_t* src, int srcW, int srcH, uint8_t* dst,
                              int dstW, int dstH);

/* Half-open [y0,y1) row slices of the whole-buffer ops for a caller-owned thread pool; the
 * same bytes as the whole-image call. Ranges clamp, EXCEPT applyFilterRows: it trusts y1. */
void stencil_cli_cropImageRows(const uint8_t* src, int srcW, int srcH,
                               int rx, int ry, int rw, int rh, uint8_t* dst,
                               int dy0, int dy1);
void stencil_cli_rotateImageRows(const uint8_t* src, int w, int h, int quarters,
                                 uint8_t* dst, int oy0, int oy1);
void stencil_cli_applyFilterRows(const char* mode, uint8_t* data, int width,
                                 int y0, int y1, int tintR, int tintG, int tintB);
/* Contour in two passes over a caller-owned `luma` plane. The Sobel pass reads one row
 * OUTSIDE its range on each side, so every luma row must be built before any sobel
 * row runs — two phases, never interleaved. */
void stencil_cli_buildLumaRows(const uint8_t* data, int width, int height,
                               int y0, int y1, uint8_t* luma);
void stencil_cli_sobelRows(const uint8_t* luma, uint8_t* data, int width, int height,
                           int y0, int y1);

/* In place. `mode` is "none" | "bw" | "sepia" | "invert" | any other (a custom duotone
 * toward tintR,tintG,tintB). "contour" is a no-op here — it needs dimensions, use
 * stencil_cli_applyContour. */
void stencil_cli_applyFilter(const char* mode, uint8_t* data, int pixelCount,
                             int tintR, int tintG, int tintB);

/* A named filter mode in the core's own static spelling, matched case-sensitively as
 * renderer.js matches it ("bw" yes, "BW" no); NULL for anything else, which tints. */
const char* stencil_cli_filterName(const char* mode);

/* Sobel edges in place: dark on a white page, alpha preserved. */
void stencil_cli_applyContour(uint8_t* data, int width, int height);

/* Burn one polyline into the buffer in place. `style` is "solid"|"dashed"|"dotted";
 * `locked` (0/1) closes the shape and enables the `fillColor` fill. Colours are CSS
 * strings (see parseColor); `pointColor` NULL or "" inherits `color`. */
void stencil_cli_rasterizeLine(uint8_t* buf, int w, int h,
                               const double* pts, int nPts,
                               const char* color, double thickness, double pointSize,
                               const char* style, int locked, const char* fillColor,
                               const char* pointColor);

/* The layout caps, LIMITS.layoutLinesMax / layoutLinePointsMax / layoutPointsMax / layoutBytesMax
 * of common/config/constants.json: lines kept, points per line, points over all lines, and the
 * bytes a layout document may hold before it is refused unread. */
void stencil_cli_layoutCaps(int* lines, int* linePoints, int* points, int* bytes);

/* The undo caps, LIMITS.historyMax / historyPointsMax: steps kept, points over the kept steps. */
void stencil_cli_historyCaps(int* steps, int* points);

/* The co-edit merge over two abi/linesCodec.hpp snapshots: keep[i] = 1 when local line i joins
 * the peer's (core::mergeKeep). Returns the local lines decoded; the first keepCap are written. */
int stencil_cli_mergeLinesKeep(const double* sNums, int sNumsLen, const uint8_t* sText,
                               int sTextLen, const double* lNums, int lNumsLen,
                               const uint8_t* lText, int lTextLen, uint8_t* keep, int keepCap);

/* `var` is the ASCII code of the single variable ('x' or 'y'); an empty `expr` is the
 * identity. applyFormula returns `value` unchanged when allowFormulas==0 or evaluation
 * fails / is non-finite (identity-on-error, like the browser). */
int stencil_cli_validateFormula(const char* expr, int var);
double stencil_cli_applyFormula(const char* expr, int var, double value, int allowFormulas);

/* The same pair reaching the named constants too; abi/shared.inc states them. */
int stencil_cli_validateFormulaCtx(const char* expr, double x, double y,
                                   double pageWcm, double pageHcm,
                                   double imageW, double imageH, const char* unit);
double stencil_cli_applyFormulaCtx(const char* expr, int var, double value, int allowFormulas,
                                   double x, double y, double pageWcm, double pageHcm,
                                   double imageW, double imageH, const char* unit);

/* CSS colour keywords, alphabetically, for adapter drift guards: NULL out of range,
 * 0xRRGGBB written to *rgb. */
int stencil_cli_colorNameCount(void);
const char* stencil_cli_colorNameAt(int index, unsigned int* rgb);

/* Space-separated `expire` vocabulary in help order; the console prints its help from these. */
const char* stencil_cli_durationUnits(void);
const char* stencil_cli_durationOffAliases(void);

/* "days 23" / "fortnight" / "off" -> ms in *outMs (0 = keep forever), which the caller
 * adds to "now". 1 on a valid spec, 0 otherwise. */
int stencil_cli_parseDuration(const char* spec, long long* outMs);

/* .stc scripts: parse once into a handle, then read diagnostics, tokens, blocks and the
 * lowered ops back out. Normative in contracts/stc/stc-contract.md; strings are handle-owned. */
int stencil_cli_scriptParse(const char* text, int len);
void stencil_cli_scriptDestroy(int h);
int stencil_cli_scriptErrorCount(int h);

int stencil_cli_scriptDiagCount(int h);
const char* stencil_cli_scriptDiagAt(int h, int i, int* sev, int* line, int* col, int* len,
                                     const char** code);
// The calling `@use stencil` of a template-body diagnostic: 1 written, 0 none, -1 unknown.
int stencil_cli_scriptDiagRelated(int h, int i, int* line, int* col, int* len);

int stencil_cli_scriptTokenCount(int h);
int stencil_cli_scriptTokenAt(int h, int i, int* kind, int* line, int* col, int* len);
// The first `cap` tokens as (kind, line, col, len) quadruples: the count written, -1 unknown.
int stencil_cli_scriptTokens(int h, int* out, int cap);

int stencil_cli_scriptBlockCount(int h);
const char* stencil_cli_scriptBlockAt(int h, int i, int* kind, int* frame, int* opStart,
                                      int* opCount);

int stencil_cli_scriptOpCount(int h);
int stencil_cli_scriptOpAt(int h, int i, int* kind, int* block, int* editIndex, int* line,
                           int* col, int* strCount, int* numCount);
const char* stencil_cli_scriptOpStr(int h, int i, int k);
int stencil_cli_scriptOpTokCount(int h, int i);
const char* stencil_cli_scriptOpTok(int h, int i, int k);
int stencil_cli_scriptOpNum(int h, int i, int k, double* out);

/* Length tokens -> pixels against the CURRENT image size; see abi/scriptShared.inc for the
 * per-kind layout. Returns the count written, -1 unknown handle/index, -2 when cap is small. */
int stencil_cli_scriptOpResolve(int h, int i, double imageW, double imageH, double pxPerCmX,
                                double pxPerCmY, double* out, int cap);

const char* stencil_cli_scriptDump(int h);

/* LLM op plans (llm-contract.md §1): opRegistry.json resolved for a surface into a schema handle,
 * then a model reply walked into one result JSON; abi/opplanShared.inc states each call. The
 * strings are handle-owned, and both tables are mutex-guarded. */
int stencil_cli_opplanSchemaCreate(const char* registryJson, int len, const char* surface,
                                   const char* capabilities);
const char* stencil_cli_opplanSchemaError(int s);
const char* stencil_cli_opplanSchemaEntries(int s);
void stencil_cli_opplanSchemaDestroy(int s);
int stencil_cli_opplanParse(int s, const char* text, int len);
int stencil_cli_opplanStatus(int p);
const char* stencil_cli_opplanJson(int p);
void stencil_cli_opplanDestroy(int p);

/* The console logo (format/logoBanner.hpp) as rows joined by '\n': `mark` is "S", "P" or "M",
 * `boxed` adds the rounded panel around the mark. Returns the bytes needed including the NUL,
 * copied into `out` only when `cap` holds them; 0 for an unknown mark. */
int stencil_cli_logoBanner(const char* mark, int compact, int boxed, char* out, int cap);

#ifdef __cplusplus
}  /* extern "C" */
#endif
