#pragma once
#include <cstddef>
#include <cstdint>
#include "turnGeometry.hpp"

// Whole-image RGBA8 transforms for the headless pipeline over caller-owned buffers
// (the Zig CLI allocates them); byte order R,G,B,A like imageFilter.hpp. Twin of the canvas
// turns, mirror and crop in browser/js/core/image/model.js rebuildCroppedImage.
namespace stencil::core {

  // Signed quarter-turn count -> 0..3 clockwise (-1 -> 3, 5 -> 1).
  int normalizeQuarters(int quarters);

  void rotatedDims(int w, int h, int quarters, int& outW, int& outH);

  // dst holds rw*rh*4 bytes; rect pixels outside the source are written transparent,
  // so the rect may exceed the image bounds.
  void cropImageRGBA(const std::uint8_t* src, int srcW, int srcH,
                     int rx, int ry, int rw, int rh, std::uint8_t* dst);

  // Clockwise; dst holds rotatedDims(w,h,quarters)*4 bytes.
  void rotateImageRGBA(const std::uint8_t* src, int w, int h, int quarters,
                       std::uint8_t* dst);

  // Half-open [dy0, dy1) DESTINATION-row slices for an adapter's pool (core owns no
  // threading); disjoint rows, so ranges may run concurrently.
  void cropImageRows(const std::uint8_t* src, int srcW, int srcH, int rx, int ry,
                     int rw, int rh, std::uint8_t* dst, int dy0, int dy1);
  void rotateImageRows(const std::uint8_t* src, int w, int h, int quarters,
                       std::uint8_t* dst, int oy0, int oy1);

  // Left-right; dst holds w*h*4 bytes and must not alias src. The Rows form is the same
  // half-open [y0, y1) slicing as the rest.
  void mirrorImageRGBA(const std::uint8_t* src, int w, int h, std::uint8_t* dst);
  void mirrorImageRows(const std::uint8_t* src, int w, int h, std::uint8_t* dst, int y0, int y1);

  // The image turn at the buffer's own size: each pixel bilinear-sampled from the source point
  // turnSource names, outside the source transparent; dst must not alias src, no turn copies.
  void turnImageRGBA(const std::uint8_t* src, int w, int h, const Turn& t, std::uint8_t* dst);
  void turnImageRows(const std::uint8_t* src, int w, int h, const Turn& t, std::uint8_t* dst,
                     int y0, int y1);

  void fillRGBA(std::uint8_t* dst, std::size_t pixelCount, int r, int g, int b, int a);

}
