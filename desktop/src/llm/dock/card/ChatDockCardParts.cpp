// Card parts — typing dots, notes, retry/configure buttons — and the dock's menu hooks.
// Split out of ChatDock.cpp; see chatDockShared.hpp for the shared constants.
#include "ChatDock.hpp"
#include "chatDockShared.hpp"
#include "iconSet.hpp"
#include "theme.hpp"
#include "../../../support/skin/SkinLookStrategy.hpp"
#include "../../../support/skinPrefs.hpp"
#include "chatWidgets.hpp"
#include "../../../support/sheets/pinnedSize.hpp"

#include <QPlainTextEdit>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QTextCursor>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <functional>

namespace stencil::gui {

  using namespace chatdock;
  QWidget* makeChatTypingDots(QWidget* parent) {
    auto* dots = new TypingDots(parent);
    dots->setObjectName(QStringLiteral("chatTypingDots"));
    return dots;
  }

  QLabel* addChatCardNote(QVBoxLayout* lay, const QString& text) {
    if (!lay) return nullptr;
    auto* note = makePlainLabel(text, lay->parentWidget());
    note->setObjectName(QStringLiteral("chatNoteLabel"));   // muted via the QSS rule
    note->setWordWrap(true);
    note->setProperty("chatNote", text);
    applyMutedText(note);
    lay->addWidget(note);
    return note;
  }

  namespace {
    // A neon skin lights a card's action glyphs in its neon (tiles.css: every .ic in its control's colour).
    QColor cardGlyph(const QColor& plain) {
      return support::skinTraits().hasNeonGlyphs ? support::skinLook().iconInk(Palette{}, support::skinDark()) : plain;
    }
  }  // namespace

  QToolButton* addChatRetryButton(QVBoxLayout* lay, const QColor& glyph,
                                  std::function<void()> onClick) {
    if (!lay) return nullptr;
    if (lay->count() > 0) lay->addSpacing(6);   // browser .chat-msg-cta: the retry clear of the CTA above it
    auto* retry = makeGhostButton(lay->parentWidget(),
                                  QStringLiteral("Send this message again"));
    retry->setObjectName("chatRetry");
    // Sized up from makeGhostButton's header-ghost default (HEADER_ICON/BUTTON_EDGE): a lone icon-only
    // action at the foot of an error card - often the only thing on it - reads as an afterthought.
    static constexpr int RETRY_ICON = 18;
    static constexpr int RETRY_EDGE = 30;
    // vice tiles.css .chat-hbtn: a compact 34 x 23 tile, its glyph the header's 14px.
    const bool vice = support::skinTraits().hasCompactHeaderTiles;
    const int edge = support::skinTraits().chatRetryEdgePx;
    const int retryIcon = vice || edge ? 14 : RETRY_ICON;
    retry->setIconSize(QSize(retryIcon, retryIcon));
    support::pinSize(retry, vice ? QSize(34, 23) : edge ? QSize(edge, edge) : QSize(RETRY_EDGE, RETRY_EDGE));
    // Neutral glyph on EVERY card, error ones included: the browser's retry is a .chat-hbtn, which
    // sets its own --text-muted and never inherits --danger. The red belongs to the card's ground.
    retry->setIcon(themedIcon("refresh", cardGlyph(glyph), retryIcon));   // icon-only: no label gap to push it aside
    QObject::connect(retry, &QToolButton::clicked, retry,
                     [onClick] { if (onClick) onClick(); });
    lay->addWidget(retry, 0, Qt::AlignLeft);
    return retry;
  }

  // The unreachable-card "Configure provider" CTA (browser chatConfigureButton), shared by the dock
  // and the menu panel. `onClick` gets the button, still on screen, as the settings reveal's anchor.
  QPushButton* addChatConfigureCta(QVBoxLayout* lay, const QColor& accent,
                                   std::function<void(QPushButton*)> onClick) {
    if (!lay) return nullptr;
    if (const int gap = support::skinTraits().chatCtaGapPx) lay->addSpacing(gap);
    auto* cta = new QPushButton(QObject::tr("Configure provider"), lay->parentWidget());
    cta->setObjectName(QStringLiteral("chatConfigureCta"));
    cta->setProperty("accentCta", true);
    cta->setCursor(Qt::PointingHandCursor);
    // browser chatConfigureButton: a 13px gear 8px from its words (4 here beside the style's own 4).
    cta->setIcon(themedIcon("gear", cardGlyph(onAccentInk(accent)), 13, 0, 4));
    cta->setIconSize(QSize(13 + 4, 13));   // the glyph and its slack: a 13-wide box squeezed the gear smaller
    QFont words = cta->font();
    words.setPixelSize(14);   // browser .chat-msg: the app's 14px
    cta->setFont(words);
    QObject::connect(cta, &QPushButton::clicked, cta,
                     [cta, onClick] { if (onClick) onClick(cta); });
    lay->addWidget(cta, 0, Qt::AlignLeft);
    return cta;
  }

  // The dock's own hooks for the shared menu above: its composer, its resend
  // (attachments requeued), its transcript viewport.
  ChatCardMenuHooks ChatDock::cardMenuHooks() {
    ChatCardMenuHooks h;
    h.owner = this;
    h.scroll = scroll;
    h.busy = [this] { return isBusy(); };
    h.insertIntoPrompt = [this](const QString& text) {
      const QString existing = input->toPlainText();
      input->setPlainText(existing.isEmpty() ? text : existing + QLatin1Char('\n') + text);
      input->moveCursor(QTextCursor::End);
      QTimer::singleShot(0, input, [this] { focusInput(); });  // after the menu's focus restore
    };
    h.resend = [this](QFrame* card, const QString& text) {
      // Requeue the turn's own images as fresh tray attachments (the browser's
      // requeueLastTurnAttachments), then send the same text through the normal path.
      for (const QVariant& v : card->property("chatImages").toList())
        addAttachmentImage(v.value<QImage>());
      // A card's words again, typed or not: its first send holds what it may open (§10).
      sendMarked(this, true, [&] { emit sendRequested(text); });
    };
    // No h.moreMoved: the pills win and the trigger gets out of THEIR way, so a moved trigger has
    // nothing to tell them - and wiring it back to updateJumpButtons would be reentrant.
    h.avoidRect = [this] { return jumpPillsGlobalRect(); };
    h.leaving = [this] { return closing; };
    h.text = textCache.isValid() ? textCache : palette().color(QPalette::Text);
    h.ink = [this] { return textCache.isValid() ? textCache : palette().color(QPalette::Text); };
    h.chip = chipCache.isValid() ? chipCache : palette().color(QPalette::AlternateBase);
    h.border = borderCache.isValid() ? borderCache : palette().color(QPalette::Mid);
    h.accent = accentCache.isValid() ? accentCache : palette().highlight().color();
    h.muted = mutedCache.isValid() ? mutedCache : palette().color(QPalette::PlaceholderText);
    return h;
  }

  void ChatDock::installCardMenu(QFrame* card) { installChatCardMenu(card, cardMenuHooks()); }

}  // namespace stencil::gui
