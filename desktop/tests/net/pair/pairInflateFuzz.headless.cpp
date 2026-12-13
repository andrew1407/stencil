// A bounded, deterministic fuzz of the capped inflater (net/pair/rtc/CappedInflate): each input sits
// flush against an unreadable page, so one byte read past its end faults the suite. Truncations, every
// bit flip, random rewrites and bodies, and streams that claim more than they carry; every result is
// judged against the same input under an unbounded cap, so the cap is exact and never passed.
#include "CappedInflate.hpp"

#include <QCoreApplication>
#include <QRandomGenerator>
#include <cstring>

#include "../../support/check.hpp"

#if defined(Q_OS_UNIX)
#include <sys/mman.h>
#include <unistd.h>
#elif defined(Q_OS_WIN)
#include <windows.h>
#endif

using namespace stencil::net::pair;

namespace {
  constexpr qsizetype INPUT_ROOM = 256 * 1024;
  constexpr qsizetype UNBOUNDED = 64 << 20;

  // INPUT_ROOM readable bytes, then a page that faults on any access.
  class Fenced {
   public:
    Fenced() {
#if defined(Q_OS_UNIX)
      page = qsizetype(sysconf(_SC_PAGESIZE));
      span = (INPUT_ROOM + page - 1) / page * page;
      void* p = mmap(nullptr, size_t(span + page), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
      base = p == MAP_FAILED ? nullptr : static_cast<char*>(p);
      fenced = base && mprotect(base + span, size_t(page), PROT_NONE) == 0;
#elif defined(Q_OS_WIN)
      SYSTEM_INFO info;
      GetSystemInfo(&info);
      page = qsizetype(info.dwPageSize);
      span = (INPUT_ROOM + page - 1) / page * page;
      base = static_cast<char*>(VirtualAlloc(nullptr, SIZE_T(span + page), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
      DWORD was = 0;
      fenced = base && VirtualProtect(base + span, SIZE_T(page), PAGE_NOACCESS, &was);
#endif
      if (!base) {
        own.resize(INPUT_ROOM);
        base = own.data();
        span = INPUT_ROOM;
      }
    }
    // The bytes end where the fence starts; the QByteArray is a view, no copy.
    QByteArray place(const QByteArray& bytes) const {
      char* at = base + span - bytes.size();
      std::memcpy(at, bytes.constData(), size_t(bytes.size()));
      return QByteArray::fromRawData(at, bytes.size());
    }
    bool fenced = false;

   private:
    char* base = nullptr;
    qsizetype page = 0, span = 0;
    QByteArray own;
  };

  struct Fuzz {
    Fenced fence;
    int calls = 0, bad = 0;
    QString first;

    // OK under the cap exactly when the unbounded run is OK within it; a bad stream may meet the cap
    // before its fault (TOO_LARGE), never pass as OK; a refusal leaves nothing behind.
    void run(const QByteArray& input, qsizetype cap) {
      if (input.size() > INPUT_ROOM) return;
      const QByteArray view = fence.place(input);
      QByteArray whole, out("stale");
      const InflateResult free = inflateCapped(view, UNBOUNDED, whole);
      const InflateResult got = inflateCapped(view, cap, out);
      ++calls;
      const InflateResult want = free == InflateResult::OK && whole.size() > cap ? InflateResult::TOO_LARGE : free;
      const bool early = free == InflateResult::BAD && got == InflateResult::TOO_LARGE;
      const bool fair = (got == want || early) && (got == InflateResult::OK ? out == whole && out.size() <= cap : out.isEmpty());
      if (!fair && !bad++)
        first = QStringLiteral("%1 bytes under cap %2: got %3, want %4, out %5")
                    .arg(input.size()).arg(cap).arg(int(got)).arg(int(want)).arg(out.size());
    }
  };

  QByteArray zlibOf(const QByteArray& data, int level) { return qCompress(data, level).mid(4); }

  // Deflate bits LSB first; a Huffman code is sent MSB first (RFC 1951 §3.1.1).
  struct BitWriter {
    QByteArray bytes{"\x78\x01", 2};
    quint32 acc = 0;
    int n = 0;
    void put(quint32 v, int count) {
      for (int i = 0; i < count; ++i) push((v >> i) & 1u);
    }
    void code(quint32 c, int len) {
      for (int i = len - 1; i >= 0; --i) push((c >> i) & 1u);
    }
    void push(quint32 b) {
      acc |= b << n;
      if (++n == 8) bytes.append(char(acc)), acc = 0, n = 0;
    }
    QByteArray done(quint32 adler = 1) {
      if (n) bytes.append(char(acc)), acc = 0, n = 0;
      for (int s = 24; s >= 0; s -= 8) bytes.append(char(adler >> s));
      return bytes;
    }
  };

  QList<QByteArray> claims() {
    QList<QByteArray> c;
    c << QByteArray::fromHex("7801" "01" "ffff0000" "0102030405060708" "00000001");   // stored, 65535 claimed, 8 sent
    c << QByteArray::fromHex("7801" "01" "0400fbff" "61626364" "03d8018b");           // stored "abcd", whole
    BitWriter back;   // fixed block, a match 1 back before any byte is out
    back.put(1, 1), back.put(1, 2), back.code(0b0000001, 7), back.code(0, 5), back.code(0, 7);
    c << back.done();
    BitWriter far;   // fixed block, "a" then a 258-long match 32768 back
    far.put(1, 1), far.put(1, 2), far.code(0x30 + 'a', 8), far.code(0b11000101, 8), far.code(29, 5), far.put(8191, 13);
    far.code(0, 7);
    c << far.done();
    BitWriter wide;   // dynamic header claiming 286 literals, 30 distances, 19 code lengths, then nothing
    wide.put(1, 1), wide.put(2, 2), wide.put(29, 5), wide.put(29, 5), wide.put(15, 4);
    c << wide.done();
    BitWriter reserved;   // block type 3
    reserved.put(1, 1), reserved.put(3, 2);
    c << reserved.done();
    return c;
  }
}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  Fuzz fuzz;
  check(fuzz.fence.fenced, "every input ends against an unreadable page");
  QRandomGenerator rng(1951);
  QByteArray noise(1200, '\0');
  for (char& b : noise) b = char(rng.bounded(256));
  const QByteArray sdp = QByteArray("v=0\r\na=fingerprint:sha-256 AB:CD\r\na=candidate:1 1 udp 1 ").repeated(30);
  const QList<QByteArray> seeds{zlibOf(noise, 0), zlibOf("hello hello hello hello", 6), zlibOf(sdp, 9),
                                zlibOf(noise + sdp, 1), zlibOf(QByteArray(200000, 'z'), 9)};
  for (const QByteArray& seed : seeds)
    for (qsizetype n = 0; n <= seed.size(); ++n) fuzz.run(seed.left(n), 1024);
  check(fuzz.bad == 0, qPrintable(QStringLiteral("every truncation (%1 runs) %2").arg(fuzz.calls).arg(fuzz.first)));

  for (const QByteArray& seed : seeds)
    for (qsizetype bit = 0; bit < seed.size() * 8; ++bit) {
      QByteArray flipped = seed;
      flipped[bit / 8] = char(flipped[bit / 8] ^ (1 << (bit % 8)));
      fuzz.run(flipped, 1500);
    }
  check(fuzz.bad == 0, qPrintable(QStringLiteral("every single bit flip (%1 runs) %2").arg(fuzz.calls).arg(fuzz.first)));

  for (int round = 0; round < 4000; ++round) {
    QByteArray garbled = seeds[round % seeds.size()];
    for (int k = 1 + int(rng.bounded(8)); k > 0; --k) garbled[rng.bounded(int(garbled.size()))] = char(rng.bounded(256));
    fuzz.run(garbled, qsizetype(rng.bounded(4096)));
  }
  for (int round = 0; round < 4000; ++round) {
    QByteArray body("\x78\x9c", 2);
    for (int k = 4 + int(rng.bounded(600)); k > 0; --k) body.append(char(rng.bounded(256)));
    fuzz.run(body, qsizetype(rng.bounded(70000)));
  }
  check(fuzz.bad == 0, qPrintable(QStringLiteral("random rewrites and bodies (%1 runs) %2").arg(fuzz.calls).arg(fuzz.first)));

  const QList<QByteArray> claimed = claims();
  QByteArray out;
  check(inflateCapped(fuzz.fence.place(claimed[0]), 1 << 20, out) == InflateResult::BAD,
        "a stored block claiming more than it carries is refused");
  check(inflateCapped(fuzz.fence.place(claimed[1]), 4, out) == InflateResult::OK && out == "abcd" &&
            inflateCapped(fuzz.fence.place(claimed[1]), 3, out) == InflateResult::TOO_LARGE && out.isEmpty(),
        "a stored block fills its cap exactly and not one byte past it");
  check(inflateCapped(fuzz.fence.place(claimed[2]), 1 << 20, out) == InflateResult::BAD, "a match before any output is refused");
  check(inflateCapped(fuzz.fence.place(claimed[3]), 1 << 20, out) == InflateResult::BAD, "a match farther back than the output is refused");
  check(inflateCapped(fuzz.fence.place(claimed[4]), 1 << 20, out) == InflateResult::BAD, "a dynamic header with no codes after it is refused");
  check(inflateCapped(fuzz.fence.place(claimed[5]), 1 << 20, out) == InflateResult::BAD, "the reserved block type is refused");
  const int before = fuzz.calls;
  for (const QByteArray& c : claimed)
    for (qsizetype n = 0; n <= c.size(); ++n)
      for (const qsizetype cap : {0, 3, 4, 1024}) fuzz.run(c.left(n), cap);
  check(fuzz.bad == 0 && fuzz.calls > before, "every claim, cut at every length and under every cap");
  std::printf("%s (%d failures, %d inflations)\n", failures ? "FAILED" : "OK", failures, fuzz.calls * 2);
  return failures ? 1 : 0;
}
