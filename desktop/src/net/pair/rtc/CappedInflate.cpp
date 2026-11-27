#include "CappedInflate.hpp"

#include <array>

namespace stencil::net::pair {

  namespace {
    constexpr std::array<quint16, 29> LEN_BASE{3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                               31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    constexpr std::array<quint8, 29> LEN_EXTRA{0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                               2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    constexpr std::array<quint16, 30> DIST_BASE{1,   2,   3,   4,   5,   7,    9,    13,   17,   25,
                                                33,  49,  65,  97,  129, 193,  257,  385,  513,  769,
                                                1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    constexpr std::array<quint8, 30> DIST_EXTRA{0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                                6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    constexpr std::array<quint8, 19> CODE_ORDER{16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    constexpr int MAX_BITS = 15;

    // Least-significant bit first; reading past the end yields zeros and sets `over`.
    struct Bits {
      const uchar* data = nullptr;
      qsizetype size = 0, pos = 0;
      quint32 buf = 0;
      int count = 0;
      bool over = false;

      int bit() {
        if (count == 0) {
          if (pos >= size) {
            over = true;
            return 0;
          }
          buf = data[pos++];
          count = 8;
        }
        const int b = int(buf & 1u);
        buf >>= 1;
        --count;
        return b;
      }
      int bits(int n) {
        int v = 0;
        for (int i = 0; i < n; ++i) v |= bit() << i;
        return v;
      }
    };

    // Canonical Huffman codes by length (RFC 1951 §3.2.2), decoded bit by bit as zlib's puff does.
    struct Huffman {
      std::array<quint16, MAX_BITS + 1> counts{};
      std::array<quint16, 288> symbols{};
      int left = 0;   // codes the lengths leave unused: 0 for a complete code

      // zlib's rule, which the browser's inflate follows: an incomplete code only as one 1-bit code, or none.
      bool zlibTakes(bool codeLengths) const {
        int longest = 0;
        for (int len = 1; len <= MAX_BITS; ++len)
          if (counts[len]) longest = len;
        return !left || longest == 0 || (!codeLengths && longest == 1);
      }

      bool build(const quint8* lengths, int n) {
        counts.fill(0);
        for (int i = 0; i < n; ++i) counts[lengths[i]]++;
        counts[0] = 0;
        left = 1;
        for (int len = 1; len <= MAX_BITS; ++len) {
          left = (left << 1) - counts[len];
          if (left < 0) return false;
        }
        std::array<quint16, MAX_BITS + 2> offsets{};
        for (int len = 1; len <= MAX_BITS; ++len) offsets[len + 1] = quint16(offsets[len] + counts[len]);
        for (int i = 0; i < n; ++i)
          if (lengths[i]) symbols[offsets[lengths[i]]++] = quint16(i);
        return true;
      }

      int decode(Bits& in) const {
        int code = 0, first = 0, index = 0;
        for (int len = 1; len <= MAX_BITS; ++len) {
          code |= in.bit();
          const int n = counts[len];
          if (code - n < first) return symbols[index + (code - first)];
          index += n;
          first = (first + n) << 1;
          code <<= 1;
        }
        return -1;
      }
    };

    struct Inflater {
      Bits in;
      qsizetype cap;
      QByteArray& out;
      InflateResult fail = InflateResult::BAD;

      bool bad() {
        fail = InflateResult::BAD;
        return false;
      }
      bool full() {
        fail = InflateResult::TOO_LARGE;
        return false;
      }

      bool stored() {
        in.count = 0;
        if (in.size - in.pos < 4) return bad();
        const uchar* p = in.data + in.pos;
        const int len = p[0] | p[1] << 8, nlen = p[2] | p[3] << 8;
        if (len != (~nlen & 0xffff)) return bad();
        in.pos += 4;
        if (in.size - in.pos < len) return bad();
        if (out.size() + len > cap) return full();
        out.append(reinterpret_cast<const char*>(in.data + in.pos), len);
        in.pos += len;
        return true;
      }

      bool codes(const Huffman& lit, const Huffman& dist) {
        for (;;) {
          int sym = lit.decode(in);
          if (sym < 0 || in.over) return bad();
          if (sym == 256) return true;
          if (sym < 256) {
            if (out.size() >= cap) return full();
            out.append(char(sym));
            continue;
          }
          sym -= 257;
          if (sym >= int(LEN_BASE.size())) return bad();
          const int len = LEN_BASE[sym] + in.bits(LEN_EXTRA[sym]);
          const int ds = dist.decode(in);
          if (ds < 0 || ds >= int(DIST_BASE.size())) return bad();
          const qsizetype back = DIST_BASE[ds] + in.bits(DIST_EXTRA[ds]);
          if (in.over || back > out.size()) return bad();
          if (out.size() + len > cap) return full();
          for (int i = 0; i < len; ++i) out.append(out.at(out.size() - back));
        }
      }

      bool fixed() {
        std::array<quint8, 288 + 30> lengths{};
        for (int i = 0; i < 288; ++i) lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
        for (int i = 0; i < 30; ++i) lengths[288 + i] = 5;
        Huffman lit, dist;
        lit.build(lengths.data(), 288);
        dist.build(lengths.data() + 288, 30);
        return codes(lit, dist);
      }

      bool dynamic() {
        const int nlit = in.bits(5) + 257, ndist = in.bits(5) + 1, ncode = in.bits(4) + 4;
        if (nlit > 286 || ndist > 30) return bad();
        std::array<quint8, 286 + 30> lengths{};
        for (int i = 0; i < ncode; ++i) lengths[CODE_ORDER[i]] = quint8(in.bits(3));
        Huffman lencode;
        if (!lencode.build(lengths.data(), 19) || !lencode.zlibTakes(true)) return bad();
        for (int index = 0; index < nlit + ndist;) {
          const int sym = lencode.decode(in);
          if (sym < 0 || in.over) return bad();
          if (sym < 16) {
            lengths[index++] = quint8(sym);
            continue;
          }
          if (sym == 16 && index == 0) return bad();
          const quint8 len = sym == 16 ? lengths[index - 1] : 0;
          int repeat = sym == 16 ? 3 + in.bits(2) : sym == 17 ? 3 + in.bits(3) : 11 + in.bits(7);
          if (index + repeat > nlit + ndist) return bad();
          while (repeat--) lengths[index++] = len;
        }
        if (lengths[256] == 0) return bad();
        Huffman lit, dist;
        if (!lit.build(lengths.data(), nlit) || !dist.build(lengths.data() + nlit, ndist)) return bad();
        if (!lit.zlibTakes(false) || !dist.zlibTakes(false)) return bad();
        return codes(lit, dist);
      }
    };

    quint32 adler32(const QByteArray& bytes) {
      quint32 a = 1, b = 0;
      for (const char c : bytes) {
        a = (a + uchar(c)) % 65521u;
        b = (b + a) % 65521u;
      }
      return b << 16 | a;
    }
  }  // namespace

  InflateResult inflateCapped(const QByteArray& zlib, qsizetype cap, QByteArray& out) {
    out.clear();
    const auto* z = reinterpret_cast<const uchar*>(zlib.constData());
    // Two header bytes (deflate, no preset dictionary) and the big-endian Adler-32 trailer.
    if (zlib.size() < 6 || (z[0] & 0x0f) != 8 || (z[0] >> 4) > 7 || (z[0] << 8 | z[1]) % 31 || (z[1] & 0x20))
      return InflateResult::BAD;
    const qsizetype body = zlib.size() - 4;
    Inflater f{Bits{z + 2, body - 2}, cap, out};
    for (bool last = false; !last;) {
      last = f.in.bit();
      const int type = f.in.bits(2);
      const bool ok = type == 0 ? f.stored() : type == 1 ? f.fixed() : type == 2 ? f.dynamic() : f.bad();
      if (!ok || f.in.over) {
        out.clear();
        return ok ? InflateResult::BAD : f.fail;
      }
    }
    const quint32 sum = quint32(z[body]) << 24 | quint32(z[body + 1]) << 16 | quint32(z[body + 2]) << 8 | z[body + 3];
    if (f.in.pos != f.in.size || sum != adler32(out)) {
      out.clear();
      return InflateResult::BAD;
    }
    return InflateResult::OK;
  }

}  // namespace stencil::net::pair
