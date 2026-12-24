#include "checkArt.hpp"

#include "rules.hpp"

#include <utility>
#include <vector>

namespace stencil::support {

  namespace {
    // One inset shadow (tokens.css --wc-sunken): `k` px in from the top left, or from the bottom right.
    struct Band { QColor colour; double k; };

    QColor tok(bool dark, const char* css) { return webcoreConfig().tokens[dark ? 1 : 0].value(QString::fromLatin1(css)); }
  }  // namespace

  QString webcoreRadioPath(bool dark, bool isOn, const QColor& ring) {
    const QColor ink = tok(dark, "--wc-ink"), well = tok(dark, "--wc-window");
    std::vector<Band> bands{{tok(dark, "--wc-shadow"), 1}, {tok(dark, "--wc-hilight"), -1}, {tok(dark, "--wc-dark"), 2}, {tok(dark, "--wc-light"), -2}};
    BoxLook look{QColor(), isOn ? radial(15, {{0, ink}, {3, ink}, {3.5, well}, {7.5, well}}) : QBrush(well), 7.5};
    look.mark = [bands, ring](QPainter& p) {
      const QRectF box(0, 0, 15, 15);
      QPainterPath disc;
      disc.addEllipse(box);
      const auto cut = [&](const QRectF& hole, const QColor& c) {
        QPainterPath inner;
        inner.addEllipse(hole);
        p.fillPath(disc.subtracted(inner), c);
      };
      if (ring.isValid()) { cut(box.adjusted(2, 2, -2, -2), ring); return; }
      for (auto it = bands.rbegin(); it != bands.rend(); ++it) cut(box.translated(it->k, it->k), it->colour);
    };
    const QString key = QStringLiteral("wc-radio-") + (dark ? "dark" : "light") + (isOn ? "-on" : "-off") + (ring.isValid() ? ring.name().mid(1) : QString());
    return boxArtPath(key, look, 1);
  }

  QString webcoreTickPath(bool dark) {
    return cachedArt(QStringLiteral("wc-tick-") + (dark ? "dark" : "light"), [dark](int scale) {
      QImage img(13 * scale, 13 * scale, QImage::Format_ARGB32_Premultiplied);
      img.fill(Qt::transparent);
      QPainter p(&img);
      const int nudge = scale / 2;   // 12 cells centred on 13px, whole pixels only
      for (const auto& [x, y] : {std::pair{2, 5}, {3, 6}, {4, 7}, {5, 6}, {6, 5}, {7, 4}, {8, 3}, {9, 2}})
        p.fillRect(x * scale + nudge, y * scale + nudge, 2 * scale, 2 * scale, tok(dark, "--wc-ink"));
      p.end();
      return img;
    });
  }

}  // namespace stencil::support
