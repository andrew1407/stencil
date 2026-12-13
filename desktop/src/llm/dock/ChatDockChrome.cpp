#include "ChatDock.hpp"
#include "chatDockShared.hpp"

#include "theme.hpp"        // Palette (restyleIcons)
#include "chatSheets.hpp"
#include "../../support/control/FlowLayout.hpp"           // the suggestion chips wrap like browser chips
#include "../../support/tip/AppTooltip.hpp"
#include "../../support/sheets/pinnedSize.hpp"
#include "../../support/grip/floatGrips.hpp"
#include "../../support/skin/SkinLookStrategy.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTextCursor>
#include <QToolButton>
#include <functional>
#include "../../support/sheets/solidBorders.hpp"

namespace stencil::gui {

  using namespace chatdock;

  const char* const CHAT_STATUS_OK_COLOR = "#2e9e4f";
  const char* const CHAT_STATUS_BAD_COLOR = "#d6293e";

  QToolButton* makeChatAccentButton(QWidget* parent, const QString& tooltip) {
    QToolButton* b = makeGhostButton(parent, tooltip);
    b->setProperty("chatAccent", true);
    b->setProperty("chatAction", true);   // browser .chat-abtn: a skin may round the composer's keys
    support::pinSize(b, QSize(ACCENT_EDGE, ACCENT_EDGE));
    b->setIconSize(QSize(ACCENT_ICON, ACCENT_ICON));  // fill the button like the browser's
    return b;
  }

  void styleProviderStatusDot(QLabel* dot, QToolButton* gear,
                              const QString& richTooltip,
                              ChatDock::ProviderStatus status,
                              const QPalette& pal) {
    const QString color =
        status == ChatDock::ProviderStatus::OK            ? QString(CHAT_STATUS_OK_COLOR)
        : status == ChatDock::ProviderStatus::UNREACHABLE ? QString(CHAT_STATUS_BAD_COLOR)
                                                          : pal.color(QPalette::Mid).name();
    dot->setStyleSheet(stencil::support::solidSheet(support::chatStatusDotSheet(color)));
    gear->setToolTip(richTooltip);
    dot->setToolTip(richTooltip);
  }

  // Branded title bar (browser header-row parity). QDockWidget keeps its native title drag through
  // a custom title-bar widget; an event filter OBSERVES press/move/release without disturbing it.
  void ChatDock::buildTitleBar() {
    floatGrips = new FloatGrips(this);
    // Floating, the window shows what its sheets leave clear (playstencil's .9 pane, windows.css #chat-panel).
    setAttribute(Qt::WA_TranslucentBackground);
    chrome.titleBar = new QWidget(this);
    chrome.titleBar->setObjectName("chatTitleBar");
    chrome.titleBar->setAttribute(Qt::WA_StyledBackground);  // part of the card
    // The header IS the drag handle (browser .chat-header): say so with the
    // cursor, and switch to the closed hand while a drag is actually running.
    chrome.titleBar->setCursor(Qt::OpenHandCursor);
    auto* row = new QHBoxLayout(chrome.titleBar);
    row->setContentsMargins(8, 5, 8, 6);   // .chat-header padding: 5px 8px, over its 1px bottom rule
    row->setSpacing(3);     // .chat-header gap: 3px (the placement chips tighten to 1 below)
    chrome.headerIcon = new QLabel(chrome.titleBar);
    // Optical vertical centering: the bubble glyph's tail row is mostly empty, so a
    // box-centered 16px icon reads ~2px high next to the title's cap height.
    chrome.headerIcon->setFixedSize(16, 18);
    chrome.headerIcon->setContentsMargins(0, 2, 0, 0);
    row->addWidget(chrome.headerIcon);
    chrome.headerTitle = new QLabel("Assistant", chrome.titleBar);
    chrome.headerTitle->setObjectName("chatHeaderTitle");
    {
      QFont f = chrome.headerTitle->font();
      f.setBold(true);
      chrome.headerTitle->setFont(f);
    }
    row->addWidget(chrome.headerTitle);
    row->addStretch(1);
    // Placement buttons, browser header parity: dock left / top / bottom / right, then float.
    // Clicking pins the dock to that side directly (dragging to a zone does the same thing).
    struct Place {
      Qt::DockWidgetArea area;
      const char* tip;
    };
    static const Place PLACES[] = {
        {Qt::LeftDockWidgetArea, "Dock left — or drag the header to an edge"},
        {Qt::TopDockWidgetArea, "Dock top — or drag the header to an edge"},
        {Qt::BottomDockWidgetArea, "Dock bottom — or drag the header to an edge"},
        {Qt::RightDockWidgetArea, "Dock right — or drag the header to an edge"},
    };
    auto* dockGroup = new QWidget(chrome.titleBar);
    dockGroup->setObjectName(QStringLiteral("chatPlacement"));   // app/chat/ChatFullscreen puts its lock first in it
    auto* dockRow = new QHBoxLayout(dockGroup);
    dockRow->setContentsMargins(0, 0, 0, 0);
    dockRow->setSpacing(1);   // .chat-dock-btns gap: 1px
    for (const Place& p : PLACES) {
      QToolButton* b = makeGhostButton(dockGroup, p.tip);
      const Qt::DockWidgetArea area = p.area;
      connect(b, &QToolButton::clicked, this, [this, area] { emit dockRequested(area); });
      dockRow->addWidget(b);
      chrome.dockBtns.append(b);
    }
    row->addWidget(dockGroup);
    chrome.floatBtn = makeGhostButton(chrome.titleBar, "Float — drag the header to move");
    // NOT a raw setFloating() here: that teleports the panel with no animation. The owner answers with
    // the same dust flight a side switch plays, ending in setFloating (or a re-dock) itself.
    connect(chrome.floatBtn, &QToolButton::clicked, this, [this] { emit floatToggleRequested(); });
    row->addWidget(chrome.floatBtn);
    // Its tip goes with the press, never left up over the toolbar as the chat slides away (user report).
    chrome.closeBtn = makeGhostButton(chrome.titleBar, QStringLiteral("Close the assistant chat"));
    chrome.closeBtn->setAccessibleName(QStringLiteral("Close assistant"));
    chrome.closeBtn->setProperty("chatClose", true);   // a property, not a name: the focus chain is pinned by names
    // NOT QWidget::close(): that hides the dock on the spot. The owner runs the same animated path
    // the toolbar toggle uses (closeEvent below routes every OTHER close the same way).
    connect(chrome.closeBtn, &QToolButton::pressed, this, [] { if (auto* tip = appTooltip()) tip->dropTip(); });
    connect(chrome.closeBtn, &QToolButton::clicked, this, [this] { emit closeRequested(); });
    row->addWidget(chrome.closeBtn);
    setTitleBarWidget(chrome.titleBar);
    chrome.titleBar->installEventFilter(this);  // drag observation (drag dock zones)
  }

  // Empty-state suggestions (browser parity): clicking PREFILLS the caller's composer, never sends.
  // SHARED with the context menu's assistant panel, so the two empty states cannot drift apart.
  QWidget* makeSuggestionChips(QWidget* parent, int gap, std::function<void(QString)> onPick) {
    auto* box = new QWidget(parent);
    box->setObjectName(QStringLiteral("chatSuggest"));
    auto* flow = new FlowLayout(box, 0, gap, gap);
    flow->setContentsMargins(3, 6, 3, 6);   // cards.css .chat-empty padding 6px 4px, past the transcript's 1px more
    // One string per chip (browser CHAT_SUGGESTIONS parity): what's written on
    // the button is exactly what lands in the input.
    static const char* const CHIPS[] = {
        "Make it sepia",
        "3 variants: rotated \xc2\xb7 tinted \xc2\xb7 cropped",
        "Extract the lines from this image",
        "Crop 10% off every edge, rotate right",
    };
    for (const char* c : CHIPS) {
      const QString text = QString::fromUtf8(c);
      auto* chip = new QPushButton(text, box);
      chip->setObjectName(QStringLiteral("chatSuggestChip"));
      chip->setCursor(Qt::PointingHandCursor);
      chip->setFocusPolicy(Qt::NoFocus);
      QObject::connect(chip, &QPushButton::clicked, box,
                       [onPick, text] { if (onPick) onPick(text); });
      flow->addWidget(chip);
    }
    return box;
  }

  void styleSuggestionChips(QWidget* chips, const Palette& pal) {
    if (!chips) return;
    const QString qss = support::chatSuggestChipSheet(pal);
    for (QPushButton* chip : chips->findChildren<QPushButton*>(QStringLiteral("chatSuggestChip")))
      chip->setStyleSheet(stencil::support::solidSheet(qss));
  }

  void ChatDock::buildSuggestions() {
    // The empty state is the prompt chips, nothing more: the composer's own cue
    // (showDropCue) is what says a drop attaches, right where it lands.
    cmp.suggest = makeSuggestionChips(log.transcript, 6, [this](QString prompt) {
      input->setPlainText(prompt);  // prefill only — never send
      input->moveCursor(QTextCursor::End);
      input->setFocus();
    });
    log.transcriptLayout->addWidget(cmp.suggest);
  }

  void arrangeChatTitleBar(const ChatTitleBarParts& parts, bool aqua, const QMargins& pad) {
    auto* row = parts.titleBar ? qobject_cast<QHBoxLayout*>(parts.titleBar->layout()) : nullptr;
    QWidget* group = parts.dockBtns.isEmpty() ? nullptr : parts.dockBtns.first()->parentWidget();
    if (!row || !group) return;
    if (row->contentsMargins() != pad) row->setContentsMargins(pad);
    // nullptr is the stretch between the two ends.
    const QList<QWidget*> order = aqua
        ? QList<QWidget*>{parts.closeBtn, group, parts.floatBtn, nullptr, parts.headerIcon, parts.headerTitle}
        : QList<QWidget*>{parts.headerIcon, parts.headerTitle, nullptr, group, parts.floatBtn, parts.closeBtn};
    while (QLayoutItem* item = row->takeAt(0)) delete item;   // the items, never their widgets
    for (QWidget* x : order) {
      if (x) row->addWidget(x);
      else row->addStretch(1);
    }
  }

  void fitChatToSkin(const ChatTitleBarParts& parts, QLayout* transcript) {
    const QMargins pad = support::skinLook().chatHeaderPad();
    arrangeChatTitleBar(parts, support::skinTraits().hasCloseLight, pad);
    const bool compact = pad.top() < 5;   // webcore's 3px strip: no room for the glyph's 2px optical drop
    parts.headerIcon->setFixedSize(16, compact ? 16 : 18);
    parts.headerIcon->setContentsMargins(0, compact ? 0 : 2, 0, 0);
    // .chat-transcript padding 10px; a bevel's 2px stand inside it in the browser, past the body's 1px margin here.
    const int bevel = support::skinTraits().hasBevelChrome ? 1 : 0;
    if (transcript) transcript->setContentsMargins(10 - bevel, 10, 10 - bevel, 10);
  }

}  // namespace stencil::gui

