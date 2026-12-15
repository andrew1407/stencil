#include "icons.hpp"

#include "inks.hpp"
#include "../icon/iconSet.hpp"
#include "../LruCache.hpp"
#include "../retrowave/glow.hpp"
#include "../skin/silhouette.hpp"

#include <QGuiApplication>
#include <QHash>
#include <QIconEngine>
#include <QPainter>
#include <QSvgRenderer>

#include <algorithm>
#include <memory>

namespace stencil::support {

  namespace {
    constexpr int IDLE_GLYPHS_KEPT = 8;   // rest and hot, at the card's sizes and the screens' ratios
    const QColor DROP(0, 0, 0, 89);       // tiles.css .ic: drop-shadow(0 1px 1.5px rgba(0, 0, 0, .35))

    PsGlyphFx rest() { return {DROP, 1, 1.5, 1}; }
    PsGlyphFx halo(qreal blur, qreal scale = 1) { return {playStencilTokensNow().halo, 0, blur, scale}; }

    // `doc`, drawn in the face's ink, re-inked in `to`: its face, its foot and its faint fills.
    QString reinked(QString doc, const QColor& to) {
      const PsGlyphInk from = psInksNow(playStencilTokensNow().ink), want = psInksNow(to);
      return doc.replace(psOklabMix(from.ink, 0.72, from.foot).name(), psOklabMix(want.ink, 0.72, want.foot).name())
          .replace(from.ink.name(), want.ink.name());
    }

    // The dead face: the dim ink bare, its alpha laid on here (an SVG colour carries none).
    QPixmap deadOf(const QString& doc, int size, qreal dpr, int gap) {
      const QColor dim = playStencilTokensNow().dim;
      const QPixmap dead = psDocPixmap(reinked(doc, dim), size, dpr, gap, {});
      QPixmap faded(dead.size());
      faded.setDevicePixelRatio(dead.devicePixelRatio());   // before the paint: a 2x glyph drawn at 1x lands half size
      faded.fill(Qt::transparent);
      {
        QPainter p(&faded);
        p.setOpacity(dim.alphaF());
        p.drawPixmap(0, 0, dead);
      }
      return faded;
    }

    QIcon statesOf(const QString& doc, int size, qreal dpr, int gap) {
      QIcon icon;
      const QPixmap lit = psDocPixmap(doc, size, dpr, gap, rest());
      icon.addPixmap(lit, QIcon::Normal, QIcon::Off);
      icon.addPixmap(psDocPixmap(doc, size, dpr, gap, halo(4)), QIcon::Active, QIcon::Off);
      icon.addPixmap(lit, QIcon::Selected, QIcon::Off);
      for (const QIcon::Mode mode : {QIcon::Normal, QIcon::Active, QIcon::Selected}) icon.addPixmap(lit, mode, QIcon::On);
      const QPixmap faded = deadOf(doc, size, dpr, gap);
      icon.addPixmap(faded, QIcon::Disabled, QIcon::Off);
      icon.addPixmap(faded, QIcon::Disabled, QIcon::On);
      return icon;
    }

    // A swelled glyph's whole picture by the cache key of the one its icon holds, which its box would cut. Never
    // destroyed: an icon kept in another static lets its rooms go at exit.
    QHash<qint64, QPixmap>& roomy() { static auto* kept = new QHash<qint64, QPixmap>; return *kept; }
    // The rooms one icon's pictures took: they go with its last copy.
    struct Rooms {
      QList<qint64> keys;
      ~Rooms() { for (const qint64 key : keys) roomy().remove(key); }
    };
    QPixmap posed(const QString& doc, int size, qreal dpr, const PsGlyphFx& fx, Rooms& rooms) {
      const QPixmap boxed = psDocPixmap(doc, size, dpr, 0, fx);
      roomy().insert(boxed.cacheKey(), psDocPixmap(doc, size, dpr, 0, fx, PS_TOOL_ROOM_PX));
      rooms.keys << boxed.cacheKey();
      return boxed;
    }

    // A toolbar glyph's states behind the icon that owns their rooms.
    class RoomyEngine : public QIconEngine {
     public:
      RoomyEngine(const QIcon& states, std::shared_ptr<Rooms> rooms) : states(states), rooms(std::move(rooms)) {}
      // Filling `r`, as the pixmap engine under it paints: QIcon::paint would centre the picture at its own size.
      void paint(QPainter* p, const QRect& r, QIcon::Mode mode, QIcon::State state) override {
        p->drawPixmap(r, states.pixmap(r.size(), p->device() ? p->device()->devicePixelRatio() : qApp->devicePixelRatio(), mode, state));
      }
      QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override { return states.pixmap(size, mode, state); }
      QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State state, qreal scale) override {
        return states.pixmap(size, scale, mode, state);
      }
      QSize actualSize(const QSize& size, QIcon::Mode mode, QIcon::State state) override { return states.actualSize(size, mode, state); }
      QList<QSize> availableSizes(QIcon::Mode mode, QIcon::State state) override { return states.availableSizes(mode, state); }
      void addPixmap(const QPixmap& pm, QIcon::Mode mode, QIcon::State state) override { states.addPixmap(pm, mode, state); }
      QIconEngine* clone() const override { return new RoomyEngine(states, rooms); }
      QString key() const override { return QStringLiteral("stencilRoomy"); }

     private:
      QIcon states;
      std::shared_ptr<Rooms> rooms;
    };

    QIcon toolStates(const QString& doc, int size, qreal dpr) {
      QIcon icon;
      auto rooms = std::make_shared<Rooms>();
      icon.addPixmap(psDocPixmap(doc, size, dpr, 0, rest()), QIcon::Normal, QIcon::Off);
      icon.addPixmap(posed(doc, size, dpr, halo(5, 1.25), *rooms), QIcon::Active, QIcon::Off);   // :hover scale(1.25)
      const QPixmap chosen = posed(doc, size, dpr, halo(6, 1.15), *rooms);                       // .active scale(1.15)
      for (const QIcon::Mode mode : {QIcon::Normal, QIcon::Active}) icon.addPixmap(chosen, mode, QIcon::On);
      const QPixmap dead = deadOf(doc, size, dpr, 0);
      for (const QIcon::State s : {QIcon::Off, QIcon::On}) icon.addPixmap(dead, QIcon::Disabled, s);
      return QIcon(new RoomyEngine(icon, std::move(rooms)));
    }
  }  // namespace

  PsGlyphInk psInksNow(const QColor& ink) {
    const PsTokens& t = playStencilTokensNow();
    return {QColor(ink.rgb()), t.glyphFoot, t.cut};
  }

  QPixmap psDocPixmap(const QString& doc, int size, qreal dpr, int gap, const PsGlyphFx& fx, int pad) {
    if (doc.isEmpty() || size <= 0) return QPixmap();
    QImage glyph(QSize(size + 2 * pad, size + 2 * pad) * dpr, QImage::Format_ARGB32_Premultiplied);
    glyph.fill(Qt::transparent);
    {
      QPainter p(&glyph);
      p.setRenderHint(QPainter::Antialiasing, true);
      const QRectF box(QPointF(pad, pad) * dpr, QSizeF(size, size) * dpr);
      const qreal grow = (fx.scale - 1) / 2;
      QSvgRenderer(doc.toUtf8()).render(&p, box.adjusted(-box.width() * grow, -box.height() * grow, box.width() * grow, box.height() * grow));
    }
    QImage out(QSize(size + std::max(0, gap) + 2 * pad, size + 2 * pad) * dpr, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    if (fx.color.isValid() && fx.blurPx > 0) {   // a filter drop-shadow's blur N is its sigma, swelled with the glyph (filter before transform)
      QImage shade(out.size(), QImage::Format_ARGB32_Premultiplied);
      shade.fill(Qt::transparent);
      {
        QPainter q(&shade);
        q.drawImage(QPointF(0, fx.dy * dpr), silhouetteOf(glyph, fx.color));
      }
      rwBlur(shade, fx.blurPx * fx.scale * dpr, false);
      p.drawImage(QPointF(0, 0), shade);
    }
    p.drawImage(QPointF(0, 0), glyph);
    p.end();
    QPixmap pm = QPixmap::fromImage(out);
    pm.setDevicePixelRatio(dpr);
    return pm;
  }

  bool addPlayStencilIconStates(QIcon* icon, const QString& name, int size, qreal dpr, int gap) {
    const QString doc = playStencilIconSvg(name, psInksNow(playStencilTokensNow().ink));
    if (!icon || doc.isEmpty()) return false;
    *icon = statesOf(doc, size, dpr, gap);
    return true;
  }

  QIcon playStencilPosedIcon(const QString& doc, int size, qreal dpr, int gap, int tool) {
    if (!doc.startsWith(QLatin1String("<svg"))) return QIcon();
    if (tool < 0) return statesOf(doc, size, dpr, gap);
    return toolStates(tool == 1 ? reinked(doc, playStencilTokensNow().dangerGlyph) : doc, size, dpr);
  }

  QIcon playStencilToolIcon(const QString& name, bool danger, int size, qreal dpr) {
    const PsTokens& t = playStencilTokensNow();
    const QString doc = playStencilIconSvg(name, psInksNow(danger ? t.dangerGlyph : t.ink));
    return doc.isEmpty() ? QIcon() : toolStates(doc, size, dpr);
  }

  QPixmap playStencilToolRoom(const QPixmap& drawn) { return roomy().value(drawn.cacheKey()); }
  int playStencilToolRoomCount() { return int(roomy().size()); }

  QImage playStencilIdleGlyph(bool hot, int size, qreal dpr) {
    // Every ink the picture is drawn in, each whole: the card repaints with the wave, so no string is built for it.
    using Key = std::pair<std::pair<int, qreal>, std::pair<quint64, quint64>>;
    static stencil::gui::LruCache<Key, QImage> kept(IDLE_GLYPHS_KEPT);
    const PsTokens& t = playStencilTokensNow();
    const Key key{{hot ? -size : size, dpr},
                  {quint64(t.ink.rgba()) << 32 | t.glyphFoot.rgba(), quint64(t.cut.rgba()) << 32 | (hot ? t.halo.rgba() : 0u)}};
    if (const QImage* hit = kept.find(key)) return *hit;
    const QString doc = playStencilIconSvg(QStringLiteral("image"), psInksNow(t.ink));
    return kept.insert(key, psDocPixmap(doc, size, dpr, 0, hot ? halo(4) : rest()).toImage());
  }

}  // namespace stencil::support
