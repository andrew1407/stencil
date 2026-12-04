#include "IncognitoOverlay.hpp"
#include "motionPrefs.hpp"
#include "theme.hpp"
#include "../../support/genie/neonControl.hpp"   // glowLine, flareAt

#include <QEasingCurve>
#include <QEvent>
#include <QPainter>
#include <QRegion>
#include <QVariantAnimation>

#include <algorithm>
#include <cmath>

namespace stencil::gui {

  IncognitoOverlay::IncognitoOverlay(QWidget* viewport) : QWidget(viewport) {
    // Click-through, non-focusable; WA_NoSystemBackground lets the canvas show through.
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setAttribute(Qt::WA_TranslucentBackground);
    setFocusPolicy(Qt::NoFocus);
    if (viewport) viewport->installEventFilter(this);
    fitToParent();
    hide();
  }

  IncognitoOverlay::EdgeLengths IncognitoOverlay::edgeLengths(double ms, bool drawing,
                                                             const EdgeLengths& from) {
    const QEasingCurve ease(QEasingCurve::OutCubic);   // browser: ease-out
    const double to = drawing ? 1.0 : 0.0;
    EdgeLengths out{};
    for (int e = 0; e < 4; ++e) {
      // ON runs top, right, bottom, left; OFF mirrors the delays, so the last edge drawn goes first.
      const int slot = drawing ? e : 3 - e;
      const double u = std::clamp((ms - slot * STAGGER_MS) / EDGE_MS, 0.0, 1.0);
      out[e] = from[e] + (to - from[e]) * ease.valueForProgress(u);
    }
    return out;
  }

  QPainterPath IncognitoOverlay::framePath(const QRectF& box, const EdgeLengths& len) {
    QPainterPath path;
    if (box.isEmpty()) return path;
    const qreal w = box.width(), h = box.height();
    const auto run = [&len](int e) { return std::clamp(len[e], 0.0, 1.0); };
    // One run per edge from the corner it starts at, never a growing perimeter: length is what
    // animates, so the dash pattern is REVEALED along each axis instead of smeared.
    if (run(0) > 0.0) { path.moveTo(box.topLeft());     path.lineTo(box.left() + w * run(0), box.top()); }
    if (run(1) > 0.0) { path.moveTo(box.topRight());    path.lineTo(box.right(), box.top() + h * run(1)); }
    if (run(2) > 0.0) { path.moveTo(box.bottomRight()); path.lineTo(box.right() - w * run(2), box.bottom()); }
    if (run(3) > 0.0) { path.moveTo(box.bottomLeft());  path.lineTo(box.left(), box.bottom() - h * run(3)); }
    return path;
  }

  void IncognitoOverlay::setActive(bool on) {
    if (active == on) return;
    active = on;
    if (on) {
      fitToParent();
      raise();  // stay above the canvas sibling
      show();
    }
    if (!anim) {
      anim = new QVariantAnimation(this);
      anim->setDuration(DRAW_MS);
      anim->setStartValue(0.0);
      anim->setEndValue(double(DRAW_MS));   // linear: each edge carries its own easing
      connect(anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        edges = edgeLengths(v.toDouble(), active, from);
        updateFrame();
      });
      // Hide only once the frame has finished retracting.
      connect(anim, &QVariantAnimation::finished, this, [this] { if (!active) hide(); });
    }
    anim->stop();
    if (beam) beam->stop();
    beaming = false;
    from = edges;   // a flip mid-flight carries on from where each edge stands
    if (support::isNeonMotion() && !support::motionReduced()) { startBeam(); return; }
    if (support::motionReduced()) {
      edges.fill(on ? 1.0 : 0.0);
      if (!on) hide();
      update();
      return;
    }
    anim->setDuration(support::motionMs(DRAW_MS));
    anim->start();
    update();
  }

  std::pair<double, double> IncognitoOverlay::beamSpan(bool on, double t) {
    const double s = support::genie::light::ease(t);
    return on ? std::pair{0.0, s} : std::pair{s, 1.0};
  }

  QVector<QRectF> IncognitoOverlay::spanRects(const QSizeF& box, double a, double b, double band) {
    const double w = box.width(), h = box.height(), d = std::min({band, w / 2, h / 2});
    QVector<QRectF> out;
    const auto lit = [&](double e0, double len, auto rect) {
      const double lo = std::max(a, e0) - e0, hi = std::min(b, e0 + len) - e0;
      if (hi > lo) out.push_back(rect(lo, hi));
    };
    lit(0, w, [&](double lo, double hi) { return QRectF(lo, 0, hi - lo, d); });
    lit(w, h, [&](double lo, double hi) { return QRectF(w - d, lo, d, hi - lo); });
    lit(w + h, w, [&](double lo, double hi) { return QRectF(w - hi, h - d, hi - lo, d); });
    lit(2 * w + h, h, [&](double lo, double hi) { return QRectF(0, h - hi, d, hi - lo); });
    return out;
  }

  // Browser: a 3px dashed frame, accent 0 9px / transparent 9px 16px. Qt's dash pattern is in PEN WIDTHS, so the
  // browser's pixel run divides by the width.
  QPen IncognitoOverlay::framePen(const QColor& accent) {
    QPen pen(accent);
    pen.setWidth(PEN_PX);
    pen.setStyle(Qt::CustomDashLine);
    pen.setDashPattern({DASH_ON_PX / PEN_PX, DASH_OFF_PX / PEN_PX});
    pen.setCapStyle(Qt::FlatCap);
    return pen;
  }

  double IncognitoOverlay::getLit() const {
    if (!beaming) return getProgress();
    const auto [a, b] = beamSpan(active, beamT);
    return b - a;
  }

  void IncognitoOverlay::startBeam() {
    if (!beam) {
      beam = new QVariantAnimation(this);
      beam->setStartValue(0.0);
      beam->setEndValue(1.0);
      connect(beam, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { beamT = v.toDouble(); updateFrame(); });
      connect(beam, &QVariantAnimation::finished, this, [this] { beaming = false; if (!active) hide(); update(); });
    }
    // The edges stand where the beam leaves them, for a later flip in another mode.
    edges.fill(active ? 1.0 : 0.0);
    beaming = true;
    beamT = 0.0;
    show();
    raise();
    beam->setDuration(support::motionMs(incognitoBeam::tune().ms));
    beam->start();
    update();
  }

  void IncognitoOverlay::holdBeamAt(bool on, double t) {
    if (beam) beam->stop();
    active = on;
    fitToParent();
    edges.fill(on ? 1.0 : 0.0);
    beaming = true;
    beamT = std::clamp(t, 0.0, 1.0);
    show();
    update();
  }

  // The beam's glowing trail and hot head at `share` of the way round the frame's centre line `box`.
  void IncognitoOverlay::paintBeamHead(QPainter& p, const QRectF& box, double share) const {
    const double w = box.width(), h = box.height(), total = 2 * (w + h), head = share * total;
    const auto& k = incognitoBeam::tune();
    const double fade = 1 - support::genie::light::ease((beamT - k.fadeAt) / (1 - k.fadeAt));
    if (!(fade > 0 && head > 0 && head < total)) return;
    const auto at = [&](double d) {
      if (d <= w) return QPointF(box.left() + d, box.top());
      if (d <= w + h) return QPointF(box.right(), box.top() + d - w);
      if (d <= 2 * w + h) return QPointF(box.right() - (d - w - h), box.bottom());
      return QPointF(box.left(), box.bottom() - (d - 2 * w - h));
    };
    const double tail = std::max(0.0, head - k.trailPx);
    QVector<QPointF> trail{at(tail)};
    for (const double c : {w, w + h, 2 * w + h}) if (c > tail && c < head) trail.push_back(at(c));
    trail.push_back(at(head));
    p.save();
    p.setCompositionMode(QPainter::CompositionMode_Plus);
    support::genie::glowLine(p, trail, accent, fade, {{10.0, 0.12}, {5.0, 0.3}, {2.2, 0.85}}, 1.0);
    support::genie::flareAt(p, at(head), accent, k.headPx * 2.2, 0.55 * fade);
    support::genie::flareAt(p, at(head), accent, k.headPx, fade);
    p.restore();
  }

  void IncognitoOverlay::setTheme(bool dark, const QString& accentKey) {
    this->dark = dark;
    this->accentKey = accentKey;
    accent = QColor();   // invalid = read from the palette at the next paint
    if (active) update();
  }

  // Only the band the frame and the beam's light stand in, px in from each edge: the lit strips, or the head's haze
  // (2.2 × its radius) and the trail's 10px glow, halved, about the frame's centre line; 2px of antialiasing.
  void IncognitoOverlay::updateFrame() {
    const auto& k = incognitoBeam::tune();
    const int m = int(std::ceil(std::max(k.bandPx, PEN_PX / 2.0 + std::max(k.headPx * 2.2, 5.0)))) + 2;
    update(QRegion(rect()) - rect().adjusted(m, m, -m, -m));
  }

  void IncognitoOverlay::fitToParent() {
    if (parentWidget()) setGeometry(parentWidget()->rect());
  }

  bool IncognitoOverlay::eventFilter(QObject* watched, QEvent* event) {
    if (watched == parentWidget() && event->type() == QEvent::Resize) {
      fitToParent();
      if (active) { raise(); update(); }
    }
    return QWidget::eventFilter(watched, event);
  }

  void IncognitoOverlay::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    if (!accent.isValid()) accent = themePalette(dark, accentKey).accent;
    p.setPen(framePen(accent));
    p.setBrush(Qt::NoBrush);
    const QRectF box = frameBox(QRectF(rect()));
    if (!beaming) { p.drawPath(framePath(box, edges)); return; }
    // The settled frame itself, shown only along the lit span: its dashes cannot differ from the frame left behind.
    const double total = 2.0 * (width() + height());
    const auto [a, b] = beamSpan(active, beamT);
    QPainterPath lit;
    lit.setFillRule(Qt::WindingFill);   // the strips overlap at the corners
    for (const QRectF& r : spanRects(QSizeF(size()), a * total, b * total)) lit.addRect(r);
    p.save();
    p.setClipPath(lit);
    p.drawPath(framePath(box, {1.0, 1.0, 1.0, 1.0}));
    p.restore();
    paintBeamHead(p, box, active ? b : a);
  }

}
