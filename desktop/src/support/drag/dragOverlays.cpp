#include "dragOverlays.hpp"
#include "iconDrag.hpp"
#include "markGlow.hpp"
#include "motionPrefs.hpp"
#include "skinPrefs.hpp"
#include "theme.hpp"
#include "../vice/inks.hpp"
#include "../skin/SkinLookStrategy.hpp"

#include <QHash>
#include <QPainter>
#include <cmath>

namespace stencil::support {

  namespace {
    constexpr double GHOST_OPACITY = 0.85;   // the browser's GHOST_OPACITY (ui/drag/iconDrag.js)
    constexpr int GLOW_PAD = 18;             // px the ghost's shine stands off its face: the widest blur (18px)
    constexpr int TARGET_PAD = 34;           // px a target's glow stands off it: retrowave's 28px blur over its 6px spread
    constexpr int GLOW_RADIUS = 7;
    constexpr int SHINE_BEAT_MS = 1400;      // one breath of the ghost's rim (css icon/drag.css)
    constexpr int FRAME_MS = 16;
    constexpr double SOURCE_OPACITY = 0.45;  // .icon-drag-source opacity; its dashed outline sits 2px off

    // css `box-shadow: 0 0 0 <width> <ring>, 0 0 <blur> <haze>`: a solid ring, then a blur whose
    // alpha starts at half the haze's at the edge and falls off over `blur` px.
    void paintShadow(QPainter& p, const QRectF& box, double radius, QColor colour, double width, double ring,
                     double blur, double haze) {
      p.setBrush(Qt::NoBrush);
      for (int i = int(std::ceil(blur)); i >= 1; --i) {
        const double fall = 1.0 - double(i) / (blur + 1);
        colour.setAlphaF(haze * 0.5 * fall * fall);
        p.setPen(QPen(colour, 1.0));
        const QRectF r = box.adjusted(-width - i + 0.5, -width - i + 0.5, width + i - 0.5, width + i - 0.5);
        p.drawRoundedRect(r, radius + width + i, radius + width + i);
      }
      colour.setAlphaF(ring);
      p.setPen(QPen(colour, width));
      const double h = width / 2;
      p.drawRoundedRect(box.adjusted(-h, -h, h, h), radius + h, radius + h);
    }

    // The chosen accent: webcore re-points Highlight at its navy (browser --drag-accent).
    QColor dragAccent(const QWidget* w) {
      if (skinTraits().hasPresetAccent && skinAccent().isValid()) return skinAccent();
      return w->palette().color(QPalette::Highlight);
    }

    // Keyed by target; an entry leaves with its target, taking the glow along.
    QHash<const QWidget*, QPointer<DropGlow>>& glows() {
      static QHash<const QWidget*, QPointer<DropGlow>> live;
      return live;
    }

  }  // namespace

  double ghostShine(double ms, bool still) {
    return still ? 1.0 : 0.5 - 0.5 * std::cos(2 * M_PI * ms / SHINE_BEAT_MS);
  }

  // The widget stands GLOW_PAD off the face on every side, room for the rim's shine.
  DragGhost::DragGhost(QWidget* source, const QPoint& grab, const QPixmap& picture)
      : QWidget(source->window()), face(picture.isNull() ? source->grab() : picture),
        grab(grab + QPoint(GLOW_PAD, GLOW_PAD)), accent(dragAccent(source)) {
    setAttribute(Qt::WA_TransparentForMouseEvents);
    // An owner's own art is a mark (browser svg.icon-drag-ghost): it shines along its drawn edge.
    if (!picture.isNull()) {
      glowNear = markGlow(face, accent, 2, GLOW_PAD);
      glowFar = markGlow(face, accent, 7, GLOW_PAD);
    }
    resize((QSizeF(face.size()) / face.devicePixelRatio()).toSize() + QSize(2 * GLOW_PAD, 2 * GLOW_PAD));
    follow(source->mapToGlobal(grab));
    clock.start();
    if (!motionReduced()) {
      connect(&ticker, &QTimer::timeout, this, qOverload<>(&QWidget::update));
      ticker.start(FRAME_MS);
    }
    show();
  }

  QSize DragGhost::faceSize() const { return size() - QSize(2 * GLOW_PAD, 2 * GLOW_PAD); }

  void DragGhost::follow(const QPoint& global) {
    move(parentWidget()->mapFromGlobal(global) - grab);
    raise();
  }

  void DragGhost::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const double beat = ghostShine(clock.elapsed(), motionReduced());
    if (!glowNear.isNull()) {
      // icon-ghost-shine-mark: the accent's 2px and 7px shadows breathing in; the face over them.
      p.setOpacity(GHOST_OPACITY * (0.45 + 0.55 * beat));
      p.drawPixmap(0, 0, glowNear);
      p.setOpacity(GHOST_OPACITY * beat);
      p.drawPixmap(0, 0, glowFar);
      p.setOpacity(GHOST_OPACITY);
      p.drawPixmap(GLOW_PAD, GLOW_PAD, face);
      return;
    }
    p.setOpacity(GHOST_OPACITY);
    p.drawPixmap(GLOW_PAD, GLOW_PAD, face);
    p.setOpacity(1.0);
    // icon-ghost-shine: from a 1.5px ring at 40% and a 4px haze at 25% to 90% and 12px at 60%.
    const QRectF box = QRectF(rect()).adjusted(GLOW_PAD, GLOW_PAD, -GLOW_PAD, -GLOW_PAD);
    paintShadow(p, box, GLOW_RADIUS, accent, 1.5, 0.4 + 0.5 * beat, 4 + 8 * beat, 0.25 + 0.35 * beat);
  }

  DragSourceMark::DragSourceMark(QWidget* source, const QRect& held) : QWidget(source->window()), source(source) {
    setAttribute(Qt::WA_TransparentForMouseEvents);
    const QColor page = source->parentWidget() ? source->parentWidget()->palette().color(QPalette::Window)
                                               : palette().color(QPalette::Window);
    veil = page;
    veil.setAlphaF(1.0 - SOURCE_OPACITY);
    const QColor gelEdge = skinTraits().hasGlassChrome ? skinDropGlow().ring : QColor();
    dash = gelEdge.isValid() ? gelEdge : gui::accentShade(dragAccent(source), page.lightnessF() < 0.5);
    setGeometry(QRect(parentWidget()->mapFromGlobal(held.topLeft()), held.size()).adjusted(-3, -3, 3, 3));
    show();
    raise();
  }

  // The control seen through at 45%, its outline dashed 2px off its edge in --accent-2.
  void DragSourceMark::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF face = QRectF(rect()).adjusted(3, 3, -3, -3);
    p.setPen(Qt::NoPen);
    p.setBrush(veil);
    p.drawRoundedRect(face, GLOW_RADIUS, GLOW_RADIUS);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(dash, 1.0, Qt::DashLine));
    p.drawRoundedRect(face.adjusted(-2.5, -2.5, 2.5, 2.5), GLOW_RADIUS + 2, GLOW_RADIUS + 2);
  }

  DropGlow::DropGlow(QWidget* target) : QWidget(target->window()), target(target), shape(targetShape(target, GLOW_RADIUS)) {
    setObjectName(QLatin1String(DROP_GLOW_NAME));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    track();
    show();
  }

  void DropGlow::setOver(bool over) {
    if (this->over == over) return;
    this->over = over;
    update();
  }

  void DropGlow::track() {
    if (!target) return;
    const QRect r(target->mapTo(parentWidget(), QPoint(0, 0)), target->size());
    setGeometry(r.adjusted(-TARGET_PAD, -TARGET_PAD, TARGET_PAD, TARGET_PAD));
    // Under the drag's ghost and the glows lit after it: raised past them it trades places with each on every move,
    // and each swap repaints both.
    const QObjectList& stack = parentWidget()->children();
    for (auto above = stack.crbegin(); above != stack.crend() && *above != this; ++above)
      if (!dynamic_cast<const DragGhost*>(*above) && !dynamic_cast<const DropGlow*>(*above)) return raise();
  }

  // Concentric rounded rims fading outward: the browser's 2px ring plus its blurred shadow.
  void DropGlow::paintEvent(QPaintEvent*) {
    if (!target) return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF box = QRectF(rect()).adjusted(TARGET_PAD, TARGET_PAD, -TARGET_PAD, -TARGET_PAD) - shape.inset;
    const double radius = shape.radius;
    // .icon-drop-target: a 2px ring at 45% and a 10px haze at 35%; under the pointer, full and 18px.
    // Aqua: the focus glow at 75% and 9px at 55%; under the pointer the gel's 3px edge in a 16px glow.
    if (const SkinDropGlow g = skinDropGlow(); skinTraits().hasGlassChrome && g.ring.isValid()) {
      paintShadow(p, box, radius, g.halo, over ? 3.0 : 2.0, over ? 0.0 : 0.75, over ? 16 : 9, over ? 1.0 : 0.55);
      if (over) paintShadow(p, box, radius, g.ring, 3.0, 1.0, 0, 0);
      return;
    }
    const QColor accent = dragAccent(target);
    if (skinTraits().hasNeonTiles) {   // retrowave tiles.css: a lit ring in a 16px glow spread 2; over it, a white core in a 4px ring, glow 28px spread 6
      if (!over) {
        paintShadow(p, box.adjusted(-2, -2, 2, 2), radius + 2, accent, 0.0, 0.0, 16, 0.8);
        return paintShadow(p, box, radius, accent, 2.0, 1.0, 0, 0);
      }
      paintShadow(p, box.adjusted(-6, -6, 6, 6), radius + 6, accent, 0.0, 0.0, 28, 0.9);
      paintShadow(p, box, radius, accent, 4.0, 1.0, 0, 0);
      return paintShadow(p, box, radius, Qt::white, 2.0, 1.0, 0, 0);
    }
    // vice tiles.css: pink at 60% in a 10px haze at 45%; over it, a 3px pink ring in an 18px glow
    if (const QColor pink = skinLook().ink(SkinLookStrategy::Ink::DROP_GLOW, skinDark()); pink.isValid()) {
      return over ? paintShadow(p, box, radius, pink, 3.0, 1.0, 18, 1.0) : paintShadow(p, box, radius, pink, 2.0, 0.6, 10, 0.45);
    }
    if (over) paintShadow(p, box, radius, accent, 2.0, 1.0, 18, 1.0);
    else paintShadow(p, box, radius, accent, 2.0, 0.45, 10, 0.35);
  }

  void markDropTarget(QWidget* target, bool on, bool over) {
    if (!target) return;
    if (target->property(DROP_TARGET_PROPERTY).toBool() != on) {   // a skin's tile burns lit while it is a target
      target->setProperty(DROP_TARGET_PROPERTY, on ? QVariant(true) : QVariant());
      target->update();
    }
    if (!on) {
      delete glows().take(target).data();
      return;
    }
    QPointer<DropGlow>& glow = glows()[target];
    if (!glow) {
      glow = new DropGlow(target);
      QObject::connect(target, &QObject::destroyed, glow, [target] { delete glows().take(target).data(); });
    }
    glow->setOver(over);
    glow->track();
  }

  void clearDropTargets() {
    const QHash<const QWidget*, QPointer<DropGlow>> lit = glows();
    for (auto it = lit.begin(); it != lit.end(); ++it) {
      // A glow its window already took names a target that may be gone as well.
      if (it.value()) markDropTarget(const_cast<QWidget*>(it.key()), false);
      else glows().remove(it.key());
    }
  }

}  // namespace stencil::support
