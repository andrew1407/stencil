// The Host page's Projects to share: a folding header (FoldSection.hpp: its chevron, the words and how
// many are ticked, "2 of 7") with Select all / Clear all at its end, then the list, or the line that
// stands in for it when there is nothing saved. Before hosting a tick is remembered for Start hosting;
// while hosting it shares or takes back that project at once. Browser twin: ui/pair/hostTab.js.
#include "FoldSection.hpp"
#include "PairDialog.hpp"
#include "iconSet.hpp"
#include "tipContent.hpp"

#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace stencil::gui {

  namespace {
    constexpr int SHARE_ROWS_SHOWN = 4;   // the list scrolls past this many projects

    bool isHosting(const PairDialog::Hooks& h) {
      const PairDialog::State s = h.state ? h.state() : PairDialog::State();
      return s.role == QLatin1String("host") && s.status == QLatin1String("hosting");
    }
  }  // namespace

  QWidget* PairDialog::buildShares(QWidget* tab, const QList<ShareRow>& rows) {
    auto* section = new QWidget(tab);
    auto* v = new QVBoxLayout(section);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    shareAll = new QPushButton(section);
    shareAll->setObjectName(QStringLiteral("pairShareAll"));
    shareAll->setAutoDefault(false);
    makeModalCta(shareAll);
    connect(shareAll, &QPushButton::clicked, this, &PairDialog::tickAll);
    shareFold = new FoldSection(this, tabs, section, tr("Projects to share"), QStringLiteral("pairShare"), shareAll);
    v->addWidget(shareFold->head());
    shareList = new QListWidget(shareFold->body());
    shareList->setObjectName(QStringLiteral("pairShareList"));
    shareList->setSelectionMode(QAbstractItemView::NoSelection);   // a tick is the choice; no row is picked
    for (const ShareRow& r : rows) {
      auto* item = new QListWidgetItem(r.open ? tr("%1 (open)").arg(r.name) : r.name, shareList);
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
      if (h.share && isHosting(h)) h.share(item->data(Qt::UserRole).toString(), item->checkState() == Qt::Checked);
    });
    shareFold->bodyLayout()->addWidget(shareList);
    if (rows.isEmpty()) {
      auto* empty = new QLabel(tr("No saved projects yet — save a project to share it"), shareFold->body());
      empty->setObjectName(QStringLiteral("pairHint"));
      empty->setWordWrap(true);
      shareFold->bodyLayout()->addWidget(empty);
    }
    v->addWidget(shareFold->body());
    countShares();
    return section;
  }

  void PairDialog::countShares() {
    int ticked = 0;
    for (int i = 0; i < shareList->count(); ++i) ticked += shareList->item(i)->checkState() == Qt::Checked;
    QLabel* count = shareFold->count();
    count->setText(shareList->count() ? tr("%1 of %2").arg(ticked).arg(shareList->count()) : QString());
    count->setVisible(shareList->count() > 0);
    const bool every = shareList->count() > 0 && ticked == shareList->count();
    shareAll->setText(every ? tr("Clear all") : tr("Select all"));
    shareAll->setIcon(labelIcon(QStringLiteral("check"), modalCtaInk(), 15));   // both words, as the browser's
    setTipBase(shareAll, every ? tr("Untick every project") : tr("Tick every project to share"));
  }

  // Every row ticked, or every row unticked when all already are; the list stays as it is folded.
  void PairDialog::tickAll() {
    bool every = shareList->count() > 0;
    for (int i = 0; i < shareList->count(); ++i) every &= shareList->item(i)->checkState() == Qt::Checked;
    const Qt::CheckState to = every ? Qt::Unchecked : Qt::Checked;
    const bool isLive = h.share && isHosting(h);
    for (int i = 0; i < shareList->count(); ++i) {
      QListWidgetItem* item = shareList->item(i);
      if (item->checkState() == to) continue;
      {
        const QSignalBlocker quiet(shareList);
        item->setCheckState(to);
      }
      if (isLive) h.share(item->data(Qt::UserRole).toString(), to == Qt::Checked);
    }
    countShares();
  }

  QStringList PairDialog::tickedIds() const {
    QStringList ids;
    for (int i = 0; i < shareList->count(); ++i) {
      const QListWidgetItem* item = shareList->item(i);
      if (item->checkState() == Qt::Checked) ids << item->data(Qt::UserRole).toString();
    }
    return ids;
  }

}  // namespace stencil::gui
