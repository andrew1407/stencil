#include "ChatDock.hpp"
#include "chatDockShared.hpp"
#include "PillSplitter.hpp"

#include "scrollReveal.hpp"
#include "../../support/modal/modalReveal.hpp"
#include "../../support/tune/motionTable.hpp"

#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QJsonObject>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVariantAnimation>

namespace stencil::gui {

  using namespace chatdock;

  namespace {
    constexpr int JUMP_SCROLL_MS = 220;   // the jump-to-top / -latest glide

    // A jump pill (browser .chat-jumps): ghosted at rest, hidden until the log outgrows the view.
    QToolButton* makeJumpButton(QScrollArea* scroll, QObject* filter, const QString& tip) {
      auto* b = new QToolButton(scroll);
      b->setObjectName(QStringLiteral("chatJumpBtn"));   // auto-raised: a skin's hovered glyph (QIcon::Active) shows only then
      b->setAutoRaise(true); b->setToolTip(tip);
      b->setCursor(Qt::PointingHandCursor);
      b->setFixedSize(28, 28);
      b->setIconSize(QSize(14, 14));
      auto* fx = new QGraphicsOpacityEffect(b);
      fx->setOpacity(GHOST_REST_OPACITY);
      b->setGraphicsEffect(fx);
      b->installEventFilter(filter);
      b->hide();
      return b;
    }

    void glideScroll(QScrollBar* sb, bool top) {
      if (support::motionReduced()) { sb->setValue(top ? 0 : sb->maximum()); return; }
      auto* anim = new QVariantAnimation(sb);
      anim->setStartValue(sb->value());
      anim->setEndValue(top ? 0 : sb->maximum());
      anim->setEasingCurve(QEasingCurve::OutCubic);
      QObject::connect(anim, &QVariantAnimation::valueChanged, sb,
                       [sb](const QVariant& v) { sb->setValue(v.toInt()); });
      support::startTuned(anim, JUMP_SCROLL_MS, QAbstractAnimation::DeleteWhenStopped);
    }
  }  // namespace

  ChatDock::ChatDock(QWidget* parent) : QDockWidget("AI Assistant", parent) {
    setObjectName("llmChatDock");
    // NOT SelectionPanel's NoDockWidgetFeatures: this panel docks on all four sides and floats.
    setAllowedAreas(Qt::AllDockWidgetAreas);
    setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable |
                QDockWidget::DockWidgetClosable);
    // The dock SWALLOWS a drop that misses the composer, so none reaches the window's drop zone.
    setAcceptDrops(true);
    buildTitleBar();

    auto* body = new QWidget(this);
    body->setObjectName("chatBody");
    body->setAttribute(Qt::WA_StyledBackground);
    auto* col = new QVBoxLayout(body);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(6);

    // The SHARED pill grip (PillSplitter.hpp): a stylesheet handle stretched with the panel.
    log.splitter = new PillSplitter(Qt::Vertical, body);
    log.splitter->setObjectName("chatSplitter");
    log.splitter->setChildrenCollapsible(false);

    scroll = new QScrollArea(log.splitter);
    scroll->setWidgetResizable(true);
    // Never scrolls sideways: a long unbreakable token would slide the bubbles out of view.
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setMinimumHeight(100);
    log.transcript = new QWidget(scroll);
    log.transcriptLayout = new QVBoxLayout(log.transcript);
    log.transcriptLayout->setContentsMargins(10, 10, 10, 10);
    log.transcriptLayout->setSpacing(8);
    buildSuggestions();
    log.transcriptLayout->addStretch(1);
    scroll->setWidget(log.transcript);
    // browser .reveal-item (css/animations/reveal/reveal.css); parented to scroll.
    reveal = new ScrollReveal(scroll, support::motionTable().value(QLatin1String("REVEAL_SMOOTH_FEATHER_PX")).toInt(12));
    scroll->viewport()->installEventFilter(this);
    // Jump pills (browser .chat-jumps): both mid-log, neither while the log fits.
    log.jumpTop = makeJumpButton(scroll, this, QStringLiteral("Jump to the beginning"));
    log.jumpBottom = makeJumpButton(scroll, this, QStringLiteral("Jump to the latest message"));
    connect(scroll->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] {
      // Chat stickiness: scrolling away releases the follow pin; a jump to the end re-arms it.
      const auto* bar = scroll->verticalScrollBar();
      stickToBottom = bar->maximum() - bar->value() <= STICKY_BOTTOM_PX;
      updateJumpButtons();
    });
    connect(scroll->verticalScrollBar(), &QScrollBar::rangeChanged, this, [this] {
      auto* bar = scroll->verticalScrollBar();
      if (stickToBottom && bar->value() < bar->maximum()) bar->setValue(bar->maximum());
      updateJumpButtons();
    });
    connect(log.jumpTop, &QToolButton::clicked, this, [this] { glideScroll(scroll->verticalScrollBar(), true); });
    connect(log.jumpBottom, &QToolButton::clicked, this, [this] { glideScroll(scroll->verticalScrollBar(), false); });
    log.splitter->addWidget(scroll);
    buildComposer();

    log.splitter->addWidget(log.inputArea);
    // The pill centres on the handle (= the dock); the context-menu panel differs on purpose.
    log.splitter->setStretchFactor(0, 1);
    log.splitter->setStretchFactor(1, 0);
    // A tall transcript over a compact composer.
    log.splitter->setSizes({360, 96});
    col->addWidget(log.splitter, 1);

    setWidget(body);
    setMinimumWidth(260);
    // Deferred one tick so it lands AFTER Qt's own tear-off geometry.
    connect(this, &QDockWidget::topLevelChanged, this, [this](bool floating) {
      updatePlacementState();
      if (!floating) return;
      QTimer::singleShot(0, this, [this] {
        if (isFloating() && !modalShape) resize(compactPopover ? compactDefaultSize() : floatingDefaultSize());
      });
    });
    connect(this, &QDockWidget::dockLocationChanged, this,
            [this](Qt::DockWidgetArea) { updatePlacementState(); });
    setProviderStatus(QString(), ProviderStatus::UNKNOWN);
  }
}  // namespace stencil::gui
