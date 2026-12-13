// The Pairing window's Host page: following, the connected guests, the projects to share, then the invites
// by code, and Start hosting; Join is PairJoinPage, Advanced PairAdvancedTab. Browser twin: ui/pair/hostTab.js.
#include "PairDialog.hpp"
#include "pairPageLayout.hpp"
#include "PairInviteCards.hpp"
#include "PairPeerList.hpp"
#include "PairShareList.hpp"
#include "ShimmerOverlay.hpp"
#include "tipContent.hpp"
#include "UnderlineTabBar.hpp"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QVBoxLayout>

namespace stencil::gui {

  namespace {
    constexpr int SECTION_GAP = 16;       // browser .pair-section-row: each side of the hairline

    QWidget* sectionRule(QWidget* parent) {
      auto* w = new QWidget(parent);
      auto* v = new QVBoxLayout(w);
      v->setContentsMargins(0, SECTION_GAP - BODY_SPACING, 0, SECTION_GAP - BODY_SPACING);
      v->addWidget(modalDivider(w));
      return w;
    }
  }  // namespace

  QWidget* PairDialog::buildHostTab(const QList<ShareRow>& rows) {
    auto* tab = new QWidget(this);
    QVBoxLayout* v = pairPage::page(tab);
    followBox = new QCheckBox(tr("Guests follow my editor"), tab);
    followBox->setObjectName(QStringLiteral("pairFollow"));
    setTipBase(followBox, tr("Every guest opens what this editor opens, and clears when it clears; what it opens is shared"));
    followBox->setProperty(NO_SHIMMER_PROPERTY, true);   // a plain check (browser .pair-follow)
    connect(followBox, &QCheckBox::toggled, this, [this](bool on) { if (h.setFollow) h.setFollow(on); });
    chatShareBox = new QCheckBox(tr("Share the assistant chat"), tab);
    chatShareBox->setObjectName(QStringLiteral("pairChatShare"));
    setTipBase(chatShareBox, tr("One assistant chat for this editor and every guest: each guest sees this editor's chat, what "
                                "it already holds too, and its own chat is set aside; this editor's assistant answers everyone. "
                                "A viewer may ask, but not change anything"));
    chatShareBox->setProperty(NO_SHIMMER_PROPERTY, true);
    connect(chatShareBox, &QCheckBox::toggled, this, [this](bool on) { if (h.setChatShare) h.setChatShare(on); });
    v->addWidget(followBox);
    v->addWidget(chatShareBox);
    QWidget* guests = peerList->build(tabs, tab);
    static_cast<QVBoxLayout*>(guests->layout())->insertWidget(0, sectionRule(guests));   // comes and goes with its section
    v->addWidget(guests);
    QVBoxLayout* shares = pairPage::tight();
    shares->addWidget(sectionRule(tab));
    shares->addWidget(shareList->build(tabs, tab, rows));
    hostBtn = new QPushButton(tr("Start hosting"), tab);
    hostBtn->setObjectName(QStringLiteral("pairHost"));
    makeModalCta(hostBtn, QStringLiteral("peers"));   // browser #pair-host-start: a plain .btn-icon-text, no .primary
    setTipBase(hostBtn, tr("Share the ticked projects with the guests you let in"));
    connect(hostBtn, &QPushButton::clicked, this, &PairDialog::startHosting);
    hostRow = new QWidget(tab);
    QHBoxLayout* start = pairPage::buttonRow({hostBtn});
    start->setContentsMargins(0, BODY_SPACING, 0, 0);
    hostRow->setLayout(start);
    shares->addWidget(hostRow);
    v->addLayout(shares);
    v->addWidget(sectionRule(tab));
    if (h.windows.discover)
      v->addWidget(new PairWindowsSection(
          h.windows, this, tabs, tab,
          [this](const QString& a, QWidget* p, std::function<void(const QString&)> picked) { return accessCombo(a, p, std::move(picked)); },
          [this](const QString& text, bool failed) { say(text, failed); }));
    inviteCards->build(tabs, tab, v);
    return tab;
  }

  void PairDialog::startHosting() {
    if (!h.host) return;
    QPointer<PairDialog> self(this);
    h.host(shareList->tickedIds(), [self](bool ok, QString result) {
      if (!self) return;
      if (ok) self->tell(tr("Hosting as %1 — make an invite for each guest").arg(result));
      else self->say(result, true);
      self->refresh();
    });
  }

}  // namespace stencil::gui
