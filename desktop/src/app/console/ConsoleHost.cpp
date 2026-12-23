#include "ConsoleHostParts.hpp"
#include "SharedState.hpp"
#include "../../support/look/LookRooms.hpp"
#include "popupGuards.hpp"
#include "ConsoleWindow.hpp"
#include "CliSkins.hpp"
#include "CliStage.hpp"
#include "LogoStage.hpp"
#include "consoleCommands.hpp"
#include "consoleGrammar.hpp"
#include "theme.hpp"
#include "modalReveal.hpp"
#include "hoverResync.hpp"
#include "../../support/console/consolePace.hpp"
#include "../../support/skinPrefs.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"

#include <QApplication>
#include <QDialog>
#include <QSizeGrip>
#include <QTimer>

// The console window and the way the shows and CLI mode clear; browser twin
// js/ui/console/modal.js and js/ui/logo/stageTrigger.js clearWay.

namespace stencil::gui {

  void ConsoleHost::buildWindow() {
    ConsoleWindow::Hooks h;
    h.run = [this](const QString& line, support::ConsoleDone done) {
      ConsoleContext ctx{*this, false};
      runConsoleLine(ctx, line, std::move(done));
    };
    h.completions = [](const QString& prefix) { return support::consoleCompletions(prefix, false); };
    h.speed = [this] { return speed(); };
    h.accent = [this] {   // retrowave's echo and section lines in its paler neon (windows.css --rw-d)
      if (const QColor own = support::skinLook().consoleLook().accent; own.isValid()) return own;
      const Palette p = themePalette(hooks.paintingDark(), hooks.settings->accentColor);
      if (p.neon.isValid()) return p.textKey;
      const QColor a = accentPrimary(hooks.settings->accentColor);
      return a.isValid() ? a : QColor(DEFAULT_ACCENT_HEX);
    };
    h.danger = [this] { return themePalette(hooks.paintingDark(), hooks.settings->accentColor).danger; };
    h.gold = [] { return cliGold(); };
    // The field's ink is the theme's text, unless the skin's screen has its own.
    h.ink = [this] {
      if (const QColor own = support::skinLook().consoleLook().ink; own.isValid()) return own;
      return themePalette(hooks.paintingDark(), hooks.settings->accentColor).textMain;
    };
    // Retrowave's screen is all phosphor (windows.css .console-out): a muted line burns in ink too.
    h.muted = [this] {
      if (const QColor own = support::skinLook().consoleLook().muted; own.isValid()) return own;
      const Palette p = themePalette(hooks.paintingDark(), hooks.settings->accentColor);
      return p.neon.isValid() ? p.textMain : p.textMuted;
    };
    h.screen = [this] {
      if (const QColor own = support::skinLook().consoleLook().screen; own.isValid()) return own;
      return themePalette(hooks.paintingDark(), hooks.settings->accentColor).bgPage;
    };
    window = new ConsoleWindow(hooks.window, std::move(h));
    QObject::connect(window.data(), &ConsoleWindow::closing, hooks.window, [this] {
      if (!window->isWindow()) return;   // the popover flies itself home (execMaybePopover)
      support::dismissWindow(*window, hooks.buttonForAction(hooks.acts->console));
      support::resyncHover(hooks.window);
    });
  }

  void ConsoleHost::openConsole() {
    if (cliModeOn()) {   // the stage is the console while it is up
      hooks.popover->clearAnchor();
      return;
    }
    if (!window) buildWindow();
    if (hooks.popover->anchorArmed()) return openConsolePopover();
    if (window->isVisible()) {   // the icon toggles, as the browser's consoleToggle does
      closeConsole();
      return;
    }
    // Its first open lands over the window's centre; later ones where it was left.
    if (!window->property("placed").toBool()) {
      window->setProperty("placed", true);
      window->move(hooks.window->geometry().center() - window->rect().center());
    }
    support::veilForReveal(*window);
    window->show();
    support::revealWindow(*window, hooks.buttonForAction(hooks.acts->console));
    window->focusPrompt();
    // A non-modal window is outside the hover resync filter: re-arm its cursor shapes once mapped.
    QTimer::singleShot(0, window.data(), [win = window] { if (win) support::resyncHover(win); });
  }

  // The icon's popover gesture: the same window and transcript, run as the icon's compact popover,
  // then handed back its own window shape. Browser twin: ui/modal/shell.js openPopover.
  void ConsoleHost::openConsolePopover() {
    if (window->isVisible()) window->reject();   // the full window gives way, as a side-by-side kind does
    const Qt::WindowFlags flags = window->windowFlags();
    const QSize minSize = window->minimumSize(), maxSize = window->maximumSize();
    const QRect full = window->geometry();
    auto* grip = window->findChild<QSizeGrip*>();
    if (grip) grip->hide();   // it would resize the editor window the popover sits in
    QTimer::singleShot(0, window.data(), [win = window] { if (win) win->focusPrompt(); });
    hooks.popover->exec(*window, hooks.acts->console);
    if (!window) return;
    window->setParent(hooks.window, flags);
    window->setMinimumSize(minSize);
    window->setMaximumSize(maxSize);
    window->setGeometry(full);
    if (grip) grip->show();
    if (window->builtForWebcore() != support::skinLook().consoleLook().framed) rebuildWindowForSkin();
  }

  void ConsoleHost::closeConsole() {
    if (window && window->isVisible()) window->reject();
  }

  bool ConsoleHost::consoleOpen() const { return window && window->isVisible(); }
  ConsoleWindow* ConsoleHost::consoleWindow() const { return window.data(); }

  void ConsoleHost::clearWay() {
    if (QWidget* menu = QApplication::activePopupWidget()) menu->close();
    QWidget* modal = QApplication::activeModalWidget();
    if (hooks.popover->isOpen()) hooks.popover->dismiss();
    else if (auto* dlg = qobject_cast<QDialog*>(modal)) dlg->reject();
    else if (modal) modal->close();
    if (hooks.fullscreen()) hooks.leaveFullscreen();
  }

  void ConsoleHost::closeEverything() {
    clearWay();
    hooks.popover->rejectWindows();
    if (hooks.acts->chat && hooks.acts->chat->isChecked()) hooks.acts->chat->setChecked(false);
    closeOpenPopupMenus();
    closeConsole();
    if (auto* show = hooks.window->findChild<LogoStage*>(QStringLiteral("logoStage"))) show->dismiss();
  }

  bool ConsoleHost::windowBare() const {
    if (QApplication::activeModalWidget() || QApplication::activePopupWidget()) return false;
    if (hooks.popover->isOpen() || hooks.fullscreen() || consoleOpen()) return false;
    return !hooks.popover->anyWindowUp();
  }

  double ConsoleHost::speed() const { return support::consoleSpeed(); }

  // `/reveal-speed [speed]` as appearance.zig answers it: shown or set, `off` instant, `on` the default.
  QStringList ConsoleHost::revealSpeed(const QString& arg, QString* err) {
    const support::ConsoleSpeedRange& r = support::consoleSpeedRange();
    const auto line = [&r](double speed, bool showing) {
      const QString verb = showing ? QStringLiteral("reveal speed is") : QStringLiteral("reveal speed");
      return speed >= r.max ? QStringLiteral("%1 %2 — output appears instantly").arg(verb).arg(speed) : QStringLiteral("%1 %2").arg(verb).arg(speed);
    };
    const QString word = arg.trimmed().toLower();
    if (word.isEmpty()) return {line(support::consoleSpeed(), true)};
    bool ok = true;
    const double want = word == QLatin1String("off") ? r.max : word == QLatin1String("on") ? r.def : word.toDouble(&ok);
    if (!ok || want < r.min || want > r.max) {
      *err = QStringLiteral("usage: /reveal-speed [%1 … %2] — %1 slowest, %2 instant (default %3)").arg(r.min).arg(r.max).arg(r.def);
      return {};
    }
    support::LookRooms::own(hooks.window);
    support::setConsoleSpeed(want);
    hooks.settings->consoleSpeed = want;
    SharedState::instance().saveSettings(*hooks.settings, hooks.window);
    return {line(want, false)};
  }


}  // namespace stencil::gui
