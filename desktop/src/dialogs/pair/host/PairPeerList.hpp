#pragma once
// The Host page's Connected guests: a folding section (FoldSection.hpp) shown while a guest is in, a
// Connections-style row per guest — the connected dot, its name, what it may do (Viewer or Editor, §6b), the
// eight digits the two of them show and a trash button that ends that guest's link alone (contracts/pair §5
// `bye removed`). Browser twin: ui/pair/host/guests.js.
#include "PairDialog.hpp"

#include <QObject>
#include <functional>
#include <utility>

namespace stencil::gui {

  class FoldSection;

  class PairPeerList : public QObject {
   public:
    struct Hooks {
      std::function<void(int guestId)> removeGuest;
      std::function<void(int id, const QString& access)> setGuestAccess;
      std::function<RowDust()> motion;   // how a row comes and goes
      std::function<void()> refresh;
    };
    PairPeerList(Hooks hooks, QDialog* dlg) : QObject(dlg), hooks(std::move(hooks)), dlg(dlg) {}

    QWidget* build(QTabWidget* tabs, QWidget* tab);
    // Only the rows whose guest came or went change; the section shows while hosting with a guest in. True
    // when the window must refit.
    bool sync(const PairDialog::State& s);

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    static constexpr int GUEST_ROWS_SHOWN = 4;  // the connected guests scroll past this many
    struct PeerRow { PairDialog::Peer peer; QFrame* row = nullptr; QComboBox* access = nullptr; };

    QFrame* guestRow(const PairDialog::Peer& p);
    void sizeGuestList();
    void elideName(QLabel* name);

    Hooks hooks;
    QDialog* dlg;
    QTabWidget* tabs = nullptr;
    QWidget* guestSection = nullptr;
    FoldSection* guestFold = nullptr;
    QScrollArea* guestScroll = nullptr;
    QVBoxLayout* guestList = nullptr;
    QList<PeerRow> peerRows;
  };

}  // namespace stencil::gui
