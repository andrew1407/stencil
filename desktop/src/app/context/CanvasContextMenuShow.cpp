#include "MainWindow.hpp"
#include "CanvasContextMenu.hpp"
#include "ChatSessionController.hpp"
#include "StayOpenMenu.hpp"
#include "CanvasWidget.hpp"
#include "MenuHotkeys.hpp"
#include "menuIconColumn.hpp"
#include "menuReveal.hpp"
#include "MenuShimmer.hpp"
#include "RemoteSession.hpp"
#include "iconSet.hpp"
#include "ThemePainter.hpp"
#include "copyProjectMenu.hpp"
#include <QTimer>

// The canvas context menu tree (contextMenu.js parity).

namespace stencil::gui {

  namespace {
    // browser #ctx-close-project, after Fullscreen: only while a project is open here, local or a server's.
    void addCloseProjectAndRule(QMenu& menu, bool projectOpen, QAction* close) {
      if (projectOpen) menu.addAction(close);
      menu.addSeparator();
    }

    // The shared actions wear the system's menu-bar ink on macOS (ThemePainter::retintMenuIconsForSystem);
    // this menu is drawn in the app's theme, so they take the app's ink while it is open.
    struct AppInkWhileOpen {
      ThemePainter& theme;
      AppInkWhileOpen(ThemePainter& t, QMenu& menu) : theme(t) { theme.appInkFor(menu); }
      ~AppInkWhileOpen() { theme.restoreMenuInk(); }
    };
  }  // namespace

  void CanvasContextMenu::showContextMenu(const QPoint& globalPos) {
    // No image, no menu — the single gate for all three ways in (contextMenu.js `if (!app.image) return`).
    if (!hooks.canvas() || !hooks.canvas()->hasImage()) return;
    hooks.ctxMenu->menuAt = globalPos;
    syncContextActions();

    // Order mirrors contextMenu.js inner() (~5-108). StayOpenMenu keeps a hosted checkbox/radio click from closing it.
    StayOpenMenu menu(&w);

    // Rebuilt per right-click, so the icons are applied in the current theme's colour.
    const int subIcon = 18;
    // Nested submenus pass their own immediate parent so the dust grows from the right row.
    auto subMenuIn = [&](QMenu& parent, const char* icon, const QString& title) -> StayOpenMenu* {
      auto* m = new StayOpenMenu(title, &parent);
      QAction* a = parent.addMenu(m);
      a->setIcon(themedIcon(QString::fromLatin1(icon), hooks.painted->iconColor, subIcon));
      // The same particle dust the top menu plays, on the same slower clock.
      support::revealSubmenu(*m, parent, *a, support::CONTEXT_MENU_DUST_MS);
      return m;
    };
    auto subMenu = [&](const char* icon, const QString& title) -> StayOpenMenu* {
      return subMenuIn(menu, icon, title);
    };
    // An opener row cannot carry a real shortcut (that would TRIGGER the row it opens); show the hint via the same "\t"
    // column Qt renders real shortcuts with, formatted natively (⌘/⌥/⇧) so it lines up with the rest.
    auto hintTab = [](QAction* a) -> QString {
      if (!a || a->shortcut().isEmpty()) return QString();
      return QStringLiteral("\t") + a->shortcut().toString(QKeySequence::NativeText);
    };

    // Browser order: Fit FIRST, then Image/Layout, then Fullscreen.
    menu.addAction(hooks.acts->fit);

    // An unavailable action is OMITTED, not greyed — the menu is rebuilt per right-click, the desktop's version of
    // the browser's hide-not-disable (contextMenu.js syncState); the MENU BAR copies keep the greyed behaviour.
    const bool hasImg = hooks.canvas()->hasImage();
    const bool hasLines = !hooks.canvas()->allLines().empty();

    // contextMenu.js:7-22. The "With Splitter" variants lead but stay invisible until a split compare view is active
    // (syncSplitCopyDownloadSlot already ran). Opener rows carry no hotkey hint (browser parity).
    QMenu* layout = subMenu("folder", "Image / Layout");
    layout->addAction(hooks.ctxMenu->secImageAct);
    // Constructed before the root `hotkeyChips` so its recursive wire() skips them; declared out here to outlive the `if (hasImg)` blocks.
    std::optional<support::MenuHotkeyChips> copyImgChips, dlImgChips;
    if (hasImg) {
      QMenu* copyImg = subMenuIn(*layout, "copy", QStringLiteral("Copy Image"));
      hooks.exportMenus->populateExportVariantMenu(copyImg, /*copy=*/true);
      copyImgChips.emplace(copyImg, /*compact=*/true);
    }
    layout->addAction(hooks.acts->pasteImage);
    if (hasImg) {
      QMenu* dlImg = subMenuIn(*layout, "download", "Download Image");
      hooks.exportMenus->populateExportVariantMenu(dlImg, /*copy=*/false);
      dlImgChips.emplace(dlImg, /*compact=*/true);
      layout->addAction(hooks.acts->shareImage); // "Share Image"
    }
    layout->addSeparator();
    layout->addAction(hooks.ctxMenu->secLayoutJsonAct);
    if (hasLines) layout->addAction(hooks.acts->copyLayout);
    if (hasImg) layout->addAction(hooks.acts->pasteLayout);
    if (hasLines) layout->addAction(hooks.acts->downloadJson);  // "Download Layout"
    layout->addAction(hooks.acts->uploadJson);    // "Upload Layout"

    // browser #ctx-copy-project-menu: "Make a copy ›" right after Image / Layout.
    support::addCopyProjectMenu(menu, hooks.painted->iconColor, subIcon, support::CONTEXT_MENU_DUST_MS,
                                [this](support::CopyScope s) {
                                  support::CopyScope scope = s;
                                  QTimer::singleShot(0, &w, [this, scope] {
                                    CopyRequest req;
                                    req.what = scope;
                                    hooks.projectHost->copy.offer(req);
                                  });
                                });
    hooks.fullscreen->addFullscreenKindRows(*subMenu(hooks.fullscreen->state.active ? "minimize" : "maximize", QStringLiteral("Fullscreen")), subIcon);
    addCloseProjectAndRule(menu, !hooks.projectHost->activeProjectId.isEmpty() || !hooks.remote->session->getLink().id.isEmpty(), hooks.acts->closeProject);

    // Assistant submenu, always — with no provider its status says so (adds NO separator). Live-input handling is
    // scoped to THIS child menu.
    {
      hooks.chatSession()->ensureChatMenuPanel();
      hooks.chatSession()->refreshLlmStatus();  // fresh provider dot/tooltip on the panel's gear
      StayOpenMenu* assistant = subMenu("sparkle", QStringLiteral("Assistant") + hintTab(hooks.acts->chat));
      assistant->addAction(hooks.chatSession()->chatMenuAction);
      assistant->setInteractiveArea(hooks.chatSession()->chatMenuPanel, hooks.chatSession()->chatMenuInput);
    }
    // browser: #ctx-script, right under the Assistant — a caret onto the same editor the
    // script window holds, scoped the same way. The window itself stays on Alt+Shift+S.
    hooks.scriptHost->ensureScriptMenuPanel();
    StayOpenMenu* script = subMenu("script", QStringLiteral("Stencil Script") + hintTab(hooks.acts->script));
    script->addAction(hooks.ctxMenu->scriptAction);
    script->setInteractiveArea(hooks.ctxMenu->scriptPanel, hooks.ctxMenu->scriptEditor);

    // contextMenu.js:28-31
    menu.addAction(hooks.canvas()->getIsDrawing() ? hooks.acts->stopDraw : hooks.acts->startDraw);
    menu.addAction(hooks.ctxMenu->drawLineNow);
    menu.addAction(hooks.ctxMenu->drawRectNow);
    menu.addSeparator();

    // contextMenu.js:33-36
    menu.addAction(hooks.acts->showPoints);
    menu.addAction(hooks.acts->showLines);
    if (hasLines) menu.addAction(hooks.acts->clearAll);
    menu.addSeparator();

    // contextMenu.js:39-57
    QMenu* style = subMenu("palette", "Style");
    style->addAction(hooks.ctxMenu->pointSizeAction);
    style->addAction(hooks.ctxMenu->thicknessAction);
    style->addAction(hooks.ctxMenu->secLineStyleAct);
    style->addAction(hooks.ctxMenu->styleSolid);
    style->addAction(hooks.ctxMenu->styleDashed);
    style->addAction(hooks.ctxMenu->styleDotted);

    // contextMenu.js:59-74; the \t column mirrors the browser's Alt+B badge.
    QMenu* filter = subMenu("image", QStringLiteral("Image Filter") + hintTab(hooks.acts->cycleFilter));
    filter->addAction(hooks.ctxMenu->secFilterAct);
    filter->addAction(hooks.ctxMenu->filterNone);
    filter->addAction(hooks.ctxMenu->filterBW);
    filter->addAction(hooks.ctxMenu->filterSepia);
    filter->addAction(hooks.ctxMenu->filterInvert);
    filter->addAction(hooks.ctxMenu->filterContour);
    filter->addAction(hooks.ctxMenu->filterCustom);
    filter->addSeparator();
    filter->addAction(hooks.ctxMenu->tintColorAction);

    // contextMenu.js:76-100
    QMenu* transform = subMenu("function", "Transformation");
    transform->addAction(hooks.ctxMenu->secCoordFormulasAct);
    transform->addAction(hooks.ctxMenu->allowFormulasAct);
    transform->addAction(hooks.ctxMenu->formulaXAct);
    transform->addAction(hooks.ctxMenu->formulaYAct);

    // contextMenu.js:96-107; hosted QCheckBoxes so toggling keeps the menu open.
    QMenu* tt = subMenu("message", "Tooltip");
    tt->addAction(hooks.ctxMenu->tooltipEnable);
    tt->addSeparator();   // browser: a plain rule separates the toggle from the row group below
    tt->addAction(hooks.ctxMenu->secShowInTooltipAct);
    tt->addAction(hooks.ctxMenu->ttPage);
    tt->addAction(hooks.ctxMenu->ttScreen);
    tt->addAction(hooks.ctxMenu->ttCoords);

    // No Deselect row (browser parity; Esc still deselects).

    // Declared AFTER menu: destroyed before it, which makes restoring the shared actions' text safe (MenuHotkeys.hpp).
    support::MenuHotkeyChips hotkeyChips(&menu);  // bordered keycap chips (.ctx-hotkey)
    support::MenuShimmer shimmer(&menu);          // per-row hover sweep (browser parity: .ctx-item)
    AppInkWhileOpen appInk(*hooks.theme, menu);
    support::revealMenu(menu, globalPos, support::CONTEXT_MENU_DUST_MS);  // grow-from-the-cursor pop
    support::tightenIconColumn(menu);
    // Coming back from the flyout's file dialog: land on the script row, flyout open, as if
    // the chain had never been dismissed. The keyboard path, so QMenu keeps its own state.
    if (hooks.ctxMenu->reopenScriptPending) {
      hooks.ctxMenu->reopenScriptPending = false;
      QAction* row = script->menuAction();
      QTimer::singleShot(0, &menu, [&menu, row] {
        menu.setActiveAction(row);
        QKeyEvent right(QEvent::KeyPress, Qt::Key_Right, Qt::NoModifier);
        QApplication::sendEvent(&menu, &right);
      });
    }
    menu.exec(globalPos);
  }

}  // namespace stencil::gui
