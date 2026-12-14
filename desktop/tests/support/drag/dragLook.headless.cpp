// The drag's look per motion mode (support/drag dragLook, dropGlow, dust/dragDust): the ring, shards or neon each
// mode lights a target and dresses the ghost in, held still under None and STENCIL_NO_ANIM, and every overlay and
// frame-clock step gone once the drag ends by a drop, Escape or its source's deletion.
#include "iconDragParts.hpp"
#include "dragOverlays.hpp"
#include "dragDust.hpp"
#include "dropGlow.hpp"
#include "motionPrefs.hpp"
#include "vsync/FramePulse.hpp"

#include <QImage>
#include <QTest>
#include <functional>

namespace {
  struct Look {
    int maxAlpha = 0;
    bool whiteCore = false;   // a lit pixel near white: a neon tube's core
    int accentLike = 0;       // pixels within reach of the particle accent's hue
  };

  Look lookOf(QWidget* w, const QRect& area = QRect()) {   // `area`: that part of `w` alone
    const QRect part = area.isValid() ? area : w->rect();
    QImage img(part.size(), QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    w->render(&img, QPoint(), QRegion(part), QWidget::DrawChildren);
    Look l;
    const QColor accent = particleAccent();
    for (int y = 0; y < img.height(); ++y)
      for (int x = 0; x < img.width(); ++x) {
        const QColor c = img.pixelColor(x, y);
        l.maxAlpha = std::max(l.maxAlpha, c.alpha());
        l.whiteCore = l.whiteCore || (c.alpha() > 110 && c.lightness() > 180);
        l.accentLike += c.alpha() > 60 && std::abs(c.hslHue() - accent.hslHue()) < 30 && c.hslSaturation() > 60;
      }
    return l;
  }

  template <class T> T* overlayOf(QWidget& window) {
    for (QObject* o : window.children())
      if (auto* t = dynamic_cast<T*>(o)) return t;
    return nullptr;
  }

  int pulse() { return FramePulse::instance().size(); }
  void settle() { QTest::qWait(80); }   // a few beats: a dead owner's step leaves the pulse on its next one

  // A drag from a fresh source over `target`, lit available by the move hook; `body` runs mid-drag, `end` ends it.
  void dragCase(QWidget& window, QWidget* target, const std::function<void(QPushButton*)>& body,
                const std::function<void(QPushButton*)>& end) {
    auto* source = new QPushButton(QStringLiteral("Fit"), &window);
    source->setGeometry(20, 20, 60, 28);
    source->show();
    IconDragHooks hooks;
    hooks.move = [target](const IconDragPoint&) { markDropTarget(target, true); };
    hooks.drop = [](const IconDragPoint&) { clearDropTargets(); };
    hooks.cancel = [] { clearDropTargets(); };
    installIconDrag(source, hooks);
    press(source, QPoint(30, 14));
    drag(source, source->mapFrom(&window, QPoint(120, 200)));
    body(source);
    end(source);
    QApplication::processEvents();
    QApplication::processEvents();
    delete source;
  }

  void dropAway(QPushButton* source) {
    release(source, source->mapFrom(source->window(), QPoint(300, 240)));
  }
}  // namespace

int main(int argc, char** argv) {
  qunsetenv("STENCIL_NO_ANIM");
  QApplication app(argc, argv);
  {   // wear.js lightGhost: a grey face 24% toward red, a black glyph a hot core of 35% red on white, glowing
    QPixmap face(40, 28);
    face.fill(QColor(128, 128, 128));
    {
      QPainter p(&face);
      p.fillRect(QRect(14, 8, 12, 12), Qt::black);
    }
    const LitGhost g = lightGhost(face, QColor(255, 0, 0), 10);
    const QImage f = g.face.toImage();
    const QColor faceAt(f.pixel(2, 2)), coreAt(f.pixel(20, 14));
    check(std::abs(faceAt.red() - 158) <= 2 && std::abs(faceAt.green() - 97) <= 2, "the face 24% toward the drag accent");
    check(coreAt.red() == 255 && std::abs(coreAt.green() - 166) <= 2, "…the glyph a core of 35% accent on white");
    check(!g.glowNear.isNull() && g.glowFar.width() == 60 && qAlpha(g.glowFar.toImage().pixel(30 + 9, 24)) > 0,
          "…glowing round it, past its own edge");
    QPixmap plain(40, 28);
    plain.fill(QColor(128, 128, 128));
    check(lightGhost(plain, Qt::red, 10).glyph.isNull(), "a face with no glyph is only tinted");
  }
  dustOnOffscreen() = true;
  QWidget window;
  window.resize(420, 300);
  window.show();
  auto* target = new QPushButton(QStringLiteral("+"), &window);
  target->setGeometry(220, 120, 60, 28);
  target->show();
  const int baseline = pulse();

  struct Mode { MotionMode mode; DragLook look; const char* name; };
  for (const Mode m : {Mode{MotionMode::PARTICLES, DragLook::MOTES, "particles"}, Mode{MotionMode::WATER, DragLook::MOTES, "water"},
                       Mode{MotionMode::FIRE, DragLook::MOTES, "fire"}, Mode{MotionMode::NEON, DragLook::NEON, "neon"},
                       Mode{MotionMode::SLIDE, DragLook::OUTLINE, "slide"},
                       Mode{MotionMode::TRANSITION, DragLook::OUTLINE, "transition"}}) {
    setMotionMode(m.mode);
    std::printf("-- %s\n", m.name);
    dragCase(window, target, [&](QPushButton* source) {
      DragGhost* ghost = overlayOf<DragGhost>(window);
      DropGlow* glow = overlayOf<DropGlow>(window);
      check(ghost && ghost->getLook() == m.look && ghost->isAnimated(), "the ghost wears the mode's look, on the frame clock");
      check(ghost && ghost->isLit(), "…lit while lifted: its glyph a hot core");
      check(glow && glow->getLook() == m.look, "…and so does the lit target");
      if (!ghost || !glow) return;
      check(glow->isAnimated() == (m.look != DragLook::OUTLINE), "a target's shards fly and a neon rim pulses; a ring waits");
      QTest::qWait(120);
      check(dropGlowsBeating() == glow->isAnimated(), "…the glows' one clock beating only for a moving look");
      const Look l = lookOf(glow);
      if (m.look == DragLook::OUTLINE) check(l.maxAlpha >= 185, "an available target's ring is a clear border, not a faint haze");
      int shardInk = 0;   // its shards fly on a window-wide layer: read round the glow
      for (QWidget* w : window.findChildren<QWidget*>())
        if (dynamic_cast<ShardLayer*>(w)) shardInk += lookOf(w, glow->geometry()).accentLike;
      if (m.look == DragLook::MOTES) check(shardInk >= 10, "shards in the accent fly round it");
      if (m.look == DragLook::NEON) check(l.maxAlpha >= 150, "a neon rim frames it, pulsing");
      for (int i = 1; i <= 10; ++i) {
        drag(source, source->mapFrom(&window, QPoint(120 + 9 * i, 200 - 4 * i)));
        QTest::qWait(16);
      }
      if (m.look == DragLook::MOTES) {
        check(ghost->dustLive() > 0, "moving, the ghost throws a trail of shards");
        QTest::qWait(200);
        check(ghost->dustLive() > 0, "…held still, it bursts them on every side");
      } else {
        check(ghost->dustLive() == 0, "no other look carries dust");
      }
      const int available = glow->shardsLive();
      markDropTarget(target, true, true);
      check(glow->isAnimated() == (m.look != DragLook::OUTLINE), "…and goes on under the pointer");
      if (m.look == DragLook::MOTES) {
        QTest::qWait(300);
        check(glow->shardsLive() > available, "…and a hovered target throws more shards than an available one");
      } else if (m.look == DragLook::OUTLINE) {
        check(lookOf(glow).maxAlpha >= l.maxAlpha, "…and the hovered look is no dimmer than the available one");
      } else {
        check(lookOf(glow).whiteCore, "…and the hovered neon rim keeps its core lit");
      }
      check(pulse() > baseline, "the drag's looks step on the shared pulse");
      setMotionMode(m.mode == MotionMode::NEON ? MotionMode::FIRE : MotionMode::NEON);
      check(ghost->getLook() == m.look, "a mode changed mid-drag leaves this drag's look alone");
      setMotionMode(m.mode);
    }, dropAway);
    check(!overlayOf<DragGhost>(window) && !overlayOf<DropGlow>(window), "dropped, the ghost and the glow are gone");
    settle();
    check(pulse() == baseline && !dropGlowsBeating(), "…and the pulse is back to its subscribers before the drag");
  }

  // Escape and a source deleted mid-drag end the dust as a drop does.
  setMotionMode(MotionMode::PARTICLES);
  dragCase(window, target, [&](QPushButton*) {
    check(pulse() > baseline, "a dust drag is on the pulse");
    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&window, &esc);
  }, [](QPushButton*) {});
  check(!overlayOf<DragGhost>(window) && !overlayOf<DropGlow>(window), "Escaped, its overlays go");
  settle();
  check(pulse() == baseline, "…and its steps leave the pulse");
  {
    auto* doomed = new QPushButton(QStringLiteral("Fit"), &window);
    doomed->setGeometry(20, 60, 60, 28);
    doomed->show();
    IconDragHooks hooks;
    hooks.move = [target](const IconDragPoint&) { markDropTarget(target, true); };
    installIconDrag(doomed, hooks);
    press(doomed, QPoint(30, 14));
    drag(doomed, doomed->mapFrom(&window, QPoint(150, 220)));
    QTest::qWait(40);
    check(overlayOf<DragGhost>(window) && pulse() > baseline, "a dust drag whose source will go");
    delete doomed;
    QApplication::processEvents();
    check(!overlayOf<DragGhost>(window) && !overlayOf<DropGlow>(window), "a source deleted mid-drag takes its overlays");
    settle();
    check(pulse() == baseline && !dropGlowsBeating(), "…and every step it put on the pulse");
  }

  // Still looks: None, and STENCIL_NO_ANIM under any mode, step nothing on the pulse.
  struct Still { MotionMode mode; bool noAnim; DragLook look; const char* name; };
  for (const Still s : {Still{MotionMode::NONE, false, DragLook::OUTLINE, "none"},
                        Still{MotionMode::PARTICLES, true, DragLook::OUTLINE, "particles, STENCIL_NO_ANIM"},
                        Still{MotionMode::NEON, true, DragLook::NEON, "neon, STENCIL_NO_ANIM"}}) {
    std::printf("-- %s\n", s.name);
    setMotionMode(s.mode);
    if (s.noAnim) qputenv("STENCIL_NO_ANIM", "1");
    dragCase(window, target, [&](QPushButton* source) {
      markDropTarget(target, true, true);
      drag(source, source->mapFrom(&window, QPoint(160, 180)));
      QTest::qWait(40);
      DragGhost* ghost = overlayOf<DragGhost>(window);
      DropGlow* glow = overlayOf<DropGlow>(window);
      check(ghost && ghost->getLook() == s.look && !ghost->isAnimated() && ghost->dustLive() == 0,
            "the ghost wears a still look, with no dust");
      check(glow && glow->getLook() == s.look && !glow->isAnimated(), "…and so does the target under the pointer");
      check(pulse() == baseline, "…nothing steps on the pulse");
      if (glow) check(lookOf(glow).maxAlpha >= 200, "…its border still clear");
    }, dropAway);
    qunsetenv("STENCIL_NO_ANIM");
    check(!overlayOf<DragGhost>(window) && !overlayOf<DropGlow>(window), "dropped, nothing is left");
  }

  return failures ? 1 : 0;
}
