// buildMainToolbar()'s first row: the always-visible header (logo, Controls pill, project name).
// addToolBarBreak() ends it.
#include "MainWindow.hpp"
#include "consoleGrammar.hpp"
#include "windowSheets.hpp"
#include "ToolbarBuilder.hpp"
#include "ToastStack.hpp"
#include "toolbarMetrics.hpp"
#include "CanvasWidget.hpp"
#include "LogoDrag.hpp"
#include "LogoLineAims.hpp"
#include "SelectedLineBar.hpp"
#include "SelectionPanel.hpp"
#include "LogoHoverFx.hpp"
#include "LogoStage.hpp"
#include "Notifications.hpp"
#include "ChatPlanTarget.hpp"
#include "../../support/motion/toastShine.hpp"
#include "ControlsPill.hpp"
#include "../../support/motion/ShimmerOverlay.hpp"
#include "../../support/tip/altPeek.hpp"
#include "../../support/uiTimings.hpp"
#include "iconMotionTypes.hpp"
#include "tipContent.hpp"
#include "theme.hpp"
#include <QDialog>
#include <QScrollArea>
#include <QToolBar>
#include "../../support/sheets/solidBorders.hpp"

namespace stencil::gui {

  void ToolbarBuilder::buildHeaderRow() {
    // Stays put while the tool rows slide, like the browser's header keeping the "⌃ Controls" pill
    // + title.
    hooks.tools->headerToolbar = hooks.editor()->addToolBar("Header");
    hooks.tools->headerToolbar->setObjectName("headerToolbar");  // named for QMainWindow::saveState
    hooks.tools->headerToolbar->setMovable(false);
    // Clicking the logo cycles the accent preset (browser parity).
    hooks.tools->logoBtn = new QToolButton(&w);
    hooks.tools->logoBtn->setProperty("logoMark", true);   // its own art: never a skin's tile
    hooks.tools->logoBtn->setCursor(Qt::PointingHandCursor);
    hooks.tools->logoBtn->setIconSize(QSize(HEADER_LOGO, HEADER_LOGO));
    // Size the button to the mark: a QToolBar lays an added widget out at its default icon metric
    // (~40px). The margin leaves the hover fx room.
    hooks.tools->logoBtn->setFixedSize(HEADER_LOGO + 6, HEADER_LOGO + 6);
    hooks.tools->logoBtn->setIcon(QIcon(hooks.parts->theme.makeLogoPixmap(HEADER_LOGO)));
    // LogoHoverFx paints the resting mark and blanks this icon — QToolButton draws it at half size
    // on Retina.
    hooks.tools->logoBtn->setToolTip(QString());   // no tooltip on the logo
    hooks.tools->logoBtn->setStyleSheet(stencil::support::solidSheet(support::logoButtonSheet()));
    // Deferred so a double-click can pre-empt it and open the picker (browser logo parity).
    hooks.tools->logoClickTimer = new QTimer(&w);
    hooks.tools->logoClickTimer->setSingleShot(true);
    QObject::connect(hooks.tools->logoClickTimer, &QTimer::timeout, &w, [this] { hooks.parts->theme.cycleAccentPreset(); });
    QObject::connect(hooks.tools->logoBtn, &QToolButton::clicked, &w, [this] {
      if (hooks.parts->popover.consumeDismissClick()) return;
      hooks.tools->logoClickTimer->start(support::uiTimings().doubleClickMs);
    });
    // Registering the logo with the popover gives it the shared Alt machinery; its own
    // click/dblclick stay excluded in eventFilter.
    hooks.acts->accent = new QAction(MainWindow::tr("Theme Color"), &w);
    hooks.acts->accent->setObjectName("actAccent");
    QObject::connect(hooks.acts->accent, &QAction::triggered, &w, [this] { hooks.parts->theme.openAccentPicker(); });
    hooks.parts->popover.addButton(hooks.tools->logoBtn, hooks.acts->accent);
    hooks.tools->logoBtn->setProperty(support::ALT_PEEK_TARGET_PROPERTY, true);
    // Right-click opens the popover sticky; QToolButton::clicked never fires for the right button,
    // so it cannot arm the cycle timer.
    hooks.tools->logoBtn->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(hooks.tools->logoBtn, &QToolButton::customContextMenuRequested, &w, [this] {
      if (hooks.tools->logoClickTimer) hooks.tools->logoClickTimer->stop();
      // The press that brought this event already promoted or closed an open popover: a second would stack.
      if (hooks.parts->popover.consumeDismissClick() || hooks.parts->popover.isOpen()) return;
      hooks.parts->popover.openSticky(hooks.tools->logoBtn, hooks.acts->accent);
    });
    // LogoHoverFx: the browser's logo pulse/levitate/glow/ray loop, purely visual.
    hooks.tools->logoFx = new LogoHoverFx(
        hooks.tools->logoBtn, [this] { return hooks.parts->theme.makeLogoPixmap(HEADER_LOGO); },
        [this] {
          const QColor a = accentPrimary(hooks.settings->accentColor);
          return a.isValid() ? a : QColor(DEFAULT_ACCENT_HEX);
        });
    buildLogoStage();
    hooks.tools->headerToolbar->addWidget(hooks.tools->logoBtn);
    buildControlsPill();
    hooks.tools->headerToolbar->addSeparator();
    nameGroupBuilder.buildProjectNameGroup(hooks.tools->headerToolbar);
    // Created here, placed in its own bar below the toolbars (buildImageInfoBar; browser #image-info).
    hooks.tools->imageSizeInfo = new QLabel(&w);
    hooks.tools->imageSizeInfo->setObjectName(QStringLiteral("imageSizeInfo"));
    hooks.parts->theme.restyleImageSizeInfo();
    // contentsMargins, not QSS padding, which QLabel's sizeHint ignores; 10px sides (browser .info
    // padding), 11px top/bottom.
    hooks.tools->imageSizeInfo->setContentsMargins(10, 11, 10, 11);
    hooks.tools->imageSizeInfo->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    // Its own widget, so it can come and go in the selected motion; the size line's right
    // margin is the gap in front of it (browser: the .hints-incognito span).
    hooks.tools->incognitoTag = new QLabel(&w);
    hooks.tools->incognitoTag->setTextFormat(Qt::RichText);
    hooks.tools->incognitoTag->setContentsMargins(0, 11, 10, 11);
    hooks.tools->incognitoTag->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    hooks.tools->incognitoTag->hide();
    hooks.editor()->addToolBarBreak();
  }

  void ToolbarBuilder::buildControlsPill() {
    // Routes through acts.toolbars so the View entry + Alt+C stay in sync. ControlsPill paints its
    // own chevron + label: a stock icon+text QToolButton reserves ~36px for the icon slot.
    hooks.tools->controlsPill = new ControlsPill(&w);
    hooks.tools->controlsPill->setObjectName("controlsPill");   // outlined pill, styled in theme.cpp
    // The chevron's angle is state, not hover feedback — the browser's `[id^="toggle-"]` icon-
    // motion opt-out.
    hooks.tools->controlsPill->setProperty(NO_ICON_MOTION_PROPERTY, true);
    hooks.tools->controlsPill->setProperty(SHIMMER_RADIUS_PROPERTY, 12);   // its QSS radius (ShimmerOverlay.hpp)
    static_cast<ControlsPill*>(hooks.tools->controlsPill)->setLabel("Controls");
    // Capped, or a QToolBar fills the pill to the logo's row height with a huge border.
    hooks.tools->controlsPill->setMaximumHeight(28);
    hooks.tools->controlsPill->setAutoRaise(true);
    hooks.tools->controlsPill->setCursor(Qt::PointingHandCursor);
    setTipBase(hooks.tools->controlsPill, "Hide controls");   // browser #toggle-controls; the chord is the keycap
    setTipHotkey(hooks.tools->controlsPill, hooks.acts->toolbars);
    QObject::connect(hooks.tools->controlsPill, &QToolButton::clicked, &w, [this] { if (hooks.acts->toolbars) hooks.acts->toolbars->toggle(); });
    hooks.tools->headerToolbar->addWidget(hooks.tools->controlsPill);
  }

  namespace {
    // The heart the pink show draws: a closed, filled line over the picture's centre square.
    core::Line heartLine(const QSize& size) {
      const support::LogoStageConfig& cfg = support::logoStageConfig();
      core::Line line;
      line.locked = true;
      line.color = cfg.heartStroke.toStdString();
      line.fillColor = cfg.heartFill.toStdString();
      line.thickness = cfg.heartThickness;
      for (const QPointF& p : support::heartPoints(size.width(), size.height()))
        line.points.push_back(core::Point{p.x(), p.y()});
      return line;
    }
  }  // namespace

  // The stage's seam onto the window (browser js/ui/logo/stageTrigger.js): it holds no
  // MainWindow, only what these hooks hand it.
  void ToolbarBuilder::buildLogoStage() {
    LogoStage::Hooks logo;
    logo.makeMark = [this](int size) { return hooks.parts->theme.makeLogoPixmap(size); };
    logo.accent = [this] {
      const QColor a = accentPrimary(hooks.settings->accentColor);
      return a.isValid() ? a : QColor(DEFAULT_ACCENT_HEX);
    };
    logo.accentKey = [this] { return hooks.settings->accentColor; };
    logo.bareWindow = [this] {
      return !hooks.parts->fullscreen.state.active && !QApplication::activeModalWidget() &&
             !QApplication::activePopupWidget() && !hooks.parts->popover.isOpen();
    };
    logo.clearWay = [this] { hooks.parts->console.clearWay(); };
    // The CLI mode's word is typed like a show's; it opens the terminal instead (app/console).
    logo.cliWord = support::cliModeConfig().typedWord;
    logo.cliMode = [this] { hooks.parts->console.enterCli(); };
    logo.toast = [this](const QString& text) {
      if (!hooks.notify()) return;
      hooks.notify()->show(text, Notifications::Level::SUCCESS, 3000, /*special=*/true);
      support::installToastShine(hooks.notify()->toasts()->lastToast());
    };
    // Through the same appliers a toolbar click and a script op take.
    logo.pinkVibe = [this] {
      if (!hooks.viewerRefusal(true).isEmpty()) return;
      const support::LogoStageConfig& cfg = support::logoStageConfig();
      ChatPlanTarget target(w);
      if (!target.hasImage()) {
        QString err;
        target.newBlank(cfg.pinkBlank.name(), QString(), 0, 0, &err);
      }
      if (!target.hasImage()) return;
      hooks.applyTintColor(cfg.pinkTint, /*asUndoStep=*/false);   // the heart's step carries the tint
      hooks.applyImageFilter(QStringLiteral("custom"), false);
      core::Lines lines = hooks.canvas()->getLines();
      lines.push_back(heartLine(hooks.canvas()->getImage().size()));
      target.commitLayoutLines(lines);   // one step on the user's own undo stack
      hooks.fitToWindow();   // the heart is the show — a page taller than the viewport hides it
    };
    logo.skin = [this](support::Skin skin) { return hooks.parts->theme.toggleSkin(skin); };
    logo.dark = [this] { return hooks.parts->theme.paintingDark(); };
    logo.stopClick = [this] { if (hooks.tools->logoClickTimer) hooks.tools->logoClickTimer->stop(); };
    // LogoHoverFx re-raises itself on hover, so it would paint over the stage; it stands
    // down for the show and paints its resting mark again afterwards.
    logo.coverChrome = [this](bool on) {
      *hooks.showCovered = on;
      if (hooks.tools->logoFx) asLogoFx(hooks.tools->logoFx)->standDown(on);
      // The dock edges re-raise themselves on every layout pass, so a resize during a show would
      // put them back over it; they stand down with the header mark and come back with it.
      hooks.parts->dockChrome.positionPanelGrip();
      hooks.parts->dockChrome.positionChatEdge();
    };
    logo.hideNotices = [this](bool on) {
      for (const QString& n : {QStringLiteral("toast"), QStringLiteral("toastShine")})
        for (QWidget* widget : w.findChildren<QWidget*>(n)) widget->setVisible(!on);
    };
    const LogoStage* stage = new LogoStage(&w, hooks.tools->logoBtn, std::move(logo));
    LogoDragHooks drag;
    drag.mark = [this] { return hooks.parts->theme.makeLogoPixmap(HEADER_LOGO); };
    drag.free = [this] { return !QApplication::activeModalWidget() && !hooks.parts->popover.isOpen() && !hooks.parts->popover.dismissClickArmed(); };
    drag.canvas = [this]() -> QWidget* { return hooks.scroll(); };
    drag.hasImage = [this] { return hooks.canvas()->hasImage(); };
    drag.preview = [this](bool on) { hooks.canvas()->setCleanPreview(on); };
    drag.consoleIcon = [this]() -> QWidget* { return hooks.buttonForAction(hooks.acts->console); };
    drag.cliMode = [this] { hooks.parts->console.enterCli(); };
    drag.commit = [this] {
      if (hooks.settings->imageFilter != QLatin1String("none")) hooks.applyImageFilter(QStringLiteral("none"), true);
      for (QAction* view : {hooks.acts->showLines, hooks.acts->showPoints})
        if (view->isChecked()) view->setChecked(false);
      if (hooks.canvas()->getCompareMode() != QLatin1String("none"))
        hooks.parts->styleControls.setCompareModeUi(QStringLiteral("none"));
    };
    addLogoLineHooks(drag, {hooks.canvas(), hooks.selPanel(), hooks.selectedLineBar(), hooks.scroll(), hooks.settings});
    installLogoDrag(hooks.tools->logoBtn, stage, std::move(drag));
  }

}  // namespace stencil::gui
