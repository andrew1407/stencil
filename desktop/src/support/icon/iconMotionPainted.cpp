#include "iconMotionPainted.hpp"
#include "../skin/SkinLookStrategy.hpp"   // a skin's baked art never moves

namespace stencil::gui {

  PaintedIconMotion::PaintedIconMotion(QWidget* host) : QObject(host), host(host) {}

  void PaintedIconMotion::hover(int slot, const QString& glyph, bool enabled) {
    if (slot == current) return;
    if (current >= 0) leave(current);
    current = slot;
    if (slot < 0 || glyph.isEmpty() || support::motionReduced() || !support::skinTraits().hasIconMotion
        || icm::heldStill(enabled))
      return;
    const IconMotionSpec* spec = iconMotionFor(glyph);
    if (!spec) return;
    Track& t = tracks[slot];
    t.glyph = glyph;
    t.spec = spec;
    if (!t.anim) {
      t.anim = new QVariantAnimation(this);
      connect(t.anim, &QVariantAnimation::valueChanged, this, [this, slot](const QVariant& v) {
        tracks[slot].elapsed = v.toDouble();
        frames.clear();
        if (host) host->update();
      });
      // A spent settle drops back to the rest glyph, as the browser's animation-name does.
      connect(t.anim, &QVariantAnimation::finished, this, [this, slot] {
        Track& done = tracks[slot];
        if (done.spec && !done.spec->hold) done.elapsed = 0;
        frames.clear();
        if (host) host->update();
      });
    }
    if (!spec->hold) t.elapsed = 0;
    run(slot, spec->totalMs);
  }

  void PaintedIconMotion::leave(int slot) {
    auto it = tracks.find(slot);
    if (it == tracks.end() || !it->spec) return;
    if (it->spec->hold) return run(slot, 0);
    it->anim->stop();
    it->elapsed = 0;
    frames.clear();
    if (host) host->update();
  }

  // Linear: the shaping lives per part, in the pose's own easings.
  void PaintedIconMotion::run(int slot, double target) {
    Track& t = tracks[slot];
    t.anim->stop();
    t.anim->setStartValue(t.elapsed);
    t.anim->setEndValue(target);
    t.anim->setDuration(std::max(1, support::motionMs(int(std::abs(target - t.elapsed)))));
    t.anim->start();
  }

  QPixmap PaintedIconMotion::pixmap(int slot, const QString& glyph, const QColor& color, int size, QIcon::Mode mode,
                                    QIcon::State state) const {
    const auto it = tracks.constFind(slot);
    if (it == tracks.constEnd() || it->elapsed <= 0 || it->glyph != glyph || !it->spec)
      return themedIcon(glyph, color, size).pixmap(QSize(size, size), mode, state);
    const QString key = QStringLiteral("%1|%2|%3").arg(slot).arg(color.rgba()).arg(size);
    auto hit = frames.constFind(key);
    if (hit != frames.constEnd()) return *hit;
    const QString posed = iconMotionMarkup(glyph, *it->spec, it->elapsed);
    const QPixmap px = iconFromMarkup(posed, color, size, 0, /*withDisabled=*/false).pixmap(size, size);
    frames.insert(key, px);
    return px;
  }

}  // namespace stencil::gui
