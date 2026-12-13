#include "lineMerge.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <unordered_set>
#include <utility>

namespace stencil::core {

  namespace {

    // A number's exact bits, -0 folded into 0 and every NaN into one: the same equality JS
    // String(n) keys by, without pulling printf's float formatting into the wasm build.
    std::uint64_t bitsOf(double v) {
      if (v == 0) v = 0;
      std::uint64_t bits = 0x7ff8000000000000ULL;
      if (!std::isnan(v)) std::memcpy(&bits, &v, sizeof bits);
      return bits;
    }

    void appendNumber(std::string& k, double v) {
      const std::uint64_t bits = bitsOf(v);
      static const char hex[] = "0123456789abcdef";
      for (int shift = 60; shift >= 0; shift -= 4) k += hex[(bits >> shift) & 0xF];
    }

    std::uint64_t mix(std::uint64_t h, std::uint64_t v) {
      return (h ^ v) * 0x100000001b3ULL + (h >> 29);
    }

    /* A line keyed without building its string. Only a '|' inside a text field can make two
     * different field sets spell one key, so such a line falls back to the key itself. */
    struct Keyed {
      const Line* line;
      std::string key;  // set only when a text field holds '|'
      std::size_t hash;
    };

    bool holdsBar(const Line& l) {
      for (const std::string* s : {&l.color, &l.pointColor, &l.style, &l.fillColor})
        if (s->find('|') != std::string::npos) return true;
      return false;
    }

    Keyed keyedOf(const Line& l) {
      if (holdsBar(l)) {
        std::string key = lineDedupeKey(l);
        const std::size_t h = std::hash<std::string>{}(key);
        return {&l, std::move(key), h};
      }
      std::uint64_t h = 0xcbf29ce484222325ULL;
      for (const std::string* s : {&l.color, &l.pointColor, &l.style, &l.fillColor})
        h = mix(h, std::hash<std::string>{}(*s));
      h = mix(mix(mix(h, bitsOf(l.thickness)), bitsOf(l.pointSize)), l.locked ? 1 : 0);
      for (const Point& p : l.points) h = mix(mix(h, bitsOf(p.x)), bitsOf(p.y));
      return {&l, {}, static_cast<std::size_t>(spreadHash(h))};
    }

    struct KeyedHash {
      std::size_t operator()(const Keyed* k) const { return k->hash; }
    };

    struct KeyedEq {
      bool operator()(const Keyed* a, const Keyed* b) const {
        if (a->key.empty() != b->key.empty()) return false;
        if (!a->key.empty()) return a->key == b->key;
        const Line& x = *a->line;
        const Line& y = *b->line;
        if (x.color != y.color || x.pointColor != y.pointColor || x.style != y.style ||
            x.fillColor != y.fillColor || x.locked != y.locked ||
            bitsOf(x.thickness) != bitsOf(y.thickness) || bitsOf(x.pointSize) != bitsOf(y.pointSize) ||
            x.points.size() != y.points.size())
          return false;
        for (std::size_t i = 0; i < x.points.size(); ++i)
          if (bitsOf(x.points[i].x) != bitsOf(y.points[i].x) ||
              bitsOf(x.points[i].y) != bitsOf(y.points[i].y))
            return false;
        return true;
      }
    };

  }  // namespace

  std::string lineDedupeKey(const Line& line) {
    std::string k;
    k.reserve(64 + 16 * line.points.size());
    k += line.color;
    k += '|';
    k += line.pointColor;
    k += '|';
    appendNumber(k, line.thickness);
    k += '|';
    appendNumber(k, line.pointSize);
    k += '|';
    k += line.style;
    k += line.locked ? "|1|" : "|0|";
    k += line.fillColor;
    k += '|';
    for (std::size_t i = 0; i < line.points.size(); ++i) {
      if (i > 0) k += ';';
      appendNumber(k, line.points[i].x);
      k += ',';
      appendNumber(k, line.points[i].y);
    }
    return k;
  }

  std::vector<bool> mergeKeep(const Lines& server, const Lines& local) {
    std::vector<Keyed> keyed;
    keyed.reserve(server.size() + local.size());
    for (const Line& l : server) keyed.push_back(keyedOf(l));
    for (const Line& l : local) keyed.push_back(keyedOf(l));
    std::unordered_set<const Keyed*, KeyedHash, KeyedEq> seen;
    seen.reserve(keyed.size());
    for (std::size_t i = 0; i < server.size(); ++i) seen.insert(&keyed[i]);
    std::vector<bool> keep(local.size(), false);
    for (std::size_t i = 0; i < local.size(); ++i) keep[i] = seen.insert(&keyed[server.size() + i]).second;
    return keep;
  }

  Lines mergeLines(const Lines& server, const Lines& local) {
    const std::vector<bool> keep = mergeKeep(server, local);
    Lines out = server;
    for (std::size_t i = 0; i < local.size(); ++i)
      if (keep[i]) out.push_back(local[i]);
    return out;
  }

}
