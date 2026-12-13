// PairShareList (PairShareList.hpp): the Host page's Projects to share, its count and Select all / Clear all,
// and what a host's ticks share at once. Browser twin: ui/pair/hostTab.js.
#include "PairShareList.hpp"
#include "FoldSection.hpp"
#include "iconSet.hpp"
#include "modalChrome.hpp"
#include "tipContent.hpp"

#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace stencil::gui {

  namespace {
    constexpr int SHARE_ROWS_SHOWN = 4;   // the list scrolls past this many projects

    bool isHosting(const PairShareList::Hooks& h) {
      const PairDialog::State s = h.state ? h.state() : PairDialog::State();
      return s.role == QLatin1String("host") && s.status == QLatin1String("hosting");
    }
  }  // namespace

  QWidget* PairShareList::build(QTabWidget* tabs, QWidget* tab, const QList<PairDialog::ShareRow>& rows) {
    auto* section = new QWidget(tab);
    auto* v = new QVBoxLayout(section);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    shareAll = new QPushButton(section);
    shareAll->setObjectName(QStringLiteral("pairShareAll"));
    shareAll->setAutoDefault(false);
    makeModalCta(shareAll);
    connect(shareAll, &QPushButton::clicked, this, &PairShareList::tickAll);
    shareFold = new FoldSection(dlg, tabs, section, PairDialog::tr("Projects to share"), QStringLiteral("pairShare"), shareAll);
    v->addWidget(shareFold->head());
    shareList = new QListWidget(shareFold->body());
    shareList->setObjectName(QStringLiteral("pairShareList"));
    shareList->setSelectionMode(QAbstractItemView::NoSelection);   // a tick is the choice; no row is picked
    for (const PairDialog::ShareRow& r : rows) {
      auto* item = new QListWidgetItem(r.open ? PairDialog::tr("%1 (open)").arg(r.name) : r.name, shareList);
      item->setData(Qt::UserRole, r.id);
      item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
      item->setCheckState(r.open ? Qt::Checked : Qt::Unchecked);
    }
    shareList->ensurePolished();
    const int shown = std::min<int>(int(rows.size()), SHARE_ROWS_SHOWN);
    if (shown > 0) shareList->setFixedHeight(shown * shareList->sizeHintForRow(0) + 2 * shareList->frameWidth());
    shareList->setVisible(!rows.isEmpty());
    connect(shareList, &QListWidget::itemChanged, this, [this](QListWidgetItem* item) {
      countShares();
      if (hooks.share && isHosting(hooks)) hooks.share(item->data(Qt::UserRole).toString(), item->checkState() == Qt::Checked);
    });
    shareFold->bodyLayout()->addWidget(shareList);
    if (rows.isEmpty()) {
      auto* empty = new QLabel(PairDialog::tr("No saved projects yet — save a project to share it"), shareFold->body());
      empty->setObjectName(QStringLiteral("pairHint"));
      empty->setWordWrap(true);
      shareFold->bodyLayout()->addWidget(empty);
    }
    v->addWidget(shareFold->body());
    countShares();
    return section;
  }

  void PairShareList::countShares() {
    int ticked = 0;
    for (int i = 0; i < shareList->count(); ++i) ticked += shareList->item(i)->checkState() == Qt::Checked;
    QLabel* count = shareFold->count();
    count->setText(shareList->count() ? PairDialog::tr("%1 of %2").arg(ticked).arg(shareList->count()) : QString());
    count->setVisible(shareList->count() > 0);
    const bool every = shareList->count() > 0 && ticked == shareList->count();
    shareAll->setText(every ? PairDialog::tr("Clear all") : PairDialog::tr("Select all"));
    setCtaIcon(shareAll, QStringLiteral("check"), 15);   // both words, as the browser's
    setTipBase(shareAll, every ? PairDialog::tr("Untick every project") : PairDialog::tr("Tick every project to share"));
  }

  // Every row ticked, or every row unticked when all already are; the list stays as it is folded.
  void PairShareList::tickAll() {
    bool every = shareList->count() > 0;
    for (int i = 0; i < shareList->count(); ++i) every &= shareList->item(i)->checkState() == Qt::Checked;
    const Qt::CheckState to = every ? Qt::Unchecked : Qt::Checked;
    const bool isLive = hooks.share && isHosting(hooks);
    for (int i = 0; i < shareList->count(); ++i) {
      QListWidgetItem* item = shareList->item(i);
      if (item->checkState() == to) continue;
      {
        const QSignalBlocker quiet(shareList);
        item->setCheckState(to);
      }
      if (isLive) hooks.share(item->data(Qt::UserRole).toString(), to == Qt::Checked);
    }
    countShares();
  }

  void PairShareList::gate(const PairDialog::State& s, bool hosting, bool guest) {
    shareList->setEnabled(!guest);
    PairDialog::gate(shareAll, !guest && shareList->count() > 0,
                     guest ? PairDialog::tr("Only the host shares projects") : PairDialog::tr("No saved projects to tick"));
    if (hosting) {   // the ticks are what the guests may open, a project the editor led them to included
      const QSignalBlocker quiet(shareList);
      for (int i = 0; i < shareList->count(); ++i) {
        QListWidgetItem* item = shareList->item(i);
        item->setCheckState(s.shared.contains(item->data(Qt::UserRole).toString()) ? Qt::Checked : Qt::Unchecked);
      }
      countShares();
    }
  }

  QStringList PairShareList::tickedIds() const {
    QStringList ids;
    for (int i = 0; i < shareList->count(); ++i) {
      const QListWidgetItem* item = shareList->item(i);
      if (item->checkState() == Qt::Checked) ids << item->data(Qt::UserRole).toString();
    }
    return ids;
  }

}  // namespace stencil::gui
