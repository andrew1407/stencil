#include "MainWindow.hpp"
#include "ThemePainter.hpp"
#include "toolbarMetrics.hpp"
#include "CanvasWidget.hpp"
#include "../../support/theme/faceSwap.hpp"
#include "../../support/skinPrefs.hpp"
#include "../../support/vice/inks.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "theme.hpp"
#include "tipContent.hpp"

#include <optional>

// MainWindow's theming: the menu-bar tint and the two Draw toggle faces.

namespace stencil::gui {
  // macOS renders the menu bar in the system appearance: re-tint the actions for it and push app-
  // themed icons back onto the buttons.
  void ThemePainter::retintMenuIconsForSystem(bool appDark, const QColor& appIconColor) {
#ifdef Q_OS_MACOS
    const bool sysDark = systemPrefersDark();
    // Nothing to reconcile; an in-window bar is drawn in the app's theme like any other menu.
    if (sysDark == appDark || !w.settings.nativeMenuBar) return;
    const QColor menuCol = themePalette(sysDark, w.settings.accentColor).textMain;
    const int s = TOOL_ICON;
    for (auto it = w.painted.iconNames.constBegin(); it != w.painted.iconNames.constEnd(); ++it) {
      if (it.key()) it.key()->setIcon(themedIcon(it.value(), menuCol, s));
    }
    // After the actions, since a QToolButton mirrors its default action's icon on every change.
    for (QToolButton* b : w.findChildren<QToolButton*>()) {
      QAction* a = b->defaultAction();
      if (!a) continue;
      // A toggle that paints its own face (support/theme/faceSwap.hpp) is re-synced below; its glyph
      // colour is its state.
      if (b->property(FACE_GLYPH_PROPERTY).isValid()) continue;
      const auto name = w.painted.iconNames.constFind(a);
      if (name != w.painted.iconNames.constEnd()) {
        const QColor ink = w.toolButtonIconColor(a, appIconColor);
        b->setIcon(themedIcon(name.value(), ink, s));
      }
    }
    syncDrawToggleFace(w.canvas && w.canvas->getIsDrawing(), false);
#else
    Q_UNUSED(appDark);
    Q_UNUSED(appIconColor);
#endif
  }

  bool ThemePainter::menuIconsRetinted() const {
#ifdef Q_OS_MACOS
    return w.settings.nativeMenuBar && systemPrefersDark() != resolveDark(w.settings.themeMode);
#else
    return false;
#endif
  }

  void ThemePainter::appInkFor(QMenu& menu) {
    if (!menuIconsRetinted()) return;
    for (QAction* a : menu.actions()) {
      if (a->menu()) appInkFor(*a->menu());
      const auto name = w.painted.iconNames.constFind(a);
      if (name != w.painted.iconNames.constEnd())
        a->setIcon(themedIcon(name.value(), w.painted.iconColor, TOOL_ICON));
    }
  }

  void ThemePainter::restoreMenuInk() {
    if (menuIconsRetinted()) retintMenuIconsForSystem(resolveDark(w.settings.themeMode), w.painted.iconColor);
  }

  // vice tiles.qss: a tile's words are ink, pink on the green bar (on, or under the pointer); the swap keeps them so.
  static std::optional<QColor> viceWord(const QAbstractButton* btn, bool on) {
    if (!support::isVice()) return std::nullopt;
    const support::ViceTokens& t = support::viceTokensNow();
    return on || btn->underMouse() ? t.pink : t.ink;
  }

  // Start ▶ / Stop ■: the functional half lands at once, the face and accent state cross over
  // through the shared swap. Browser: #draw-toggle / .active.
  void ThemePainter::syncDrawToggleFace(bool drawing, bool animate) {
    if (!w.tools.startDrawBtn || !w.acts.startDraw || !w.acts.stopDraw) return;
    QAction* want = drawing ? w.acts.stopDraw : w.acts.startDraw;
    const bool flipped = w.tools.startDrawBtn->defaultAction() != want;
    // A swap already heading for this face owns the button until it lands.
    if (!flipped && animate && faceSwapping(w.tools.startDrawBtn)) return;
    if (flipped) w.tools.startDrawBtn->setDefaultAction(want);   // icon/tooltip/enabled/click target
    const Palette pal = themePalette(paintingDark(), w.settings.accentColor);
    FaceSpec face;
    face.glyph = drawing ? QStringLiteral("stop") : QStringLiteral("play");
    face.label = want->iconText();   // the short toolbar word; the menus keep the long one
    face.iconSize = TOOL_ICON;
    face.gapPx = FACE_ICON_GAP;   // air between glyph and word (see toolbarMetrics.hpp)
    // Idle: the theme's own ink, the accent outline says draw toggle; running: the fill's own ink.
    if (!drawing) face.glyphColor = pal.textMain;
    else face.glyphColor = support::skinTraits().hasGlassToggles ? support::skinGlass().onGel : pal.onAccent;
    face.textColor = viceWord(w.tools.startDrawBtn, drawing).value_or(face.glyphColor);
    // The fill flip hides at the swap's pivot; it sets the state, so a superseded swap can be
    // dropped.
    // The new word is centred at the pivot too, while no label shows, so the text never jumps.
    auto applyFill = [this, drawing, label = face.label] {
      w.tools.startDrawBtn->setProperty("drawToggle", drawing ? QStringLiteral("on")
                                                       : QStringLiteral("idle"));
      centreFaceLabel(w.tools.startDrawBtn, FACE_PAD_X_PX, label);
      w.tools.startDrawBtn->style()->unpolish(w.tools.startDrawBtn);
      w.tools.startDrawBtn->style()->polish(w.tools.startDrawBtn);
    };
    swapFace(w.tools.startDrawBtn, face, applyFill, animate && flipped ? FACE_SWAP_MS : 0);
  }

  // Line ✎ / Rect ▭: the same swap with a permanent accent fill, like the browser's bare
  // `<button>` #draw-mode-toggle. Port of drawingApp.js syncDrawModeUI.
  void ThemePainter::syncDrawModeFace(bool rect, bool animate) {
    if (!w.tools.drawModeBtn) return;
    FaceSpec face;
    // Siblings from the shared canon (common/config/icons.json), so they carry the motion
    // hooks too.
    face.glyph = rect ? QStringLiteral("rect") : QStringLiteral("line");
    face.label = rect ? QStringLiteral("Rect") : QStringLiteral("Line");
    face.iconSize = 16;   // a touch under TOOL_ICON: this glyph reads heavier than the rest
    face.gapPx = FACE_ICON_GAP;   // …and the same air before the word as its twin
    const Palette pal = themePalette(paintingDark(), w.settings.accentColor);
    face.glyphColor = support::skinTraits().hasGlassToggles ? pal.textMain : pal.onAccent;
    face.textColor = viceWord(w.tools.drawModeBtn, false).value_or(face.glyphColor);
    setTipBase(w.tools.drawModeBtn, rect ? "Drawing mode: Rectangle (click to switch to Line)"
                                  : "Drawing mode: Line (click to switch to Rectangle)");
    const bool flipped =
        w.tools.drawModeBtn->property(FACE_LABEL_PROPERTY).toString() != face.label;
    auto centre = [this, label = face.label] { centreFaceLabel(w.tools.drawModeBtn, FACE_PAD_X_PX, label); };
    swapFace(w.tools.drawModeBtn, face, centre, animate && flipped ? FACE_SWAP_MS : 0);
  }
}  // namespace stencil::gui

