// The Other Stencil windows section: a folding header with Refresh at its end over one row per window
// that answered, each row's Viewer / Editor kept across a refresh, its Invite hidden for Cancel while
// that invite waits. Browser twin: ui/pair/hostTab.js renderTabs and wireTabInvites.
#include "PairWindowsSection.hpp"
#include "FoldSection.hpp"
#include "PairConfig.hpp"
#include "PairDialog.hpp"
#include "iconSpin.hpp"
#include "modalChrome.hpp"
#include "tipContent.hpp"

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QSet>
#include <QStringList>
#include <QVBoxLayout>

namespace stencil::gui {

  namespace {
    constexpr int ROW_PAD = 4;       // px above and below each window's row (browser .pair-tabs-list li)
    constexpr int RULE_GAP = 6;      // browser .pair-section-row: SECTION_GAP less the page's BODY_SPACING
  }  // namespace

  PairWindowsSection::PairWindowsSection(Hooks hooks, QDialog* dlg, QTabWidget* tabs, QWidget* parent, AccessCombo combo,
                                         Say say)
      : QWidget(parent), h(std::move(hooks)), dlg(dlg), tabs(tabs), combo(std::move(combo)), say(std::move(say)) {
    setObjectName(QStringLiteral("pairWindows"));
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    auto* refresh = new QPushButton(tr("Refresh"), this);
    refresh->setObjectName(QStringLiteral("pairWindowsRefresh"));
    refresh->setAutoDefault(false);
    makeModalCta(refresh, QStringLiteral("refresh"));
    setTipBase(refresh, tr("Look for other Stencil windows on this machine"));
    connect(refresh, &QPushButton::clicked, this, [this, refresh] {
      support::spinIconOnce(refresh);
      refreshList();
    });
    fold = new FoldSection(dlg, tabs, this, tr("Other Stencil windows"), QStringLiteral("pairWindows"), refresh);
    v->addWidget(fold->head());
    list = new QVBoxLayout;
    list->setContentsMargins(0, 0, 0, 0);
    list->setSpacing(0);
    fold->bodyLayout()->addLayout(list);
    empty = new QLabel(tr("No other windows found"), fold->body());
    empty->setObjectName(QStringLiteral("pairHint"));
    fold->bodyLayout()->addWidget(empty);
    v->addWidget(fold->body());
    auto* rule = new QWidget(this);
    auto* r = new QVBoxLayout(rule);
    r->setContentsMargins(0, RULE_GAP + BODY_SPACING, 0, RULE_GAP);
    r->addWidget(modalDivider(rule));
    v->addWidget(rule);
    refreshList();
  }

  // The window is going: what a withdrawal says back has nowhere to land.
  PairWindowsSection::~PairWindowsSection() {
    QStringList waiting;
    for (auto it = lines.cbegin(); it != lines.cend(); ++it)
      if (it->isWaiting) waiting << it.key();
    lines.clear();
    say = {};
    dlg = nullptr;
    for (const QString& id : waiting)
      if (h.cancel) h.cancel(id);
  }

  void PairWindowsSection::refreshList() {
    if (!h.discover) return;
    const int seq = ++roll;
    QPointer<PairWindowsSection> self(this);
    h.discover([self, seq](const QList<Window>& found) {
      if (self && self->roll == seq) self->render(found);
    });
  }

  void PairWindowsSection::render(const QList<Window>& found) {
    QSet<QString> seen;
    for (const Window& w : found) seen.insert(w.id);
    for (const QString& id : lines.keys()) {
      if (seen.contains(id) || lines.value(id).isWaiting) continue;
      lines.take(id).row->deleteLater();
      chosen.remove(id);
    }
    for (const Window& w : found)
      if (!lines.contains(w.id)) addRow(w);
    fold->count()->setText(lines.isEmpty() ? QString() : QString::number(lines.size()));
    empty->setVisible(lines.isEmpty());
    refit();
  }

  // The label is a peer's bytes: plain text, cut to the room the row leaves it, whole in its tooltip.
  void PairWindowsSection::addRow(const Window& w) {
    Line l;
    auto* row = new QFrame(fold->body());
    row->setObjectName(QStringLiteral("pairWindowRow"));
    l.row = row;
    auto* line = new QHBoxLayout(row);
    line->setContentsMargins(0, ROW_PAD, 0, ROW_PAD);
    line->setSpacing(8);
    auto* name = new QLabel(w.label, row);
    name->setObjectName(QStringLiteral("pairWindowName"));
    name->setTextFormat(Qt::PlainText);
    name->setToolTip(w.label);
    name->setAccessibleName(w.label);
    name->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    line->addWidget(name, 1, Qt::AlignVCenter);
    const QString id = w.id;
    l.access = combo(chosen.value(id, stencil::net::pair::newGuestAccess()), row, [this, id](const QString& a) {
      chosen.insert(id, a);
      if (h.setAccess) h.setAccess(id, a);
    });
    line->addWidget(l.access);
    // The choice and the buttons beside it take the row's one height, the tallest of them (user report).
    l.access->setSizePolicy(l.access->sizePolicy().horizontalPolicy(), QSizePolicy::Preferred);
    l.cancel = new QPushButton(tr("Cancel"), row);
    l.cancel->setObjectName(QStringLiteral("pairWindowCancel"));
    l.cancel->setAutoDefault(false);
    makeModalDanger(l.cancel, QStringLiteral("x"));
    setTipBase(l.cancel, tr("Withdraw this invite"));
    l.cancel->hide();
    connect(l.cancel, &QPushButton::clicked, this, [this, id] { if (h.cancel) h.cancel(id); });
    l.cancel->setSizePolicy(l.cancel->sizePolicy().horizontalPolicy(), QSizePolicy::Preferred);
    line->addWidget(l.cancel);
    l.invite = new QPushButton(tr("Invite"), row);
    l.invite->setObjectName(QStringLiteral("pairWindowInvite"));
    l.invite->setAutoDefault(false);
    makeModalCta(l.invite, QStringLiteral("peers"));
    setTipBase(l.invite, tr("Invite this window to co-edit"));
    connect(l.invite, &QPushButton::clicked, this, [this, id] { invite(id); });
    l.invite->setSizePolicy(l.invite->sizePolicy().horizontalPolicy(), QSizePolicy::Preferred);
    line->addWidget(l.invite);
    list->addWidget(row);
    lines.insert(id, l);
  }

  void PairWindowsSection::invite(const QString& id) {
    if (!h.invite || !lines.contains(id) || lines[id].isWaiting) return;
    Line& l = lines[id];
    l.isWaiting = true;
    l.invite->hide();
    l.cancel->show();
    say(tr("Gathering this machine's addresses…"), false);
    QPointer<PairWindowsSection> self(this);
    const QString access = l.access ? l.access->currentData().toString() : stencil::net::pair::newGuestAccess();
    h.invite(id, access, [self, id](bool ok, const QString& why, bool withdrawn) {
      if (self) self->settle(id, ok, why, withdrawn);
    });
  }

  void PairWindowsSection::settle(const QString& id, bool ok, const QString& why, bool withdrawn) {
    if (lines.contains(id)) {
      Line& l = lines[id];
      l.isWaiting = false;
      l.cancel->hide();
      l.invite->show();
    }
    if (!say) return;
    if (ok) say(QString(), false);
    else if (withdrawn) say(tr("Invite withdrawn"), false);
    else say(tr("Pairing failed — %1").arg(why), true);
    // A window let in is pairing now: it answers no roll call, and its row goes.
    if (ok) refreshList();
  }

  void PairWindowsSection::refit() {
    if (dlg && tabs && !FoldSection::sliding(dlg)) PairDialog::fitToPage(dlg, tabs);
  }

}  // namespace stencil::gui
