// Dock state: busy, composer enablement, provider status, icon restyle, scrolling.
#include "../../support/skinPrefs.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"
#include "ChatDock.hpp"
#include "chatDockShared.hpp"
#include "windowCorners.hpp"
#include "iconSet.hpp"
#include "theme.hpp"
#include "../../support/sheets/chatSheets.hpp"
#include "../../support/grip/floatGrips.hpp"

#include <QPlainTextEdit>
#include <QProgressBar>
#include <QLabel>
#include <QScrollArea>
#include <QTimer>
#include <QToolButton>
#include <QLayout>
#include <QScrollBar>
#include <QTextCursor>
#include "../../support/sheets/solidBorders.hpp"

namespace stencil::gui {

  using namespace chatdock;
  // chat.css #chat-panel padding 8/13/22/20, less the transcript's own 10: the rows stand inside the window's rim.
  // An item shows only while it can act (browser hides .chat-more-item the same way).
  void ChatDock::syncMoreMenuItems() {
    if (moreRows.attach)
      moreRows.attach->setVisible(!cmp.busyFlag && cmp.images.size() < MAX_ATTACHMENTS
                                   && cmp.videoPath.isEmpty());
    if (moreRows.clear) moreRows.clear->setVisible(!cmp.busyFlag && transcriptHasCards());
  }

  void ChatDock::setBusy(bool on) {
    // State, NOT the progress bar's visibility: a hidden widget is never isVisible().
    cmp.busyFlag = on;
    cmp.busy->setVisible(on);
    cmp.attach->setEnabled(!on);
    if (chrome.clearBtn) chrome.clearBtn->setEnabled(!on);
    syncMoreMenuItems();
    // While in flight, the send button IS the stop button.
    cmp.send->setIcon(chatSendIcon(on, paletteCache, ACCENT_ICON));
    cmp.send->setToolTip(on ? QStringLiteral("Stop the response")
                         : QString());
    updateSendEnabled();
  }

  bool ChatDock::isBusy() const { return cmp.busyFlag; }

  QSize ChatDock::floatingDefaultSize() const { return FLOATING_SIZE.expandedTo(minimumSize()); }
  QSize ChatDock::compactDefaultSize() const { return COMPACT_SIZE.expandedTo(minimumSize()); }

  void ChatDock::focusInput() { input->setFocus(); }

  bool ChatDock::hasComposerText() const { return !input->toPlainText().trimmed().isEmpty(); }

  void ChatDock::setComposerText(const QString& text) {
    input->setPlainText(text);
    input->moveCursor(QTextCursor::End);
  }

  void ChatDock::updateSendEnabled() {
    cmp.send->setEnabled(isBusy() || !input->toPlainText().trimmed().isEmpty());
  }

  void ChatDock::setProviderStatus(const QString& richTooltip, ProviderStatus status) {
    // The tooltip belongs on the … TRIGGER: the gear lives hidden inside the menu.
    styleProviderStatusDot(cmp.statusDot, cmp.more, richTooltip, status, palette());
    if (cmp.gear && !richTooltip.isEmpty()) cmp.gear->setToolTip(richTooltip);
  }

  void ChatDock::restyleIcons(const Palette& pal, const QColor& glyphInk) {
    // Browser .chat-panel parity; values ported from browser/css/components/chat/panel.css.
    paletteCache = pal;
    accentCache = pal.accent;
    chipCache = pal.bgContainer;
    borderCache = pal.borderMain;
    textCache = pal.textMain;
    dangerCache = pal.danger;
    mutedCache = pal.textMuted;
    setStyleSheet(stencil::support::solidSheet(
        support::chatDockSheet(pal)
        // The bubbles come from the SHARED sheet the context menu's panel applies too.
        + support::chatCardStyleSheet(pal, chatSwapSides)));
    // The tails are painted, not styled: a theme change recolours them here.
    applyChatSwapToCards(log.transcript, log.transcriptLayout, chatSwapSides, accentCache,
                         chipCache, borderCache, dangerCache, pal.bgControls);
    const QColor onAccent = pal.neon.isValid() ? pal.neon : pal.onAccent;   // a neon skin's glyphs are its neon
    cmp.send->setIcon(chatSendIcon(isBusy(), pal, ACCENT_ICON));
    cmp.attach->setIcon(themedIcon("image", onAccent, ACCENT_ICON));
    cmp.gear->setIcon(themedIcon("gear", onAccent, ACCENT_ICON));
    chrome.clearBtn->setIcon(themedIcon("trash", onAccent, ACCENT_ICON));
    if (cmp.more) cmp.more->setIcon(themedIcon("dots", onAccent, ACCENT_ICON));
    for (QToolButton* b : findChildren<QToolButton*>())
      if (const QString name = b->property(RESULT_ICON_PROPERTY).toString(); !name.isEmpty())
        b->setIcon(themedIcon(name, onAccent, RESULT_ICON));
    restyleChatMoreMenu(moreRows, glyphInk.isValid() ? glyphInk : pal.textMain);
    restyleChatCardMores(this, chipCache, borderCache, accentCache, mutedCache);
    // Aqua's close is a red light with no glyph on it.
    const QColor headInk = pal.neon.isValid() ? pal.neon : support::skinLook().chatHeaderGlyph(pal);   // tiles.css: a neon skin's header glyphs are its neon
    chrome.closeBtn->setIcon(support::skinTraits().hasCloseLight ? QIcon() : themedIcon("x", headInk, 14));
    fitChatToSkin(chrome, log.transcriptLayout);
    // A layout does not see a QSS border: qss/webcore/chat.qss's raised chatBody sides stay uncovered.
    if (QWidget* body = widget(); body && body->layout()) {
      body->layout()->setContentsMargins(support::skinLook().chatBodyMargins());
      fitWindowCorners(body);
    }
    updatePlacementState();
    const support::SkinLookStrategy::GripInk grip = support::skinLook().gripInk(pal, support::skinDark());
    floatGrips->setInk(grip.rest, grip.lit, grip.square);
    // See-through but where a bevelled window keeps its frame: webcore's sheet paints the dock's own face grey.
    if (const bool clear = !support::skinTraits().hasBevelChrome; testAttribute(Qt::WA_TranslucentBackground) != clear) {
      setAttribute(Qt::WA_TranslucentBackground, clear);
      setAttribute(Qt::WA_NoSystemBackground, clear);
      if (isFloating() && isVisible()) {   // the native window takes the change only when made anew
        const QRect at = geometry();
        setWindowFlags(windowFlags());
        setGeometry(at);
        show();
      }
    }
    if (cmp.attachTray && cmp.attachTray->isVisible()) refreshAttachmentTray();   // the chips' × in the new ink
    chrome.headerIcon->setPixmap(themedIcon("sparkle", headInk, 16).pixmap(16, 16));
    // browser .chat-drop-cue
    if (log.splitter) {
      const auto [rest, lit] = chatSplitterInk(pal);
      log.splitter->setPillColors(rest, lit);
    }
    if (cmp.dropCue) {
      // SOLID, blended: a translucent slab let the placeholder text show through.
      cmp.dropCue->setStyleSheet(stencil::support::solidSheet(
          support::chatDropCueSheet(pal.accent, blendColors(pal.accent, pal.inputBg, 0.16))));
      if (cmp.dropCueIcon) cmp.dropCueIcon->setPixmap(themedIcon("image", pal.accent, 16).pixmap(16, 16));
      if (cmp.dropCueText)
        cmp.dropCueText->setStyleSheet(stencil::support::solidSheet(support::chatDropCueTextSheet(pal.accent)));
    }
    // Webcore's and vice's title inks are their sheets' (qss/<skin>/), which a local sheet would beat.
    chrome.headerTitle->setStyleSheet(stencil::support::solidSheet(support::skinTraits().hasPlainChatHeader ? QString() : support::chatHeaderTitleSheet(pal.textMain)));
    if (log.jumpTop && log.jumpBottom) {
      const QString jumpQss = support::chatJumpButtonSheet(pal);
      log.jumpTop->setIcon(themedIcon("chevron-up", pal.textMuted, 14));
      log.jumpBottom->setIcon(themedIcon("chevron-down", pal.textMuted, 14));
      log.jumpTop->setStyleSheet(stencil::support::solidSheet(jumpQss));
      log.jumpBottom->setStyleSheet(stencil::support::solidSheet(jumpQss));
    }
    styleSuggestionChips(cmp.suggest, pal);
  }

  void ChatDock::scrollToBottom() {
    stickToBottom = true;
    // Deferred until the layout has run so the new card's height is included.
    QTimer::singleShot(0, scroll, [this] {
      scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
    });
  }
}  // namespace stencil::gui
