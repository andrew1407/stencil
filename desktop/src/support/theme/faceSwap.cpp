#include "faceSwap.hpp"
#include "../skin/silhouette.hpp"
#include "../sheets/solidBorders.hpp"

namespace stencil::gui {

  double faceEaseInCubic(double u) {
    u = std::clamp(u, 0.0, 1.0);
    return u * u * u;
  }

  // The browser's cubic-bezier(0.16, 1, 0.3, 1) in spirit: nearly all the distance up front.
  double faceEaseOutExpo(double u) {
    u = std::clamp(u, 0.0, 1.0);
    return u >= 1.0 ? 1.0 : 1.0 - std::pow(2.0, -10.0 * u);
  }

  // Pure. Both ends are the face at rest and the pivot is invisible; the turn's SIGN
  // flips across the pivot (+115° out, -115° in), which reads as one continuous turn.
  FaceSwapFrame faceSwapFrame(double t) {
    t = std::clamp(t, 0.0, 1.0);
    if (t < FACE_SWAP_PIVOT) {
      const double u = faceEaseInCubic(t / FACE_SWAP_PIVOT);
      return {false, 1.0 - u, FACE_SWAP_TURN_DEG * u,
              1.0 - (1.0 - FACE_SWAP_MIN_SCALE) * u};
    }
    const double u = faceEaseOutExpo((t - FACE_SWAP_PIVOT) / (1.0 - FACE_SWAP_PIVOT));
    return {true, u, -FACE_SWAP_TURN_DEG * (1.0 - u),
            FACE_SWAP_MIN_SCALE + (1.0 - FACE_SWAP_MIN_SCALE) * u};
  }

  // `gap` px of transparent air on the right (FaceSpec::gapPx).
  // A `dead` ink paints the Disabled glyph as the resting one's shape in it.
  QIcon detail::withGap(const QIcon& base, int size, int gap, const QColor& dead) {
    if (base.isNull() || (gap <= 0 && !dead.isValid())) return base;
    const qreal dpr = qApp ? qApp->devicePixelRatio() : qreal(1);
    QIcon padded;   // every mode and state, so a skin's hover glyph survives the gap
    for (const QIcon::Mode mode : {QIcon::Normal, QIcon::Active, QIcon::Selected, QIcon::Disabled})
      for (const QIcon::State state : {QIcon::Off, QIcon::On}) {
        QPixmap out(QSize(int(std::lround((size + gap) * dpr)), int(std::lround(size * dpr))));
        out.setDevicePixelRatio(dpr);
        out.fill(Qt::transparent);
        QPainter p(&out);
        const bool deadInk = mode == QIcon::Disabled && dead.isValid();
        const QPixmap glyph = base.pixmap(QSize(size, size), dpr, deadInk ? QIcon::Normal : mode, state);
        p.drawPixmap(QPointF(0, 0), deadInk ? support::silhouetteOf(glyph, dead) : glyph);
        p.end();
        padded.addPixmap(out, mode, state);
      }
    return padded;
  }

  // rotatedIcon bakes the colour into the SVG and QColor::name() drops alpha, so the
  // fade and the scale are composited here.
  QIcon detail::faceIcon(const FaceSpec& f, const FaceSwapFrame& fr) {
    const int size = std::max(1, f.iconSize);
    const QIcon base = std::abs(fr.deg) < 0.01
                           ? themedIcon(f.glyph, f.glyphColor, size)
                           : rotatedIcon(f.glyph, f.glyphColor, size, fr.deg);
    if (base.isNull()) return base;
    if (fr.alpha >= 0.999 && fr.scale >= 0.999) return withGap(base, size, f.gapPx, f.deadColor);
    const qreal dpr = qApp ? qApp->devicePixelRatio() : qreal(1);
    const QPixmap src = base.pixmap(QSize(size, size), dpr);
    // A frame has one face, so the gap is painted in here: withGap's every mode and state cost 8 rasters a tick.
    const int gap = std::max(0, f.gapPx);
    QPixmap out(gap > 0 ? QSize(int(std::lround((size + gap) * dpr)), int(std::lround(size * dpr))) : src.size());
    out.setDevicePixelRatio(gap > 0 ? dpr : src.devicePixelRatio());
    out.fill(Qt::transparent);
    {
      QPainter p(&out);
      p.setRenderHint(QPainter::SmoothPixmapTransform, true);
      p.setOpacity(std::clamp(fr.alpha, 0.0, 1.0));
      const QPointF c(size / 2.0, size / 2.0);
      p.translate(c);
      p.scale(fr.scale, fr.scale);
      p.translate(-c);
      p.drawPixmap(QPointF(0, 0), src);
    }
    return QIcon(out);   // the rest face's rect: the word never slides into the gap mid-swap
  }

  void repolish(QWidget* w, bool styleChange) {
    if (!w || !w->style()) return;
    w->style()->unpolish(w);
    w->style()->polish(w);
    if (styleChange) {   // a re-polish keeps a cached metric (a QFrame's width, a QMainWindow's separator): the event re-reads it
      QEvent change(QEvent::StyleChange);
      QCoreApplication::sendEvent(w, &change);
    }
    w->update();
  }

  // A widget stylesheet is the only lever over the app-wide `QToolButton[...] { color }`
  // rules; every state is listed so a hover/press mid-swap cannot outrank it.
  // The button's own sheet (its centring padding) with the swap's colour rule on top, never instead.
  QString detail::swapSheet(const QAbstractButton* btn, const QString& rgba) {
    return btn->property(FACE_BASE_SHEET_PROPERTY).toString() +
           QStringLiteral("QToolButton[%1=\"true\"],QToolButton[%1=\"true\"]:hover,"
                          "QToolButton[%1=\"true\"]:pressed,QToolButton[%1=\"true\"]:disabled,"
                          "QPushButton[%1=\"true\"],QPushButton[%1=\"true\"]:hover"
                          "{color:%2;}")
               .arg(QString::fromLatin1(FACE_SWAPPING_PROPERTY), rgba);
  }

  void setFaceBaseSheet(QAbstractButton* btn, const QString& sheet) {
    if (!btn) return;
    btn->setProperty(FACE_BASE_SHEET_PROPERTY, sheet);
    const bool swapping = btn->property(FACE_SWAPPING_PROPERTY).toBool();
    btn->setStyleSheet(stencil::support::solidSheet(swapping ? detail::swapSheet(btn, btn->property(FACE_LABEL_COLOR_PROPERTY).toString())
                                : sheet));
  }

  void detail::setLabelAlpha(QAbstractButton* btn, const QColor& color, double alpha) {
    if (!color.isValid()) return;
    // Quantised: every write re-polishes the widget.
    const double q = std::lround(std::clamp(alpha, 0.0, 1.0) * 50.0) / 50.0;
    const QString rgba = QStringLiteral("rgba(%1,%2,%3,%4)")
                             .arg(color.red())
                             .arg(color.green())
                             .arg(color.blue())
                             .arg(q, 0, 'f', 2);
    const bool already = btn->property(FACE_SWAPPING_PROPERTY).toBool();
    if (already && btn->property(FACE_LABEL_COLOR_PROPERTY).toString() == rgba) return;
    btn->setProperty(FACE_LABEL_COLOR_PROPERTY, rgba);
    btn->setProperty(FACE_SWAPPING_PROPERTY, true);
    btn->setStyleSheet(stencil::support::solidSheet(swapSheet(btn, rgba)));
    // Qt matches property selectors at POLISH time.
    if (!already) repolish(btn);
  }

  void detail::clearLabelAlpha(QAbstractButton* btn) {
    if (!btn->property(FACE_SWAPPING_PROPERTY).toBool()) return;
    btn->setProperty(FACE_SWAPPING_PROPERTY, false);
    btn->setProperty(FACE_LABEL_COLOR_PROPERTY, QString());
    btn->setStyleSheet(stencil::support::solidSheet(btn->property(FACE_BASE_SHEET_PROPERTY).toString()));
    repolish(btn);   // …and the frame that turns it off, for the same reason
  }

  void detail::rememberFace(QAbstractButton* btn, const FaceSpec& f) {
    btn->setProperty(FACE_GLYPH_PROPERTY, f.glyph);
    btn->setProperty(FACE_LABEL_PROPERTY, f.label);
    btn->setProperty(FACE_GLYPH_COLOR_PROPERTY, f.glyphColor);
    btn->setProperty(FACE_TEXT_COLOR_PROPERTY, f.textColor);
    btn->setProperty(FACE_ICON_SIZE_PROPERTY, f.iconSize);
    btn->setProperty(FACE_GAP_PROPERTY, f.gapPx);
    btn->setProperty(FACE_DEAD_COLOR_PROPERTY, f.deadColor);
  }

  // `known` is false the first time, when there is no face to leave from.
  FaceSpec detail::paintedFace(const QAbstractButton* btn, bool* known) {
    FaceSpec f;
    f.glyph = btn->property(FACE_GLYPH_PROPERTY).toString();
    *known = !f.glyph.isEmpty();
    f.label = btn->property(FACE_LABEL_PROPERTY).toString();
    f.glyphColor = btn->property(FACE_GLYPH_COLOR_PROPERTY).value<QColor>();
    f.textColor = btn->property(FACE_TEXT_COLOR_PROPERTY).value<QColor>();
    f.iconSize = btn->property(FACE_ICON_SIZE_PROPERTY).toInt();
    f.gapPx = btn->property(FACE_GAP_PROPERTY).toInt();
    f.deadColor = btn->property(FACE_DEAD_COLOR_PROPERTY).value<QColor>();
    return f;
  }

  void detail::paintFace(QAbstractButton* btn, const FaceSpec& f, const FaceSwapFrame& fr) {
    btn->setIcon(faceIcon(f, fr));
    if (!f.label.isNull()) btn->setText(f.label);
    setLabelAlpha(btn, f.textColor, fr.alpha);
  }

  void detail::settleFace(QAbstractButton* btn, const FaceSpec& f) {
    btn->setIcon(withGap(themedIcon(f.glyph, f.glyphColor, std::max(1, f.iconSize)),
                         std::max(1, f.iconSize), f.gapPx, f.deadColor));
    if (!f.label.isNull()) btn->setText(f.label);
    clearLabelAlpha(btn);
    rememberFace(btn, f);
  }
}  // namespace stencil::gui
