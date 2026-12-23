#pragma once
// A session skin painted by one application-wide filter (each skin's frames.hpp): on, its look and the filter go in;
// off, both leave and every window repaints bare. A filter paints round a widget's own paint, marked inside meanwhile.
#include "SkinLookStrategy.hpp"

#include <QApplication>
#include <QFontMetricsF>
#include <QPaintEvent>
#include <QSet>
#include <QPainter>
#include <QPointer>
#include <QWidget>

#include <algorithm>
#include <cmath>

namespace stencil::support {

  // theme.css --menu-tick: M3.5 8.5 L6.4 11.4 L12.5 4.5 on a 16 grid at 2.4, drawn 12px across the box's middle.
  inline void paintMenuTick(QPainter& p, const QRectF& box, const QColor& ink) {
    const qreal k = 12.0 / 16, x = box.center().x() - 6, y = box.center().y() - 6;
    const QPointF pts[3] = {{x + 3.5 * k, y + 8.5 * k}, {x + 6.4 * k, y + 11.4 * k}, {x + 12.5 * k, y + 4.5 * k}};
    p.save();
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(ink, 2.4 * k, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPolyline(pts, 3);
    p.restore();
  }

  // A skin's .tip-key (creed and destiny windows.css): `face` in a 1px `rim` at `radius`, the key 14px semibold in
  // `ink` (padding 3px 6px, a 12px floor), a joiner's "+" 3px apart in `joinInk`; `ring` an inset line, `drop` 1px under.
  struct FramedCap { QBrush face; QColor rim, ink, joinInk, ring, drop; qreal radius = 0; QStringList families; };
  inline std::pair<QImage, QSize> framedKeycapImage(const QString& label, bool joiner, qreal px, qreal dpr, const FramedCap& c) {
    const qreal s = px / 13.0;   // tipContentKeys.cpp passes 13 at full size
    QFont f(c.families.value(0));
    f.setFamilies(c.families);
    f.setPixelSize(std::max(1, qRound((joiner ? 13 : 14) * s)));
    f.setWeight(joiner ? QFont::Normal : QFont::DemiBold);
    const QFontMetricsF fm(f);
    // Whole px, so the image's rounded width never shaves the rim's right half off.
    const qreal h = std::ceil(14 * s + 6 * s + 2);
    // tooltip.css .tip-key-one: a one-glyph key is square, 1em + 6px + the skins' 2px rim, 1px in from each side.
    const bool one = !joiner && label.toUcs4().size() == 1;
    const qreal w = std::ceil(joiner ? fm.horizontalAdvance(label) + 6 * s
                              : one   ? std::max(fm.horizontalAdvance(label) + 2 * s + 2, 14 * s + 6 * s + 2)
                                      : std::max(fm.horizontalAdvance(label), 12 * s) + 12 * s + 2);
    QImage img(qRound(w * dpr), qRound((h + 1) * dpr), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    p.scale(dpr, dpr);
    const QRectF box(0.5, 0.5, w - 1, h - 1);
    if (!joiner) {
      if (c.drop.isValid()) p.setPen(Qt::NoPen), p.setBrush(c.drop), p.drawRoundedRect(box.translated(0, 1), c.radius, c.radius);
      p.setPen(QPen(c.rim, 1));
      p.setBrush(c.face);
      p.drawRoundedRect(box, c.radius, c.radius);
      if (c.ring.isValid()) p.setPen(QPen(c.ring, 1)), p.setBrush(Qt::NoBrush), p.drawRoundedRect(box.adjusted(1, 1, -1, -1), c.radius - 1, c.radius - 1);
    }
    p.setFont(f);
    p.setPen(joiner ? c.joinInk : c.ink);
    p.drawText(QRectF(0, 0, w, h), Qt::AlignCenter, label);
    p.end();
    return {img, QSize(qRound(w), qRound(h + 1))};
  }

  // `paint` run with `w` in `inside`, the set a filter lets the widget's own events through for.
  template <typename Paint>
  auto paintInside(QSet<QObject*>& inside, QWidget* w, Paint paint) {
    inside.insert(w);
    const auto painted = paint();
    inside.remove(w);
    return painted;
  }
  // The widget's own paint, before the filter's over it.
  inline void paintOwnFirst(QSet<QObject*>& inside, QWidget* w, QPaintEvent* e) {
    paintInside(inside, w, [w, e] { return QCoreApplication::sendEvent(w, e); });
  }

  // A look's own filter: the events of a window in another look pass it by.
  template <typename Frames>
  class LookFrames final : public Frames {
   public:
    explicit LookFrames(QObject* parent) : Frames(parent), look(currentLook().get()) {}

   protected:
    bool eventFilter(QObject* o, QEvent* e) override { return look == currentLook().get() && Frames::eventFilter(o, e); }

   private:
    const Look* look;
  };

  // The filter of type `Frames` in a look; a copied look installs one of its own.
  template <typename Frames>
  struct FramesSlot {
    QPointer<Frames> frames;
    bool isOn = false;
    FramesSlot() = default;
    FramesSlot(const FramesSlot& o) : isOn(o.isOn) {}
    FramesSlot& operator=(const FramesSlot& o) { isOn = o.isOn; return *this; }
    void settle() {
      retire();
      if (!isOn || !qApp) return;
      frames = new LookFrames<Frames>(qApp);
      qApp->installEventFilter(frames);
    }
    void retire() {
      if (!frames) return;
      qApp->removeEventFilter(frames);
      delete frames.data();
    }
  };

  // The filter of type `Frames` now installed, or null.
  template <typename Frames>
  QPointer<Frames>& skinFrames() { return lookSlot<FramesSlot<Frames>>().frames; }

  template <typename Frames>
  void applyFramedLook(const SkinLookStrategy* look, bool isOn) {
    FramesSlot<Frames>& slot = lookSlot<FramesSlot<Frames>>();
    installSkinLook(isOn ? look : nullptr);
    slot.isOn = isOn;
    if (isOn) {
      if (!slot.frames) slot.settle();
      return;
    }
    slot.retire();
    if (qApp)
      for (QWidget* top : QApplication::topLevelWidgets()) top->update();
  }

}  // namespace stencil::support
