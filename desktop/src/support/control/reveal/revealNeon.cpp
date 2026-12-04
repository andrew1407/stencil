#include "revealNeon.hpp"
#include "controlReveal.hpp"   // REVEAL_FX_PROPERTY

#include "../../motionPrefs.hpp"
#include "../../uiTimings.hpp"   // cubicBezier
#include "../../vsync/FramePulse.hpp"

#include <QAbstractSpinBox>
#include <QComboBox>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPointer>
#include <QTextEdit>
#include <utility>

namespace stencil::gui {

  namespace {
    using support::genie::light::clamp01;
    using support::genie::light::ease;

    // Glow room round the box (px), as the browser's PAD_PX.
    constexpr int PAD_PX = 14;
    // How much of a part shows from its left, and how opaque, at `t` of the play.
    struct Wipe { double shown, opacity; };

    // The browser's wipe keyframes over the play: in, shut then open by 60% of it from 0.4 opacity; out, a dip to 0.35
    // and back over its first 30%, then cut away from the right as it fades.
    Wipe wipeAt(double u, bool on) {
      if (on) {
        if (u < 0) return {0, 0};
        const double k = clamp01(u / 0.6);
        return {k, 0.4 + 0.6 * k};
      }
      if (u <= 0) return {1, 1};
      const double op = u < 0.15 ? 1 - 0.65 * u / 0.15 : u < 0.3 ? 0.35 + 0.65 * (u - 0.15) / 0.15 : 1 - clamp01((u - 0.3) / 0.7);
      return {1 - clamp01(u), op};
    }

    class NeonRevealLight : public QWidget {
     public:
      NeonRevealLight(QWidget* host, QWidget* group, QWidget* from, bool on, int ms, const QPixmap& shot,
                      const QSize& natural, QVector<QRect> parts, std::function<void()> done)
          : QWidget(host), host(host), group(group), from(from), on(on), ms(std::max(1, ms)), shot(shot),
            natural(natural), parts(std::move(parts)), done(std::move(done)), accent(support::particleAccent()) {
        setObjectName(QString::fromLatin1(REVEAL_NEON_OBJECT_NAME));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        led = this->from && !this->parts.isEmpty();
        whole = group && group->property(NEON_WHOLE_PROPERTY).toBool();
        if (!led) this->parts = {QRect(QPoint(), natural)};
        place();
        raise();
        show();
        clock.start();
        ticker = new support::FrameTicker(this, [this] { step(); });
        ticker->start();
      }

     protected:
      void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.translate(-pos());
        const QRect g = groupBox();
        paintParts(p, g);
        // A round control names its own corner (`neonRadius`, browser radiusOf: its border radius), else 5.
        const QVariant own = group ? group->property("neonRadius") : QVariant();
        if (!led) paintRevealNeon(p, QRectF(rimBox(g)), on, t, accent, own.isValid() ? own.toDouble() : 5.0);
        else for (const QRect& part : parts) paintRevealNeon(p, QRectF(part.translated(g.topLeft())), on, t, accent);
      }

     private:
      // Where the group stands now (it rides the toolbar's re-wrap), at the size it was photographed.
      QRect groupBox() const {
        if (group) last = group->mapTo(host, QPoint(0, 0));
        return QRect(last, natural);
      }
      // The rim: the group's slot as it slides inside its photographed box, or a badge's whole content box.
      QRect rimBox(const QRect& g) const {
        if (!group || group->height() < 2) return g;
        QRect r = neonRimBox(g, group->width(), group->contentsMargins(), whole);
        if (!whole) r.setHeight(std::min(group->height(), g.height()));
        return r;
      }
      QRect sourceBox() const { return from ? QRect(from->mapTo(host, QPoint(0, 0)), from->size()) : QRect(); }

      void place() {
        QRect box = groupBox();
        if (led) box = box.united(sourceBox());
        const QRect want = box.adjusted(-PAD_PX, -PAD_PX, PAD_PX, PAD_PX);
        if (geometry() != want) setGeometry(want);
      }

      void step() {
        t = clamp01(clock.nsecsElapsed() / 1e6 / ms);
        if (!group || t >= 1.0) {
          ticker->stop();
          hide();
          deleteLater();
          if (group && done) std::exchange(done, nullptr)();
          return;
        }
        place();
        const QRect rim = led ? told : rimBox(groupBox());
        if (rim != told) setProperty(NEON_RIM_PROPERTY, told = rim);
        update();
      }

      // Each part's picture wiped in or cut away, inside the group's slot.
      void paintParts(QPainter& p, const QRect& g) {
        const QRect slot = group ? QRect(g.topLeft(), QSize(std::min(group->width(), g.width()), g.height())) : g;
        const qreal dpr = shot.devicePixelRatio();
        const Wipe w = wipeAt(t, on);   // every part wipes over the whole play
        if (w.shown <= 0 || w.opacity <= 0) return;
        for (int i = 0; i < parts.size(); ++i) {
          const QRect r = parts[i].translated(g.topLeft());
          p.save();
          p.setClipRect(slot.intersected(QRect(r.left(), r.top(), int(std::ceil(r.width() * w.shown)), r.height())));
          p.setOpacity(w.opacity);
          const QRect& s = parts[i];
          p.drawPixmap(QRectF(r), shot, QRectF(s.x() * dpr, s.y() * dpr, s.width() * dpr, s.height() * dpr));
          p.restore();
        }
      }

      QWidget* host;
      QPointer<QWidget> group, from;
      bool on;
      int ms;
      QPixmap shot;
      QSize natural;
      QVector<QRect> parts;   // group-local: the fields a led light rims, or the whole group
      bool led = false;       // led out of its opener: each field's own rim at once, the light reaching back to it
      bool whole = false;     // NEON_WHOLE_PROPERTY as the group had it when the light began
      QRect told;             // the rim NEON_RIM_PROPERTY holds: written as it changes, never per frame
      std::function<void()> done;
      QColor accent;
      QElapsedTimer clock;
      support::FrameTicker* ticker = nullptr;
      mutable QPoint last;
      double t = 0.0;
    };
  }  // namespace

  QEasingCurve neonGrowEase() { return support::cubicBezier(0.1, 0.9, 0.2, 1.0); }
  QEasingCurve neonFoldEase() { return support::cubicBezier(0.9, 0.0, 1.0, 0.4); }

  QVector<QRect> neonFieldsOf(QWidget* group) {
    QVector<QRect> out;
    if (!group) return out;
    for (QWidget* c : group->findChildren<QWidget*>()) {
      const QWidget* up = c->parentWidget();
      const bool inner = qobject_cast<const QAbstractSpinBox*>(up) || qobject_cast<const QComboBox*>(up);
      const bool field = (qobject_cast<QLineEdit*>(c) && !inner) || qobject_cast<QAbstractSpinBox*>(c)
                         || qobject_cast<QComboBox*>(c) || qobject_cast<QTextEdit*>(c) || qobject_cast<QPlainTextEdit*>(c);
      if (field && c->isVisibleTo(group) && c->width() > 0) out.push_back(QRect(c->mapTo(group, QPoint(0, 0)), c->size()));
    }
    std::sort(out.begin(), out.end(), [](const QRect& a, const QRect& b) { return a.left() < b.left(); });
    return out;
  }

  bool playNeonReveal(QWidget* group, bool on, int ms, const QPixmap& shot, const QRect& at,
                      const QVector<QRect>& fields, QWidget* from, std::function<void()> done) {
    QWidget* host = group ? group->window() : nullptr;
    if (!host || !host->isVisible() || shot.isNull() || at.width() < 6 || at.height() < 6) return false;
    delete group->property(REVEAL_FX_PROPERTY).value<QObject*>();   // one light per group: a quick in-and-out never traces twice
    auto* light = new NeonRevealLight(host, group, from, on, support::motionMs(ms), shot, at.size(),
                                      from ? fields : QVector<QRect>{}, std::move(done));
    // settleReveal ends it: a newer reveal of the group takes over from where this one stands.
    group->setProperty(REVEAL_FX_PROPERTY, QVariant::fromValue<QObject*>(light));
    QObject::connect(light, &QObject::destroyed, group, [group, light] {
      if (group->property(REVEAL_FX_PROPERTY).value<QObject*>() == light) group->setProperty(REVEAL_FX_PROPERTY, QVariant());
    });
    return true;
  }

}  // namespace stencil::gui
