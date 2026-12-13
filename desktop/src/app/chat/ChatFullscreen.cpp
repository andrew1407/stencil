#include "ChatFullscreen.hpp"
#include "windowMotion.hpp"   // SIDE_CHAT_CLOSE_PACE
#include "ChatDock.hpp"
#include "chatDockShared.hpp"
#include "chatSlideClocks.hpp"
#include "iconSet.hpp"
#include "tipContent.hpp"
#include "chatSheets.hpp"
#include "../../support/theme/faceSwap.hpp"   // repolish
#include "../../support/motionPrefs.hpp"
#include "../../support/skinPrefs.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"

#include <QAction>
#include <QApplication>
#include <QCursor>
#include <QEvent>
#include <QHBoxLayout>
#include <QMainWindow>
#include <QPainter>
#include <QSvgRenderer>
#include <QTimer>
#include <QToolButton>
#include "../../support/sheets/solidBorders.hpp"

namespace stencil::gui {

  namespace {
    const char* const PINNED_TIP = "Pinned in fullscreen — click to let it hide until you hover its edge";
    const char* const FREE_TIP = "Hides in fullscreen — hover its edge to bring it in; click to pin it";
    // The disabled reason, the tooltip's "— …" line (support/tip composeControlTitle).
    const char* const FLOAT_TIP = "A floating chat stays where you put it: dock it to an edge to pin or unpin it";

    // The line-art padlock with its shackle lifted 3 units, as the browser's unpinned lock lifts .ic-shackle
    // (css/components/chat/panel.css); a skin's own padlock has no shackle part, and stays as drawn.
    QIcon openLock(const QColor& ink, int px, qreal dpr) {
      QString markup = iconMarkup(QStringLiteral("lock"));
      markup.replace(QStringLiteral("class=\"ic-shackle\""), QStringLiteral("class=\"ic-shackle\" transform=\"translate(0 -3)\""));
      QSvgRenderer art(iconSvgDocument(markup, ink).toUtf8());
      QPixmap pm(QSize(px, px) * dpr);
      pm.setDevicePixelRatio(dpr);
      pm.fill(Qt::transparent);
      QPainter painter(&pm);
      art.render(&painter, QRectF(0, 0, px, px));
      return QIcon(pm);
    }
  }  // namespace

  ChatFullscreen::ChatFullscreen(QMainWindow* window, ChatDock* dock, FullscreenController& fs, QAction* chatAct,
                                 Hooks hooks, QObject* parent)
      : QObject(parent), window(window), dock(dock), fs(fs), chatAct(chatAct), hooks(std::move(hooks)) {
    fs.chat = this;
    // The placement row (ChatDockChrome.cpp): the lock stands left of its arrows.
    auto* row = dock ? dock->findChild<QWidget*>(QStringLiteral("chatPlacement")) : nullptr;
    if (auto* lay = row ? qobject_cast<QHBoxLayout*>(row->layout()) : nullptr) {
      lock = chatdock::makeGhostButton(row, QString::fromUtf8(PINNED_TIP));
      lock->setObjectName(QStringLiteral("chatFsLock"));
      lock->setAccessibleName(QStringLiteral("Pin the chat in fullscreen"));
      lay->insertWidget(0, lock);
      connect(lock, &QToolButton::clicked, this, [this] {
        pinned = !pinned;
        sync();
      });
    }
    if (dock) connect(dock, &QDockWidget::topLevelChanged, this, [this] { sync(); });
    // A chat closed while away is closed; one opened while unpinned stays until the pointer has been on it.
    if (chatAct) connect(chatAct, &QAction::toggled, this, [this](bool on) {
      if (!on) away = false;
      held = on && this->fs.active && !pinned;
    });
    if (chatAct) chatAct->installEventFilter(this);
    connect(qApp, &QApplication::focusChanged, this, &ChatFullscreen::composerLeft);
    const QPalette pal = dock ? dock->palette() : QPalette();
    text = pal.color(QPalette::WindowText);
    sync();
  }

  FsChat ChatFullscreen::edge() const {
    FsChat c;
    if (!dock || dock->isFloating() || !chatAct || !chatAct->isChecked()) return c;
    switch (window->dockWidgetArea(dock)) {
      case Qt::LeftDockWidgetArea: c.side = FsChat::Side::LEFT; break;
      case Qt::RightDockWidgetArea: c.side = FsChat::Side::RIGHT; break;
      case Qt::TopDockWidgetArea: c.side = FsChat::Side::TOP; break;
      case Qt::BottomDockWidgetArea: c.side = FsChat::Side::BOTTOM; break;
      default: return c;
    }
    c.pinned = pinned;
    c.shown = dock->isVisible() && !away;
    if (dock->isVisible()) c.rect = QRect(dock->mapTo(window, QPoint(0, 0)), dock->size());
    return c;
  }

  FsChat::Side ChatFullscreen::follow(const QPoint& p, const QSize& win, bool bars, bool panel, bool barsMove,
                                      bool panelMove) {
    const FsChat c = edge();
    if (!fs.active || c.side == FsChat::Side::NONE || c.pinned || moving) return FsChat::Side::NONE;
    const bool on = c.shown && c.rect.contains(p);
    if (held) {
      if (!on) return FsChat::Side::NONE;
      held = false;
    }
    const bool want = on || (c.shown && composing()) || FullscreenController::wantChat(p, win, c, bars, panel);
    if (want != away || (want && !leaving.hasExpired())) return FsChat::Side::NONE;
    // Its partner moving the same way now: one picture, one clock (browser fullscreen/zones.js flightOf).
    const bool together = (c.side == FsChat::Side::TOP && barsMove && bars == want) || (c.side == FsChat::Side::RIGHT && panelMove && panel == want);
    if (together && flyGroup(c.side, want)) return c.side;
    setAway(!want, true);
    return FsChat::Side::NONE;
  }

  void ChatFullscreen::sync() {
    const bool docked = dock && !dock->isFloating();
    const bool reveals = !hooks.reveals || hooks.reveals();
    if (lock) {
      lock->setVisible(fs.active && reveals);
      lock->setEnabled(docked);
      paint();
    }
    const bool hides = fs.active && reveals && !pinned && docked && chatAct && chatAct->isChecked();
    // At once: fullscreen's glide measures where the canvas lands, and a chat still sliding out moved it after.
    if (hides && !away && !pointerOnChat()) setAway(true, false);
    else if (away && chatAct && !chatAct->isChecked()) away = false;   // closed while away: nothing to bring back first
    else if (!hides && away) setAway(false, fs.active);
  }

  bool ChatFullscreen::moveAway(Qt::DockWidgetArea area) {
    if (!fs.active || pinned || !dock || dock->isFloating() || window->dockWidgetArea(dock) == area) return false;
    if (away || !dock->isVisible()) {
      hooks.place(area);
      return true;
    }
    setAway(true, true);
    moving = true;
    // Placed once its slide out has ended: a dock re-docked mid-slide would show at the new edge.
    QTimer::singleShot(support::motionMs(int(chatCloseMs() * SIDE_CHAT_CLOSE_PACE)) + 30, this, [this, area] {
      moving = false;
      if (away) hooks.place(area);
    });
    return true;
  }

  void ChatFullscreen::restyle(const Palette& pal) {
    text = pal.textMain;
    accent = pal.accent;
    chip = pal.bgContainer;
    paint();
  }

  // Away, the chat is open but out of reach: its shortcut (Alt+G) would close it unseen. It comes in from its edge
  // instead, as its band brings it, stays until the pointer has been on it, and its composer takes focus
  // (browser fullscreen/zones.js revealAwayChat). A press on the toolbar icon is still the plain toggle.
  bool ChatFullscreen::eventFilter(QObject* watched, QEvent* event) {
    if (watched != chatAct.data() || event->type() != QEvent::Shortcut || !away || !fs.active || moving || !dock) return false;
    if (!leaving.hasExpired()) return true;   // mid-exit nothing comes back, as a band's reveal waits too
    setAway(false, true);
    held = true;
    dock->focusInput();
    return true;
  }

  void ChatFullscreen::setAway(bool on, bool animate) {
    // Going away, it lets go of the focus at once (browser: inert while away), not when the slide hides the dock.
    if (QWidget* f = QApplication::focusWidget(); on && dock && dock->isAncestorOf(f)) f->clearFocus();
    away = on;
    leaving.setRemainingTime(on && animate ? support::motionMs(int(chatCloseMs() * SIDE_CHAT_CLOSE_PACE)) : 0);
    if (hooks.setShown) hooks.setShown(!on, animate);
  }

  // Pinned, it wears the current placement arrow's look (ChatDock::updatePlacementState, browser .chat-dock-btn-active
  // on .chat-fs-lock); unpinned, the plain glyph in the text colour with its shackle lifted.
  void ChatFullscreen::paint() {
    if (!lock) return;
    const bool floats = !lock->isEnabled();
    const bool on = pinned && !floats && fs.active;
    const support::Skin skin = support::skin();
    const QColor ink = !on || skin == support::Skin::WEBCORE || !accent.isValid() ? text
                       : skin == support::Skin::AQUA ? support::skinGlass().onGel : accent;
    const QIcon art = !on && skin == support::Skin::DEFAULT ? openLock(ink, chatdock::HEADER_ICON, lock->devicePixelRatioF())
                                                            : themedIcon(QStringLiteral("lock"), ink, chatdock::HEADER_ICON);
    lock->setIcon(support::skinTraits().hasLiftedDarkGlyphs && support::skinDark() ? chatdock::liftedIcon(art, chatdock::HEADER_ICON, 1.9) : art);
    lock->setStyleSheet(stencil::support::solidSheet(on && chip.isValid() ? support::chatPlacementActiveSheet(chip) : QString()));
    setTipBase(lock, QString::fromUtf8(pinned ? PINNED_TIP : FREE_TIP));
    setTipReason(lock, floats ? QString::fromUtf8(FLOAT_TIP) : QString());
    lock->setProperty("pinned", on);
    if (lock->property("placementActive").toBool() != on) {
      lock->setProperty("placementActive", on);   // webcore presses it in (qss/webcore/chat.qss)
      repolish(lock);
    }
  }

  // By its reveal (`away`), not isVisible(): its room opens before it shows, and stays while it leaves.
  bool ChatFullscreen::overCanvas() const {
    return fs.active && !pinned && dock && !dock->isFloating() && chatAct && chatAct->isChecked() && (!away || dock->isVisible());
  }

  bool ChatFullscreen::composing() const {
    QWidget* f = QApplication::focusWidget();
    return dock && f && f->objectName() == QLatin1String("chatInput") && dock->isAncestorOf(f);
  }

  // The focus gone from the composer (a send that moved it, Escape, a click elsewhere): the chat it held up goes now
  // unless the pointer or its band keeps it, without waiting for the next pointer move. A turn later, once the focus
  // has landed, and never mid-teardown (the composer's own destruction moves the focus too).
  void ChatFullscreen::composerLeft(QWidget* old, QWidget* now) {
    if (!old || old == now || old->objectName() != QLatin1String("chatInput")) return;
    QTimer::singleShot(0, this, [this] {
      // A dialog up or the edge reveals off: nothing moves, as on a pointer move (FullscreenMode::fsHoverTick `still`).
      if (!fs.active || away || !dock || !window->isVisible() || composing() || QApplication::activeModalWidget()
          || (hooks.reveals && !hooks.reveals())) return;
      follow(window->mapFromGlobal(fs.pointer.value_or(QCursor::pos())), window->size(), fs.barsShown, fs.panelShown, false, false);
    });
  }

  bool ChatFullscreen::pointerOnChat() const {
    return dock && dock->isVisible() && dock->rect().contains(dock->mapFromGlobal(fs.pointer.value_or(QCursor::pos())));
  }

}  // namespace stencil::gui
