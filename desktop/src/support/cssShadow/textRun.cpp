#include "textRun.hpp"

#include "../LruCache.hpp"
#include "../retrowave/glow.hpp"

#include <QMenu>
#include <QPaintEngine>
#include <QWidgetAction>
#include <QPaintEvent>
#include <QPainterPath>
#include <QPainter>
#include <QTextItem>
#include <QWidget>
#include <climits>
#include <cmath>
#include <optional>

namespace stencil::support {

  namespace {
    // Forwards every call to a painter on `image`; a run of text gets its shadow copies first.
    class ShadowEngine : public QPaintEngine {
     public:
      ShadowEngine(QImage* image, const QVector<TextShadow>& layers, const QRectF& within)
          : QPaintEngine(QPaintEngine::AllFeatures), image(image), layers(layers), within(within) {}
      bool begin(QPaintDevice*) override { return inner.begin(image); }
      bool end() override { return inner.end(); }
      Type type() const override { return User; }

      void updateState(const QPaintEngineState& s) override {
        const DirtyFlags f = s.state();
        if (f & DirtyPen) inner.setPen(s.pen());
        if (f & DirtyBrush) inner.setBrush(s.brush());
        if (f & DirtyBrushOrigin) inner.setBrushOrigin(s.brushOrigin());
        if (f & DirtyFont) inner.setFont(s.font());
        if (f & DirtyBackground) inner.setBackground(s.backgroundBrush());
        if (f & DirtyBackgroundMode) inner.setBackgroundMode(s.backgroundMode());
        if (f & DirtyTransform) inner.setTransform(s.transform());
        if (f & DirtyClipEnabled) inner.setClipping(s.isClipEnabled());
        if (f & DirtyClipRegion) inner.setClipRegion(s.clipRegion(), s.clipOperation());
        if (f & DirtyClipPath) inner.setClipPath(s.clipPath(), s.clipOperation());
        if (f & DirtyHints) {
          inner.setRenderHints(QPainter::RenderHints::fromInt(~0), false);
          inner.setRenderHints(s.renderHints(), true);
        }
        if (f & DirtyCompositionMode) inner.setCompositionMode(s.compositionMode());
        if (f & DirtyOpacity) inner.setOpacity(s.opacity());
      }

      void drawPixmap(const QRectF& r, const QPixmap& pm, const QRectF& sr) override { inner.drawPixmap(r, pm, sr); }
      void drawImage(const QRectF& r, const QImage& im, const QRectF& sr, Qt::ImageConversionFlags fl) override { inner.drawImage(r, im, sr, fl); }
      void drawTiledPixmap(const QRectF& r, const QPixmap& pm, const QPointF& at) override { inner.drawTiledPixmap(r, pm, at); }
      void drawPath(const QPainterPath& path) override { inner.drawPath(path); }
      void drawPolygon(const QPointF* pts, int n, PolygonDrawMode mode) override {
        if (mode == PolylineMode) inner.drawPolyline(pts, n);
        else inner.drawPolygon(pts, n, mode == WindingMode ? Qt::WindingFill : Qt::OddEvenFill);
      }
      // The run is handed to the raster engine whole: re-shaped from its string, a rich text's run lost its spacing,
      // and a glyph run (no string at all) drew nothing.
      void drawTextItem(const QPointF& at, const QTextItem& item) override {
        const QPen pen = inner.pen();
        // A fading word (a face swap's) takes its shadow down with it, as the browser's opacity does: never a bare drop.
        const qreal ink = within.isNull() || within.contains(inner.transform().map(at)) ? pen.color().alphaF() : 0;
        for (const TextShadow& l : ink > 0 ? layers : QVector<TextShadow>()) {
          QColor c = l.color;
          c.setAlphaF(c.alphaF() * ink);
          if (l.blur > 0 && blurred(at + l.at, item, c, l.blur)) continue;
          inner.setPen(c);
          inner.paintEngine()->drawTextItem(at + l.at, item);
        }
        inner.setPen(pen);
        inner.paintEngine()->drawTextItem(at, item);
      }

     private:
      bool blurred(const QPointF& at, const QTextItem& item, const QColor& c, double blur);
      QImage* image;
      QVector<TextShadow> layers;
      QRectF within;   // where in the image a run's start takes its copies; null: everywhere
      QPainter inner;
    };

    struct BlurredRun { QImage image; QPointF from; };
    gui::LruCache<QString, BlurredRun>& runs() {
      static gui::LruCache<QString, BlurredRun> kept(256);
      return kept;
    }

    // The run drawn alone in the shadow's colour at the device's dots, blurred and laid down; false under a turn or a
    // skew, or for a run with no string to name it by, which then drops its copy unblurred.
    bool ShadowEngine::blurred(const QPointF& at, const QTextItem& item, const QColor& c, double blur) {
      const QTransform t = inner.transform();
      if (t.type() > QTransform::TxScale || item.text().isEmpty()) return false;
      const double pad = blur * 1.5 + 2;
      const QRectF dev = t.mapRect(QRectF(at.x() - pad, at.y() - item.ascent() - pad, item.width() + 2 * pad,
                                          item.ascent() + item.descent() + 2 * pad));
      const QPointF corner(std::floor(dev.left()), std::floor(dev.top())), frac = dev.topLeft() - corner;
      const QString name = QStringList{item.text(), item.font().toString(), QString::number(c.rgba()), QString::number(blur),
                                       QString::number(t.m11()), QString::number(t.m22()), QString::number(std::lround(frac.x() * 8)),
                                       QString::number(std::lround(frac.y() * 8))}.join(QChar(0x1f));
      const BlurredRun* run = runs().find(name);
      if (!run) {
        QImage img(int(std::ceil(dev.width())) + 1, int(std::ceil(dev.height())) + 1, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);
        {
          QPainter q(&img);
          q.setTransform(t * QTransform::fromTranslate(-corner.x(), -corner.y()));
          q.setPen(c);
          q.paintEngine()->drawTextItem(at, item);
        }
        rwBlur(img, blur / 2 * t.m11(), false);
        run = &runs().insert(name, {img, t.inverted().map(corner) - at});
      }
      inner.save();
      inner.resetTransform();
      inner.drawImage(t.map(at + run->from), run->image);
      inner.restore();
      return true;
    }

    constexpr qint64 KEPT_MAX_PX = 2048 * 2048;   // 16 MB of ARGB: the most the kept buffer holds on to
    // Cleared pixels for one paint, out of a buffer kept between paints and grown to the largest asked for; a paint
    // nested inside another's, or one past the kept buffer's limit, takes pixels of its own.
    class Pixels {
     public:
      explicit Pixels(const QSize& px) {
        const QSize grown = kept().size().expandedTo(px);
        isKept = !isTaken() && qint64(grown.width()) * grown.height() <= KEPT_MAX_PX;
        if (isKept) {
          isTaken() = true;
          QImage& all = kept();
          if (all.size() != grown) all = QImage(grown, QImage::Format_ARGB32_Premultiplied);
          if (!all.isNull()) image = QImage(all.bits(), px.width(), px.height(), all.bytesPerLine(), QImage::Format_ARGB32_Premultiplied);
        } else {
          image = QImage(px, QImage::Format_ARGB32_Premultiplied);
        }
        image.fill(Qt::transparent);
      }
      ~Pixels() { if (isKept) isTaken() = false; }
      Pixels(const Pixels&) = delete;
      Pixels& operator=(const Pixels&) = delete;

      QImage image;

     private:
      static QImage& kept() { static QImage all; return all; }
      static bool& isTaken() { static bool taken = false; return taken; }
      bool isKept = false;
    };

    // `box` of the widget, at its dots: what the paint of that part alone lands on.
    class ShadowCanvas : public QPaintDevice {
     public:
      ShadowCanvas(const QWidget* source, const QRect& box, const QVector<TextShadow>& layers, const QRect& within)
          : source(source), dpr(source->devicePixelRatioF()), pixels(box.size() * dpr),
            engine(&pixels.image, layers, within.isNull() ? QRectF() : QRectF(within.translated(-box.topLeft()).topLeft() * dpr, within.size() * dpr)) {}
      QPaintEngine* paintEngine() const override { return &engine; }
      const QImage& take() { pixels.image.setDevicePixelRatio(dpr); return pixels.image; }

     protected:
      int metric(PaintDeviceMetric m) const override {
        switch (m) {
          case PdmWidth: return pixels.image.width();
          case PdmHeight: return pixels.image.height();
          case PdmWidthMM: return pixels.image.widthMM();
          case PdmHeightMM: return pixels.image.heightMM();
          case PdmDepth: return 32;
          case PdmNumColors: return INT_MAX;
          case PdmDpiX: case PdmPhysicalDpiX: return source->logicalDpiX();
          case PdmDpiY: case PdmPhysicalDpiY: return source->logicalDpiY();
          case PdmDevicePixelRatio: return qRound(dpr);
          case PdmDevicePixelRatioScaled: return qRound(dpr * devicePixelRatioFScale());
          default: return QPaintDevice::metric(m);
        }
      }

     private:
      const QWidget* source;
      qreal dpr;
      Pixels pixels;
      mutable ShadowEngine engine;
    };

    // QWidget keeps where its paint is bound behind protected virtuals; a member pointer named through a subclass
    // reads them on any widget.
    struct PaintBinding : QWidget {
      static QPaintDevice* target(const QWidget* w, QPoint* offset) { return (w->*(&PaintBinding::redirected))(offset); }
      static QPainter* shared(const QWidget* w) { return (w->*(&PaintBinding::sharedPainter))(); }
    };
  }  // namespace

  int textShadowCacheSize() { return runs().size(); }

  QRect hotMenuRow(const QMenu* menu) {
    QAction* a = menu->activeAction();
    if (!a || a->isSeparator() || !a->isEnabled() || qobject_cast<QWidgetAction*>(a)) return QRect();
    return menu->actionGeometry(a);
  }

  bool paintWithTextShadow(QWidget* w, QPaintEvent* e, const QVector<TextShadow>& layers, const QRect& within) {
    QPoint offset;
    QPaintDevice* target = PaintBinding::target(w, &offset);
    if (!target || PaintBinding::shared(w) || w->size().isEmpty()) return false;
    // Only the part asked for is rendered, where a whole dot of the screen is a whole pixel of it: a fractional
    // scale would shift the words by part of a pixel, so it keeps the whole widget.
    const qreal dpr = w->devicePixelRatioF();
    const QRect box = dpr == std::floor(dpr) && !e->region().isEmpty() ? e->region().boundingRect() : w->rect();
    ShadowCanvas canvas(w, box, layers, within);
    // A device already being painted (a graphics effect's) takes a painter only through the widget, while it is
    // still bound: render() unbinds it, and a second painter on the device drew nothing at all.
    std::optional<QPainter> through;
    if (target->paintingActive()) through.emplace(w);
    // render() opens a paint of its own, which may not start inside this one. It puts the region's top-left at the
    // offset given: the region's place in `box`, so a partial repaint lands where it was.
    w->setAttribute(Qt::WA_WState_InPaintEvent, false);
    w->render(&canvas, e->region().boundingRect().topLeft() - box.topLeft(), e->region(), QWidget::RenderFlags());
    w->setAttribute(Qt::WA_WState_InPaintEvent, true);
    if (through) {
      through->setClipRegion(e->region());
      through->drawImage(box.topLeft(), canvas.take());
      return true;
    }
    QPainter p(target);
    p.translate(-offset);
    p.setClipRegion(e->region());
    p.drawImage(box.topLeft(), canvas.take());
    return true;
  }

}  // namespace stencil::support
