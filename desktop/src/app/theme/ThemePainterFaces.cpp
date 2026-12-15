#include "MainWindow.hpp"
#include "ThemePainter.hpp"
#include "toolbarMetrics.hpp"
#include "CanvasWidget.hpp"
#include "../../support/theme/faceSwap.hpp"
#include "../../support/skinPrefs.hpp"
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
    if (sysDark == appDark || !hooks.settings->nativeMenuBar) return;
    const QColor menuCol = themePalette(sysDark, hooks.settings->accentColor).textMain;
    const int s = TOOL_ICON;
    for (auto it = hooks.painted->iconNames.constBegin(); it != hooks.painted->iconNames.constEnd(); ++it) {
      if (it.key()) it.key()->setIcon(themedIcon(it.value(), menuCol, s));
    }
    // After the actions, since a QToolButton mirrors its default action's icon on every change.
    for (QToolButton* b : w.findChildren<QToolButton*>()) {
      QAction* a = b->defaultAction();
      if (!a) continue;
      // A toggle that paints its own face (support/theme/faceSwap.hpp) is re-synced below; its glyph
      // colour is its state.
      if (b->property(FACE_GLYPH_PROPERTY).isValid()) continue;
      const auto name = hooks.painted->iconNames.constFind(a);
      if (name != hooks.painted->iconNames.constEnd()) {
        const QColor ink = hooks.toolButtonIconColor(a, appIconColor, b);
        // The skin's own lens art first, as styleDangerToolButtons paints it: creed's cream and pale red.
        const QIcon lens = support::skinLook().toolIcon(name.value(), hooks.tools->dangerIcons.contains(a), s, b->devicePixelRatioF());
        b->setIcon(lens.isNull() ? themedIcon(name.value(), ink, s) : lens);
      }
    }
    syncDrawToggleFace(hooks.canvas() && hooks.canvas()->getIsDrawing(), false);
#else
    Q_UNUSED(appDark);
    Q_UNUSED(appIconColor);
#endif
  }

  bool ThemePainter::menuIconsRetinted() const {
#ifdef Q_OS_MACOS
    return hooks.settings->nativeMenuBar && systemPrefersDark() != resolveDark(hooks.settings->themeMode);
#else
    return false;
#endif
  }

  void ThemePainter::appInkFor(QMenu& menu) {
    if (!menuIconsRetinted()) return;
    for (QAction* a : menu.actions()) {
      if (a->menu()) appInkFor(*a->menu());
      const auto name = hooks.painted->iconNames.constFind(a);
      if (name != hooks.painted->iconNames.constEnd())
        a->setIcon(themedIcon(name.value(), hooks.painted->iconColor, TOOL_ICON));
    }
  }

  void ThemePainter::restoreMenuInk() {
    if (menuIconsRetinted()) retintMenuIconsForSystem(resolveDark(hooks.settings->themeMode), hooks.painted->iconColor);
  }

  // A skin's tile words: its ink, lit on its bar (on, or under the pointer); the swap keeps them so.
  static std::optional<QColor> tileWord(const QAbstractButton* btn, bool on) {
    using Ink = support::SkinLookStrategy::Ink;
    const QColor ink = support::skinLook().ink(on || btn->underMouse() ? Ink::TILE_WORDS_LIT : Ink::TILE_WORDS, support::skinDark());
    if (!ink.isValid()) return std::nullopt;
    return ink;
  }

  // A dead key's glyph in its words' ink (the sheet's :disabled colour), as the browser's currentColor draws it.
  static QColor deadInk(const QAbstractButton* btn) {
    return support::skinLook().ownsDeadGlyphs() ? QColor() : btn->palette().color(QPalette::Disabled, QPalette::ButtonText);
  }

  // Start ▶ / Stop ■: the functional half lands at once, the face and accent state cross over
  // through the shared swap. Browser: #draw-toggle / .active.
  void ThemePainter::syncDrawToggleFace(bool drawing, bool animate) {
    if (!hooks.tools->startDrawBtn || !hooks.acts->startDraw || !hooks.acts->stopDraw) return;
    QAction* want = drawing ? hooks.acts->stopDraw : hooks.acts->startDraw;
    const bool flipped = hooks.tools->startDrawBtn->defaultAction() != want;
    // A swap already heading for this face owns the button until it lands.
    if (!flipped && animate && faceSwapping(hooks.tools->startDrawBtn)) return;
    if (flipped) hooks.tools->startDrawBtn->setDefaultAction(want);   // icon/tooltip/enabled/click target
    const Palette pal = themePalette(paintingDark(), hooks.settings->accentColor);
    FaceSpec face;
    face.glyph = drawing ? QStringLiteral("stop") : QStringLiteral("play");
    face.label = want->iconText();   // the short toolbar word; the menus keep the long one
    face.iconSize = TOOL_ICON;
    face.gapPx = FACE_ICON_GAP;   // air between glyph and word (see toolbarMetrics.hpp)
    // Idle: the theme's own ink, the accent outline says draw toggle; running: the fill's own ink.
    const QColor key = support::skinLook().keyGlyph(hooks.tools->startDrawBtn);
    if (!drawing) face.glyphColor = key.isValid() ? key : pal.textMain;
    else face.glyphColor = support::skinTraits().hasGlassToggles ? support::skinGlass().onGel : pal.onAccent;
    face.textColor = tileWord(hooks.tools->startDrawBtn, drawing).value_or(face.glyphColor);
    face.deadColor = deadInk(hooks.tools->startDrawBtn);
    // The fill flip hides at the swap's pivot; it sets the state, so a superseded swap can be
    // dropped.
    // The new word is centred at the pivot too, while no label shows, so the text never jumps.
    auto applyFill = [this, drawing, label = face.label] {
      hooks.tools->startDrawBtn->setProperty("drawToggle", drawing ? QStringLiteral("on")
                                                       : QStringLiteral("idle"));
      centreFaceLabel(hooks.tools->startDrawBtn, FACE_PAD_X_PX, label);
      hooks.tools->startDrawBtn->style()->unpolish(hooks.tools->startDrawBtn);
      hooks.tools->startDrawBtn->style()->polish(hooks.tools->startDrawBtn);
    };
    swapFace(hooks.tools->startDrawBtn, face, applyFill, animate && flipped ? FACE_SWAP_MS : 0);
  }

  // Line ✎ / Rect ▭: the same swap with a permanent accent fill, like the browser's bare
  // `<button>` #draw-mode-toggle. Port of drawingApp.js syncDrawModeUI.
  void ThemePainter::syncDrawModeFace(bool rect, bool animate) {
    if (!hooks.tools->drawModeBtn) return;
    FaceSpec face;
    // Siblings from the shared canon (common/config/icons.json), so they carry the motion
    // hooks too.
    face.glyph = rect ? QStringLiteral("rect") : QStringLiteral("line");
    face.label = rect ? QStringLiteral("Rect") : QStringLiteral("Line");
    face.iconSize = 16;   // a touch under TOOL_ICON: this glyph reads heavier than the rest
    face.gapPx = FACE_ICON_GAP;   // …and the same air before the word as its twin
    const Palette pal = themePalette(paintingDark(), hooks.settings->accentColor);
    face.glyphColor = support::skinTraits().hasGlassToggles ? pal.textMain : pal.onAccent;
    face.textColor = tileWord(hooks.tools->drawModeBtn, false).value_or(face.glyphColor);
    face.deadColor = deadInk(hooks.tools->drawModeBtn);
    setTipBase(hooks.tools->drawModeBtn, rect ? "Drawing mode: Rectangle (click to switch to Line)"
                                  : "Drawing mode: Line (click to switch to Rectangle)");
    const bool flipped =
        hooks.tools->drawModeBtn->property(FACE_LABEL_PROPERTY).toString() != face.label;
    auto centre = [this, label = face.label] { centreFaceLabel(hooks.tools->drawModeBtn, FACE_PAD_X_PX, label); };
    swapFace(hooks.tools->drawModeBtn, face, centre, animate && flipped ? FACE_SWAP_MS : 0);
  }
}  // namespace stencil::gui

