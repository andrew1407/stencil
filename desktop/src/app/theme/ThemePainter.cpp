// The theme's small restyling passes: the drop hint, the view toggles, the Image Size bar, the logo pixmap
// and the manual light/dark toggle. A skin's own answers come through support/skin/SkinLookStrategy.hpp; the browser
// draws its S-mark in toolbar.js.
#include "MainWindow.hpp"
#include "windowSheets.hpp"
#include "ThemePainter.hpp"
#include "../setup/DropHintFold.hpp"
#include "iconSet.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "../../support/skinPrefs.hpp"
#include "../../support/vice/icons.hpp"
#include "../../support/vice/inks.hpp"
#include "theme.hpp"
#include "tipContent.hpp"

#include <QCheckBox>
#include <QLayout>
#include <QDockWidget>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>

namespace stencil::gui {

  // px retrowave's tall neon caps and its bulb ride up, so the words share their middle (backdrop.css .drop-hint).
  constexpr int RW_HINT_LIFT = 2;

  namespace {
    QImage blankAt(const QSize& logical, qreal dpr) {
      QImage out(qRound(logical.width() * dpr), qRound(logical.height() * dpr), QImage::Format_ARGB32_Premultiplied);
      out.fill(Qt::transparent);
      out.setDevicePixelRatio(dpr);
      return out;
    }

    // The caps and their plus as ONE picture: Qt breaks before any inline image, so caps apart split as ⌘ + | V.
    QString oneCombo(const QString& combo, int lift, qreal dpr) {
      const auto [img, size] = comboKeycapsImage(combo, currentPalette(), ON_MAC, 1.0, lift, dpr);
      return size.isEmpty() ? QString() : inlineImgHtml(img, size, combo, KEYCAP_CLASS);
    }

    // The bulb inline before the first word (browser .drop-hint-icon), 6px from it; `lift` px of air below rides it up.
    QString lampImg(const QPixmap& bulb, qreal dpr, int lift) {
      constexpr int PX = 14, GAP = 6;
      QImage out = blankAt(QSize(PX + GAP, PX + 2 * lift), dpr);
      QPainter p(&out);
      p.drawPixmap(QRectF(0, 0, PX, PX), bulb, QRectF(bulb.rect()));
      p.end();
      return inlineImgHtml(out, QSize(PX + GAP, PX + 2 * lift), QString());
    }
  }  // namespace

  // The paste combo as KEYCAPS in this platform's glyphs (browser twin: mainContent.js pasteKeys).
  // The caps are painted pictures holding literal colours, so this re-runs on every theme change.
  void ThemePainter::refreshDropHint() {
    if (!w.tools.dropHintText) return;
    const QString combo =
        QKeySequence(w.keys.value("paste", "Ctrl+V")).toString(QKeySequence::NativeText);
    const qreal dpr = w.devicePixelRatioF();
    const int lift = support::isRetrowave() ? RW_HINT_LIFT : 0;
    // vice ground.css: the bulb's sheen burns yellow; retrowave backdrop.css: the tube does.
    const QPixmap bulb = support::isVice() ? support::viceIconPixmap("lightbulb", 14, dpr, 0, support::VICE_BULB_SHEEN, true)
        : themedIcon("lightbulb", support::isRetrowave() ? QColor(0xff, 0xd9, 0x3d) : currentPalette().textMuted, 14).pixmap(QSize(14, 14), dpr);
    // The combo word-joined to the last word (U+2060 at 1px, so its fallback face's taller line lifts nothing).
    // vice ground.css: letter-spacing .06em of 13px.
    const QString joiner = QStringLiteral("<span style=\"font-size:1px;\">&#x2060;</span>");
    const QString spaced = support::isVice() ? QStringLiteral(" style=\"letter-spacing: 0.78px;\"") : QString();
    w.tools.dropHintText->setText(
        QString("<div%2>%4Drag &amp; drop an <b>image</b> or <b>.json</b> anywhere on the window — or paste an image "
                "with&nbsp;%3%1</div>")
            .arg(oneCombo(combo, lift, dpr), spaced, joiner, lampImg(bulb, dpr, lift)));
    if (w.tools.dropHintFold) w.tools.dropHintFold->refresh();   // new words or a new face: re-measure the fit
  }

  // theme.cpp's QSS draws a wider indicator than Qt's default, and applying it re-polishes the
  // floor away; numbers are the QSS's (16px + 1px border a side + 7px spacing) — keep in step.
  void ThemePainter::sizeViewToggles() {
    for (QCheckBox* box : {w.tools.showPointsCheck, w.tools.showLinesCheck}) {
      if (!box) continue;
      // Through the stylesheet so it reaches sizeHint (setMinimumWidth does not).
      box->setStyleSheet(support::viewToggleSheet());
      for (QWidget* p = box->parentWidget(); p && p != &w; p = p->parentWidget()) {
        if (!p->layout()) continue;
        p->layout()->invalidate();
        p->layout()->activate();
      }
    }
  }

  // A muted grey reads as disabled on the skin's face, so there the line takes the window's ink.
  void ThemePainter::restyleImageSizeInfo() {
    if (!w.tools.imageSizeInfo) return;
    const QString ink = support::skinTraits().isInfoInkMuted ? QStringLiteral("#9aa0a8")
                        : support::isVice() ? (support::skinDark() ? support::viceTokensNow().money.name() : QStringLiteral("#0b5a2c"))   // ground.css #image-info: the HUD's money green, darker on the sea
                        : themePalette(w.painted.dark, w.settings.accentColor).textMain.name();
    w.tools.imageSizeInfo->setStyleSheet(support::imageSizeInfoSheet(ink));
  }

  void ThemePainter::syncImageInfoDockHeight() {
    if (!w.tools.imageInfoDock || !w.tools.imageInfoHost) return;
    // The host's cached item hint for the bar predates the label height reserveImageInfoHeight
    // just set, and a bar that is not yet shown never re-announces it on its own.
    if (w.tools.imageInfoBar) w.tools.imageInfoBar->updateGeometry();
    w.tools.imageInfoDock->setFixedHeight(w.tools.imageInfoHost->sizeHint().height());
  }

  // Mini S-mark logo, a QPainter port of the browser's app-logo SVG (toolbar.js); only the frame tracks the accent.
  QPixmap ThemePainter::makeLogoPixmap(int size) const {
    // At LEAST 2x: devicePixelRatioF() often reports 1 before the window is on its Retina screen, and a 1x pixmap in a 2x button draws at HALF size.
    const qreal dpr = qMax(w.devicePixelRatioF(), 2.0);
    // Under a skin the mark is the skin's own art; only its ring takes the accent, as the frame below does.
    if (const auto art = support::skinLook().logoArt(accentPrimary(w.settings.accentColor), w.painted.dark)) {
      const QPixmap drawn = iconFromMarkup(art->svg, art->ink, size, dpr).pixmap(QSize(size, size), dpr);
      if (!support::isRetrowave()) return drawn;
      QPixmap pm(drawn.size());   // the art's clipPath (its floor's rays) is past Qt's SVG: its tile clips them
      pm.setDevicePixelRatio(dpr);
      pm.fill(Qt::transparent);
      QPainter p(&pm);
      p.setRenderHint(QPainter::Antialiasing);
      const double u = size / 64.0;   // the art's viewBox is 0..64, its tile 2..62 at radius 13
      QPainterPath tile;
      tile.addRoundedRect(QRectF(2 * u, 2 * u, 60 * u, 60 * u), 13 * u, 13 * u);
      p.setClipPath(tile);
      p.drawPixmap(0, 0, drawn);
      return pm;
    }
    static const QColor PLATE("#2b2f3a"), WELL("#3a3f4b"), MARK("#FFFF00"), OUTLINE("#000000"), DEFAULT_ACCENT(DEFAULT_ACCENT_HEX);
    QPixmap pm(qRound(size * dpr), qRound(size * dpr));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    const double u = size / 64.0;   // browser viewBox is 0..64
    QColor accent = accentPrimary(w.settings.accentColor);
    if (!accent.isValid()) accent = DEFAULT_ACCENT;
    p.setPen(Qt::NoPen);
    p.setBrush(PLATE);
    p.drawRoundedRect(QRectF(2 * u, 2 * u, 60 * u, 60 * u), 13 * u, 13 * u);
    QPen frame(accent);
    frame.setWidthF(2.5 * u);
    p.setPen(frame);
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(2.75 * u, 2.75 * u, 58.5 * u, 58.5 * u), 12.25 * u, 12.25 * u);
    p.setPen(Qt::NoPen);
    p.setBrush(WELL);
    p.drawRoundedRect(QRectF(12 * u, 12 * u, 40 * u, 40 * u), 4 * u, 4 * u);
    const QPointF pts[7] = {QPointF(44 * u, 20 * u), QPointF(32 * u, 16 * u), QPointF(20 * u, 24 * u),
                            QPointF(32 * u, 32 * u), QPointF(44 * u, 40 * u), QPointF(32 * u, 48 * u),
                            QPointF(20 * u, 44 * u)};
    QPen line(MARK);
    line.setWidthF(3.5 * u);
    line.setCapStyle(Qt::RoundCap);
    line.setJoinStyle(Qt::RoundJoin);
    p.setPen(line);
    p.setBrush(Qt::NoBrush);
    p.drawPolyline(pts, 7);
    p.setBrush(MARK);
    p.setPen(QPen(OUTLINE, 1.25 * u));
    for (const auto& pt : pts) p.drawEllipse(pt, 2.6 * u, 2.6 * u);
    return pm;
  }

  // A manual toggle stops following the OS (browser behaviour).
  void ThemePainter::toggleTheme() {
    // One flip at a time: a second press mid-wipe tears the two palettes across each other. The
    // press is dropped until the wipe ends.
    if (w.painted.swapping()) return;
    // Relative to what is PAINTED: a skin may be forcing a theme the stored mode does not say.
    support::clearForcedDark();
    w.settings.themeMode = w.painted.dark ? "light" : "dark";
    w.applySettings(w.settings, true);
  }

  bool ThemePainter::paintingDark() const {
    return support::forcedDark().value_or(resolveDark(w.settings.themeMode));
  }

}  // namespace stencil::gui
