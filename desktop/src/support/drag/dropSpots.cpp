#include "dropSpots.hpp"
#include "dragDust.hpp"
#include "dragOverlays.hpp"
#include "logoStageMotion.hpp"   // headingOfState
#include "motionPrefs.hpp"
#include "../vsync/FramePulse.hpp"
#include <QApplication>
#include <QPainter>
#include <algorithm>
#include <cmath>
#include <QWidget>
#include <memory>
#include <utility>

namespace stencil::support {

  namespace {
    constexpr int CHIP_OFFSET_PX = 12;   // the browser's CHIP_OFFSET_PX (ui/drag/colorDrag.js)

    constexpr int CHIP_PAD_X = 8;   // px either side of the value
    constexpr int CHIP_H = 22;      // px, the colour chip's height

    class ValueChip : public QWidget {
     public:
      ValueChip(QWidget* window, const QString& text, const QString& name) : QWidget(window), text(text) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setObjectName(name);
        resize(fontMetrics().horizontalAdvance(text) + 2 * CHIP_PAD_X, CHIP_H);
        show();
      }

     protected:
      void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF box = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        p.setPen(QPen(palette().color(QPalette::Highlight), 1));
        p.setBrush(palette().color(QPalette::Base));
        p.drawRoundedRect(box, 7, 7);
        p.setPen(palette().color(QPalette::Text));
        p.drawText(rect(), Qt::AlignCenter, text);
      }

     private:
      QString text;
    };

    constexpr double HEADING_EASE = 0.25;   // share of each frame's speed the trail's heading takes (ghost.js SMOOTH)
    constexpr int NEON_PAD = 12;            // px the neon tube's light reaches past the chip

    // The chip's look, over it on the window; its shards fly on a window-wide layer under it.
    class ChipLook : public QWidget {
     public:
      explicit ChipLook(QWidget* chip) : QWidget(chip->window()), chip(chip), look(dragLook()), accent(dragAccent(chip)) {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        if (look == DragLook::MOTES) dust = new ShardLayer(chip->window(), particleStyle());
        last = FramePulse::now();
        at = chip->geometry().center();
        if (look != DragLook::OUTLINE && dragLookMoves()) (ticker = new FrameTicker(this, [this] { tick(); }))->start();
        if (look == DragLook::NEON) show();
        tick();
      }
      ~ChipLook() override { delete dust.data(); }
      int live() const { return dust ? dust->live() : 0; }

     protected:
      void paintEvent(QPaintEvent*) override {
        if (look != DragLook::NEON || !chip) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const double ms = static_cast<double>(FramePulse::now());
        const double beat = ticker ? 0.5 - 0.5 * std::cos(2 * M_PI * ms / NEON_PERIOD_MS) : 1.0;
        paintNeonTube(p, QRectF(rect()).adjusted(NEON_PAD, NEON_PAD, -NEON_PAD, -NEON_PAD), accent, beat, 8);
      }

     private:
      static constexpr double NEON_PERIOD_MS = 1400;   // the ghost's shine beat (css icon/drag.css)
      void tick() {
        if (!chip) return;
        const qint64 now = FramePulse::now();
        const double dt = std::clamp(static_cast<double>(now - last), 1.0, 50.0);
        last = now;
        const QRect g = chip->geometry();
        velocity += ((QPointF(g.center()) - at) * (1000.0 / dt) - velocity) * HEADING_EASE;
        at = g.center();
        if (dust) dust->beat(dt, at, QSizeF(g.size()), headingOfState(velocity.x(), velocity.y()));
        if (look != DragLook::NEON) return;
        setGeometry(g.adjusted(-NEON_PAD, -NEON_PAD, NEON_PAD, NEON_PAD));
        stackUnder(chip);
        update();
      }
      QPointer<QWidget> chip;
      DragLook look;
      QColor accent;
      QPointer<ShardLayer> dust;
      FrameTicker* ticker = nullptr;
      qint64 last = 0;
      QPointF at, velocity;
    };

    struct SpotDrag {
      QPointer<QWidget> chip;
      SpotHover spots;

      void end() {
        spots.hover(-1);
        delete chip.data();
        spots.clear();
      }
    };
  }  // namespace

  int SpotHover::at(const QPoint& global) const {
    for (int i = 0; i < lit.size(); ++i)
      if (lit[i].glow && overSpot(lit[i].glow, global)) return i;
    return -1;
  }

  void SpotHover::hover(int now) {
    if (now == over) return;
    if (over >= 0 && over < lit.size()) {
      const DropSpot& was = lit[over];
      if (was.hide) was.hide();
      if (was.glow) markDropTarget(was.glow, true, false);
    }
    over = now;
    if (now < 0) return;
    if (lit[now].glow) markDropTarget(lit[now].glow, true, true);
    if (lit[now].show) lit[now].show();
  }

  void SpotHover::clear() {
    hover(-1);
    for (const DropSpot& s : std::exchange(lit, {})) {
      if (s.glow) markDropTarget(s.glow, false);
      if (s.transient) delete s.glow.data();
    }
  }

  QList<DropSpot> reachableSpots(const QList<DropSpot>& spots, const QWidget* from) {
    QList<DropSpot> out;
    for (const DropSpot& s : spots) {
      if (spotReachable(s.glow, from)) out << s;
      else if (s.transient) delete s.glow.data();
    }
    return out;
  }

  QWidget* dropZone(QWidget* parent, const QRect& rect) {
    auto* zone = new QWidget(parent);
    zone->setAttribute(Qt::WA_TransparentForMouseEvents);
    zone->setGeometry(rect);
    zone->show();
    return zone;
  }

  QWidget* valueChip(QWidget* window, const QString& text, const QString& name) {
    QWidget* chip = new ValueChip(window, text, name);
    wearGhostLook(chip);
    return chip;
  }

  void wearGhostLook(QWidget* chip) {
    if (!chip || !chip->window()) return;
    auto* look = new ChipLook(chip);
    QObject::connect(chip, &QObject::destroyed, look, [look] { delete look; });
  }

  bool overSpot(const QWidget* glow, const QPoint& global) {
    if (!glow || !glow->rect().contains(glow->mapFromGlobal(global))) return false;
    const QWidget* host = glow->testAttribute(Qt::WA_TransparentForMouseEvents) ? glow->parentWidget() : glow;
    const QWidget* under = QApplication::widgetAt(global);
    return host && under && (under == host || host->isAncestorOf(under));
  }

  bool spotReachable(const QWidget* glow, const QWidget* from) {
    if (!glow || !glow->isVisible() || glow->visibleRegion().isEmpty()) return false;
    return !QApplication::activeModalWidget() || !from || glow->window() == from->window();
  }

  void followPointer(QWidget* chip, const QPoint& global) {
    if (!chip || !chip->parentWidget()) return;
    chip->move(chip->parentWidget()->mapFromGlobal(global) + QPoint(CHIP_OFFSET_PX, CHIP_OFFSET_PX));
    chip->raise();
  }

  IconDragHooks spotDragHooks(QWidget* owner, std::function<std::optional<SpotLift>()> lift) {
    auto st = std::make_shared<SpotDrag>();
    const auto end = [st] { st->end(); };
    IconDragHooks h;
    h.ghost = false;
    h.start = [st, owner, lift, end](const QPoint&, const QPoint& global) {
      std::optional<SpotLift> got = lift();
      if (!got) return false;
      st->chip = got->chip;
      followPointer(st->chip, global);
      st->spots.lit = std::move(got->spots);
      for (const DropSpot& s : st->spots.lit) markDropTarget(s.glow, true);
      // A source gone mid-drag drops and cancels nothing, so its chip and glows go with it.
      if (st->chip) QObject::connect(owner, &QObject::destroyed, st->chip.data(), [end] { end(); });
      return true;
    };
    h.move = [st](const IconDragPoint& p) {
      followPointer(st->chip, p.global);
      st->spots.hover(st->spots.at(p.global));
    };
    h.drop = [st](const IconDragPoint& p) {
      const int i = st->spots.at(p.global);
      const std::function<void()> apply = i >= 0 ? st->spots.lit[i].apply : nullptr;
      st->end();   // the preview leaves first, so the real edit is the one history records
      if (apply) apply();
    };
    h.cancel = end;
    return h;
  }

}  // namespace stencil::support
