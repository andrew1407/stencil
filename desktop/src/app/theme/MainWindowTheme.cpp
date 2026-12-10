// MainWindow's theming: applyTheme() and the restyling passes that follow a theme, accent or skin change, each
// tint read off one palette built for the pass; the skin's answers come through the installed look strategy.
// Browser twin: ui/bindings/theme.js and the sessions under ui/skin/. ThemePainter reaches the window through
// themeSeam() below.
#include "MainWindow.hpp"
#include "SiblingWindows.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "../../support/skin/skinMetrics.hpp"
#include "../../support/skin/skinFont.hpp"
#include "../../support/retrowave/tokens.hpp"
#include "../../support/vice/icons.hpp"
#include "../../support/vice/inks.hpp"
#include "../../support/skinPrefs.hpp"
#include "ProjectTitleController.hpp"
#include "ChatSessionController.hpp"
#include "ChatFullscreen.hpp"
#include "ToastStack.hpp"
#include "toolbarMetrics.hpp"
#include "CanvasWidget.hpp"
#include "CanvasTooltip.hpp"
#include "../../support/sheets/windowSheets.hpp"
#include "../../support/dockGrip.hpp"
#include "DropZonesOverlay.hpp"
#include "ChatMenuPanel.hpp"
#include "ScriptMenuPanel.hpp"
#include "iconSet.hpp"
#include "IncognitoOverlay.hpp"
#include "LogoHoverFx.hpp"
#include "Notifications.hpp"
#include "SelectionPanel.hpp"
#include "SelectedLineBar.hpp"
#include "theme.hpp"
#include "PillScrollBars.hpp"
#include "tipContent.hpp"
#include "../../support/motionPrefs.hpp"
#include "../../support/dust/ThemeSwapOverlay.hpp"
#include "../../support/modal/ModalBackdrop.hpp"

#include <QComboBox>
#include <QCursor>
#include <QScrollArea>
#include <QToolButton>

namespace stencil::gui {

  namespace {
    struct AppLook {
      bool dark = false;
      support::Skin skin = support::Skin::DEFAULT;
      QString accent;
      QString sheet;
    };

    // `isFresh`: a window's first paint re-polishes the widgets it built before it, whatever is applied.
    void restyleAppOnce(bool dark, const QString& accent, bool isFresh) {
      static AppLook applied;
      const support::Skin skin = support::skin();
      if (!isFresh && !applied.sheet.isEmpty() && applied.dark == dark && applied.skin == skin &&
          applied.accent == accent && qApp->styleSheet() == applied.sheet)
        return;
      QString sheet = support::skinLook().stylesheet(dark, accent);
      if (sheet.isEmpty()) sheet = buildStylesheet(dark, accent);
      applied = AppLook{dark, skin, accent, sheet};
      qApp->setPalette(buildQPalette(dark, accent));
      qApp->setStyleSheet(applied.sheet);
    }
  }  // namespace

  void MainWindow::applyTheme(bool keyed) {
    const bool dark = parts.theme.paintingDark();
    const QString accent = settings.accentColor;
    support::setSkinDark(dark);   // before any icon is asked for: the skin's art has two faces
    support::wearBodyFont();
    support::applySkinMetrics(editor);
    // What the palette pass paints from; the macOS menu retint also reads the menu bar and theme mode.
    const QString passKey = QStringLiteral("%1|%2|%3|%4|%5").arg(int(dark)).arg(accent).arg(int(support::skin()))
                                .arg(int(settings.nativeMenuBar)).arg(settings.themeMode);
    if (keyed && painted.done && passKey == painted.passKey && !painted.swapping()) {
      const Palette pal = themePalette(dark, accent);
      parts.theme.restyleSettingsLook(pal, support::skinLook().iconInk(pal, dark));
      return;
    }
    painted.passKey = passKey;
    // A real palette change gets the browser's flood-from-the-centre wipe. Never under reduced
    // motion, and never while one is in flight - stacking snapshots tore the window.
    const bool paletteMoved = dark != painted.dark || accent != painted.accent;
    // Under CLI mode the stage paints the Zig console's own wipe, so no flood goes over it.
    const bool swapping = painted.done && !support::motionReduced() && !painted.swapping() && paletteMoved &&
                          !painted.silent && !parts.console.cliModeOn();
    // Start the wipe at the icon that owns the change, as the browser blooms from its toggle; the
    // cursor may be up at the menu bar.
    ThemeSwapOverlay* wipe = nullptr;
    QList<QPointer<ThemeSwapOverlay>> wipes;
    if (swapping) {
      const bool themeFlipped = dark != painted.dark;
      QWidget* anchor = themeFlipped ? buttonForAction(acts.theme) : nullptr;
      if (!anchor) anchor = tools.logoBtn;
      QPoint origin(-1, -1);
      if (anchor && anchor->isVisible())
        origin = anchor->mapTo(this, anchor->rect().center());
      else {
        const QPoint c = mapFromGlobal(QCursor::pos());   // last resort: the pointer
        if (rect().contains(c)) origin = c;
      }
      // Its open dialogs too; an accent alone pours from the top; the wake takes the palette being erased, read first.
      const Palette old = themePalette(painted.dark, painted.accent);
      wipes = ThemeSwapOverlay::captureWindows(this, origin, old.accent, old.textKey, painted.dark, !themeFlipped);
      painted.wipe = wipe = wipes.value(0);
    }
    // The global re-polish depends only on (dark, accent); keyed off paletteMoved, not `swapping`:
    // a change mid-wipe skips the wipe but must still restyle.
    const bool isFresh = !painted.done;
    const bool restyleApp = isFresh || paletteMoved;
    painted.done = true;
    painted.dark = dark;
    painted.accent = accent;
    // Application level so menus, popups and native chrome are themed too; a widget-level sheet
    // left the menubar unthemed on Fedora. Once per look app-wide: a sibling's echo finds it applied.
    if (restyleApp) restyleAppOnce(dark, accent, isFresh);
    // Tooltips are rich text with literal colours (tipContent.hpp), re-taken from the palette on
    // every swap.
    const Palette pal = themePalette(dark, accent);   // built once for the pass: every tint below reads it
    setTooltipPalette(pal);
    if (overlays.tooltip) overlays.tooltip->restyle();   // the canvas readout follows the skin
    const auto [first, second] = support::skinLook().particleStops(accentPrimary(accent), pal, dark);
    support::setParticlePalette(first, second, dark);
    // An open accent popover keeps its ✓ on the applied accent, whichever route moved it.
    parts.theme.remarkAccentPopover();
    // Scrollbar thumbs are painted pills (support/control/PillScrollBars.hpp); a stylesheet cannot round
    // or accent them.
    // Retrowave's are tubes: the edge colour ringed in the neon, all neon under the pointer, over the deep track.
    const support::SkinLookStrategy::ThumbInk thumb = support::skinLook().thumbInk();
    ScrollBarPill::setTube(thumb.tubeGround, thumb.tubeRing);
    ScrollBarPill::setColors(thumb.rest.isValid() ? thumb.rest : canvasScrollThumb(dark),
                             thumb.hot.isValid() ? thumb.hot : canvasScrollThumbHover(dark, accent));
    canvas->setDark(dark);
    canvas->setAccent(accent);
    overlays.incognito->setTheme(dark, accent);
    if (overlays.dropZones) overlays.dropZones->setColors(pal.accent, pal.textKey, pal.textMuted, pal.bgContainer);
    parts.console.onThemeApplied();
    if (parts.dockChrome.panelGrip || parts.dockChrome.chatEdge) {
      const support::SkinLookStrategy::GripInk grip = support::skinLook().gripInk(pal, dark);
      if (parts.dockChrome.panelGrip) parts.dockChrome.panelGrip->setColors(grip.rest, grip.lit);
      if (parts.dockChrome.chatEdge) parts.dockChrome.chatEdge->setColors(grip.rest, grip.lit);
    }
    acts.theme->setText(dark ? "Light Theme" : "Dark Theme");

    const QColor iconCol = support::skinLook().iconInk(pal, dark);
    parts.theme.styleActionIcons(dark, iconCol);
    // styleActionIcons() reset the copy/save glyphs; re-apply the split-compare override on top.
    parts.exportMenus.syncSplitCopyDownloadSlot();
    parts.theme.retintMenuIconsForSystem(dark, iconCol);
    // A row's ✕ is red, or under a neon skin lit like every glyph (browser tiles.css: the coord table's buttons in --rw-c).
    if (selPanel) selPanel->restyleIcons(iconCol, support::skinTraits().hasNeonGlyphs ? iconCol : pal.danger);
    if (selectedLineBar) selectedLineBar->restyleIcons(iconCol);
    parts.theme.restyleSettingsLook(pal, iconCol);
    const QColor menuInk = support::skinTraits().hasNeonGlyphs ? iconCol : QColor();   // tiles.css: menu glyphs lit too
    if (chatDock) chatDock->restyleIcons(pal, menuInk);
    if (parts.fullscreen.state.chat) parts.fullscreen.state.chat->restyle(pal);
    if (chatSession->chatMenuPanel)
      asChatMenu(chatSession->chatMenuPanel)->restyle(pal, menuInk);
    if (ctxMenu.scriptPanel)
      asScriptMenu(ctxMenu.scriptPanel)->restyle(pal);
    if (tools.logoBtn) tools.logoBtn->setIcon(QIcon(parts.theme.makeLogoPixmap(HEADER_LOGO)));   // frame tracks the accent colour
    if (tools.logoFx) asLogoFx(tools.logoFx)->themeChanged();   // mid-hover accent cycle: fx keeps the pixels
    if (notify)
      notify->toasts()->setColors(pal.accent, pal.danger);

    // Settings' live accent/theme rows restyle a window its modal backdrop froze on open; with
    // nothing moved, re-photographing it only made the blurred backdrop blink.
    if (restyleApp)
      support::ModalBackdrop::retakeOn(this, wipe ? QList<QWidget*>{wipe} : QList<QWidget*>{});

    for (const QPointer<ThemeSwapOverlay>& fx : wipes) if (fx) fx->start();
  }

  // A toolbar glyph takes its ground's on-colour (theme.hpp onAccentInk, or white on danger red).
  QColor MainWindow::toolButtonIconColor(QAction* act, const QColor& normal, const QToolButton* b) const {
    if (support::skinTraits().hasGlassToggles)   // glass carries the ink, a lit toggle's gel its own (qss/aqua/chrome.qss)
      return act && act->isChecked() && act->isEnabled() ? support::skinGlass().onGel : normal;
    if (support::skinTraits().hasNeonGlyphs)
      return tools.dangerIcons.contains(act) ? themePalette(resolveDark(settings.themeMode), settings.accentColor).danger : normal;
    if (!b)
      for (const QToolButton* each : findChildren<QToolButton*>())
        if (each->defaultAction() == act) { b = each; break; }
    if (b && b->defaultAction() == act) {
      const QString fill = b->property("toolFill").toString();
      // A ghost toggle takes the accent's ink only while it is ON (qss/app/toolButtons.qss toolGhostBox:checked).
      const bool litGhost = b->property("toolGhostBox").toBool() && act->isChecked() && act->isEnabled();
      if (fill == QLatin1String("danger")) return QColor(Qt::white);
      if (!fill.isEmpty() || litGhost) return themePalette(resolveDark(settings.themeMode), settings.accentColor).onAccent;
    }
    return tools.dangerIcons.contains(act) ? QColor(Qt::white) : normal;
  }

  ThemePainter::Hooks MainWindow::themeSeam() {
    ThemePainter::Hooks h;
    h.acts = &acts;
    h.ctxMenu = &ctxMenu;
    h.keys = &keys;
    h.nameBar = &nameBar;
    h.painted = &painted;
    h.projectHost = &projectHost;
    h.settings = &settings;
    h.tools = &tools;
    h.units = &units;
    h.chatDockHost = &parts.chatDockHost;
    h.fullscreen = &parts.fullscreen;
    h.popover = &parts.popover;
    h.sourceOpener = &parts.sourceOpener;
    h.styleControls = &parts.styleControls;
    h.tearingDown = [this] { return tearingDown; };
    h.canvas = [this] { return canvas; }, h.scroll = [this] { return scroll; };
    h.projectTitle = [this] { return projectTitle.get(); };
    h.applyImageFilter = [this](const QString& mode, bool asUndoStep) { applyImageFilter(mode, asUndoStep); };
    h.applySettings = [this](const Settings& s, bool persist) { applySettings(s, persist); };
    h.applyTheme = [this](bool keyed) { applyTheme(keyed); };
    h.execMaybePopover = [this](QDialog& dlg, QAction* opener) { return execMaybePopover(dlg, opener); };
    h.fitToWindow = [this] { fitToWindow(); };
    h.playImageArrival = [this] { playImageArrival(); };
    h.positionOverlayArrows = [this] { positionOverlayArrows(); };
    h.refreshActions = [this] { refreshActions(); };
    h.toolButtonIconColor = [this](QAction* a, const QColor& n, const QToolButton* b) { return toolButtonIconColor(a, n, b); };
    h.dressSiblings = [this](bool isOn) {
      for (MainWindow* other : SiblingWindows::windows()) if (other != this) other->parts.theme.dressWindow(isOn);
    };
    h.updateColorSwatch = [this](QToolButton* btn, const QColor& color) { updateColorSwatch(btn, color); };
    return h;
  }
}  // namespace stencil::gui
