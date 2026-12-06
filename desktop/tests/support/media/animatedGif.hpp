#pragma once
// An animated GIF made in memory for the clip suites (llm-chat.md §14.6): each frame one flat colour of a
// four-entry table, its delay in hundredths of a second. Qt reads GIFs but writes none, so the bytes are built here.
#include <QByteArray>
#include <QColor>
#include <QSize>
#include <QVector>

namespace stencil::testsupport {

  // LZW at a fixed 3-bit width: a clear code before every pixel keeps the table from growing.
  inline QByteArray gifPixels(int count, int index) {
    QByteArray out;
    quint32 acc = 0;
    int bits = 0;
    const auto put = [&](int code) {
      acc |= quint32(code) << bits;
      bits += 3;
      while (bits >= 8) {
        out.append(char(acc & 0xff));
        acc >>= 8;
        bits -= 8;
      }
    };
    for (int i = 0; i < count; ++i) {
      put(4);
      put(index);
    }
    put(5);
    if (bits > 0) out.append(char(acc & 0xff));
    return out;
  }

  inline QByteArray animatedGif(QSize size, const QVector<QColor>& table, const QVector<int>& delaysCs) {
    QByteArray b("GIF89a");
    const auto u16 = [&b](int v) { b.append(char(v & 0xff)).append(char((v >> 8) & 0xff)); };
    u16(size.width());
    u16(size.height());
    b.append(char(0xf1)).append(char(0)).append(char(0));   // a global table of 4 colours
    for (int i = 0; i < 4; ++i) {
      const QColor c = table.value(i, Qt::black);
      b.append(char(c.red())).append(char(c.green())).append(char(c.blue()));
    }
    for (int f = 0; f < delaysCs.size(); ++f) {
      b.append("\x21\xf9\x04", 3).append(char(0x04));   // keep the frame under the next
      u16(delaysCs[f]);
      b.append(char(0)).append(char(0));
      b.append(char(0x2c));
      u16(0);
      u16(0);
      u16(size.width());
      u16(size.height());
      b.append(char(0)).append(char(2));   // no local table; LZW minimum code size 2
      const QByteArray data = gifPixels(size.width() * size.height(), f % 4);
      for (int at = 0; at < data.size(); at += 255) {
        const QByteArray chunk = data.mid(at, 255);
        b.append(char(chunk.size())).append(chunk);
      }
      b.append(char(0));
    }
    b.append(char(0x3b));
    return b;
  }

}  // namespace stencil::testsupport
