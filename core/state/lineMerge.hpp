#pragma once
#include "models.hpp"

#include <cstdint>
#include <string>
#include <vector>

// The co-edit union merge: the peer's lines first, then each local line no earlier line
// matches. Port of mergeLines / lineDedupeKey in browser/js/core/layout.js.
namespace stencil::core {

  // color|pointColor|thickness|pointSize|style|locked|fillColor|x,y;x,y… with every number as
  // its exact bits: keys match exactly when the JS String(n) keys do, at full precision.
  std::string lineDedupeKey(const Line& line);

  // A 64-bit hash with its high word stirred into the low one. A bucket index is cut to size_t,
  // which is 32 bits in the wasm build: lines that differ only in a coordinate's high bits (whole
  // numbers do) would otherwise share one bucket there, and a merge would compare every pair.
  constexpr std::uint64_t spreadHash(std::uint64_t h) {
    h ^= h >> 33;
    h *= 0xff51afd7ed558ccdULL;
    h ^= h >> 33;
    return h;
  }

  // keep[i]: whether local line i joins the merge.
  std::vector<bool> mergeKeep(const Lines& server, const Lines& local);

  Lines mergeLines(const Lines& server, const Lines& local);

}
