#include "nameFold.hpp"

#include "nameFoldTables.hpp"

#include <cstdint>
#include <vector>

namespace stencil::core {

  namespace {
    namespace t = nameFoldTables;
    constexpr std::uint32_t NOT_UTF8 = 0xFFFFFFFFu;   // a byte no sequence claims: kept as is
    constexpr std::uint32_t SIGMA = 0x3A3, FINAL_SIGMA = 0x3C2, SIGMA_LOWER = 0x3C3;

    struct Unit {
      std::uint32_t cp;
      std::size_t at, len;
    };

    // One code point at `i`, or NOT_UTF8 for one byte that starts no well-formed sequence.
    Unit decodeAt(std::string_view s, std::size_t i) {
      const auto b = [&](std::size_t k) { return static_cast<unsigned char>(s[k]); };
      const unsigned c = b(i);
      if (c < 0x80) return {c, i, 1};
      const std::size_t len = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC2 ? 2 : 0;
      if (len == 0 || c > 0xF4 || i + len > s.size()) return {NOT_UTF8, i, 1};
      std::uint32_t cp = c & (0xFF >> (len + 1));
      for (std::size_t k = 1; k < len; ++k) {
        if ((b(i + k) & 0xC0) != 0x80) return {NOT_UTF8, i, 1};
        cp = (cp << 6) | (b(i + k) & 0x3F);
      }
      const std::uint32_t least[] = {0, 0, 0x80, 0x800, 0x10000};
      if (cp < least[len] || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return {NOT_UTF8, i, 1};
      return {cp, i, len};
    }

    std::vector<Unit> decode(std::string_view s) {
      std::vector<Unit> out;
      for (std::size_t i = 0; i < s.size();) {
        out.push_back(decodeAt(s, i));
        i += out.back().len;
      }
      return out;
    }

    template <std::size_t N>
    bool inRanges(const t::Range (&rows)[N], std::uint32_t cp) {
      std::size_t lo = 0, hi = N;
      while (lo < hi) {
        const std::size_t mid = (lo + hi) / 2;
        if (cp < rows[mid].first) hi = mid;
        else if (cp > rows[mid].last) lo = mid + 1;
        else return true;
      }
      return false;
    }

    bool isSpace(std::uint32_t cp) {
      for (std::uint32_t s : t::SPACES)
        if (s == cp) return true;
      return false;
    }

    std::uint32_t lowerOf(std::uint32_t cp) {
      for (const t::LowerRun& r : t::LOWER) {
        if (cp < r.first) break;
        if (cp <= r.last && (cp - r.first) % r.stride == 0) return static_cast<std::uint32_t>(static_cast<std::int64_t>(cp) + r.delta);
      }
      return cp;
    }

    void appendUtf8(std::string& out, std::uint32_t cp) {
      if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
      } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
      } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
      } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
      }
    }

    // Unicode's Final_Sigma: a cased letter before it and none after, case-ignorables skipped both ways.
    bool isFinalSigma(const std::vector<Unit>& w, std::size_t i) {
      const auto cased = [](std::uint32_t cp) { return cp != NOT_UTF8 && inRanges(t::CASED, cp); };
      const auto ignorable = [](std::uint32_t cp) { return cp != NOT_UTF8 && inRanges(t::CASE_IGNORABLE, cp); };
      std::size_t j = i;
      while (j > 0 && ignorable(w[j - 1].cp)) --j;
      if (j == 0 || !cased(w[j - 1].cp)) return false;
      std::size_t k = i + 1;
      while (k < w.size() && ignorable(w[k].cp)) ++k;
      return k == w.size() || !cased(w[k].cp);
    }
  }  // namespace

  std::string_view trimName(std::string_view utf8) {
    const std::vector<Unit> units = decode(utf8);
    std::size_t a = 0, b = units.size();
    while (a < b && isSpace(units[a].cp)) ++a;
    while (b > a && isSpace(units[b - 1].cp)) --b;
    if (a == b) return {};
    return utf8.substr(units[a].at, units[b - 1].at + units[b - 1].len - units[a].at);
  }

  std::string foldName(std::string_view utf8) {
    const std::string_view s = trimName(utf8);
    const std::vector<Unit> w = decode(s);
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < w.size(); ++i) {
      const std::uint32_t cp = w[i].cp;
      if (cp == NOT_UTF8) out.push_back(s[w[i].at]);
      else if (cp == SIGMA) appendUtf8(out, isFinalSigma(w, i) ? FINAL_SIGMA : SIGMA_LOWER);
      else if (cp == t::SPECIAL) for (std::uint32_t low : t::SPECIAL_LOWER) appendUtf8(out, low);
      else appendUtf8(out, lowerOf(cp));
    }
    return out;
  }

}  // namespace stencil::core
