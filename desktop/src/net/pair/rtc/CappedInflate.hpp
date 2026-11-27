#pragma once
// A zlib stream (RFC 1950/1951) inflated under a byte cap, so a pasted code stops at
// pair.json's maxJsonBytes while it unpacks — qUncompress grows to whatever the stream says.
// Browser twin: inflateCapped in browser/js/net/pair/rtc/codes.js.
#include <QByteArray>

namespace stencil::net::pair {

  enum class InflateResult { OK, TOO_LARGE, BAD };

  // `out` holds at most `cap` bytes on every return; trailing bytes after the checksum are BAD.
  InflateResult inflateCapped(const QByteArray& zlib, qsizetype cap, QByteArray& out);

}  // namespace stencil::net::pair
