#pragma once
// The Host page's Projects to share: a folding header (FoldSection.hpp: its chevron, the words and how
// many are ticked, "2 of 7") with Select all / Clear all at its end, then the list, or the line that
// stands in for it when there is nothing saved. Before hosting a tick is remembered for Start hosting;
// while hosting it shares or takes back that project at once. Browser twin: ui/pair/hostTab.js.
#include "PairDialog.hpp"

#include <QObject>
#include <functional>
#include <utility>

class QListWidget;

namespace stencil::gui {

  class FoldSection;

  class PairShareList : public QObject {
   public:
    struct Hooks {
      std::function<PairDialog::State()> state;
      std::function<void(const QString& id, bool on)> share;   // as host: a ticked project shared at once, an unticked one taken back
    };
    PairShareList(Hooks hooks, QDialog* dlg) : QObject(dlg), hooks(std::move(hooks)), dlg(dlg) {}

    QWidget* build(QTabWidget* tabs, QWidget* tab, const QList<PairDialog::ShareRow>& rows);
    QStringList tickedIds() const;
    // A guest ticks nothing; while hosting the ticks are what the guests may open (`s.shared`).
    void gate(const PairDialog::State& s, bool hosting, bool guest);

   private:
    void countShares();
    void tickAll();

    Hooks hooks;
    QDialog* dlg;
    FoldSection* shareFold = nullptr;
    QPushButton* shareAll = nullptr;
    QListWidget* shareList = nullptr;
  };

}  // namespace stencil::gui
