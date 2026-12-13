#pragma once
// The Host page's guests by code: New invite copies a code and opens a card for that guest — their answer,
// Let in, the code again, Cancel; a card whose invite expired or was spent on a failed connection offers a
// new invite for the same guest (contracts/pair §8). The hint stands in for the cards, which scroll past two
// and a half. Browser twin: ui/pair/invites.js.
#include "PairDialog.hpp"

#include <QObject>
#include <functional>
#include <utility>

namespace stencil::gui {

  class PairInviteCards : public QObject {
   public:
    struct Hooks {
      std::function<PairDialog::State()> state;
      std::function<void(PairDialog::Made done)> invite;
      std::function<void(int inviteId, const QString& answerCode, PairDialog::Done done)> letIn;
      std::function<void(int inviteId)> cancelInvite;
      std::function<bool(int inviteId)> inviteOpen;
      std::function<void(int id, const QString& access)> setInviteAccess;
      std::function<void(const QString& text, bool failed)> say;   // the window's line
      std::function<void(const QString& text)> tell;               // a confirmation: a toast
      std::function<void(const QString& text, const QString& what)> copyText;
      std::function<void(QLineEdit* field)> pasteInto;
      std::function<void()> refresh;
      std::function<RowDust()> motion;          // how a card, its fields and the hint come and go
      std::function<void(int before)> connecting;   // a guest let in: "is connecting" waits for one more than `before`
    };
    PairInviteCards(Hooks hooks, QDialog* dlg) : QObject(dlg), hooks(std::move(hooks)), dlg(dlg) {}

    // The section's header carries New invite at its right, the browser's .pair-section-row.
    void build(QTabWidget* tabs, QWidget* tab, QVBoxLayout* v);
    void sizeCards();
    // A waiting card whose invite was withdrawn says so, and one the user left alone takes Settings' default;
    // no longer hosting, every card goes. True when the window must refit.
    bool sync(bool hosting);
    void gate(const PairDialog::State& s, bool hosting, bool guest, const QString& noRtc);
    void withdrawAll();   // the window closing: every open invite is cancelled, no card re-read

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    static constexpr int CARD_GAP = 8;
    static constexpr double CARDS_SHOWN = 2.5;   // half a card peeks out: the list scrolls
    // One guest's card, its number kept across the invites a renewal mints for it.
    enum class Phase { WAITING, CONNECTING, WITHDRAWN };
    struct InviteCard {
      int guest = 0;
      int id = 0;
      QString code;
      Phase phase = Phase::WAITING;
      QWidget* slot = nullptr;   // the box and the gap above it, which come and go together
      QWidget* box = nullptr;
      QLabel* caption = nullptr;
      QWidget* answerRow = nullptr;
      QLineEdit* answer = nullptr;
      QPushButton* letIn = nullptr;
      QPushButton* again = nullptr;
      QPushButton* renew = nullptr;
      QPushButton* cancel = nullptr;
      QComboBox* access = nullptr;
      QHBoxLayout* buttons = nullptr;
    };

    // A fresh invite for guest `guest`'s card, or for a new card when 0 (PairInviteCardsMint.cpp).
    void mintInvite(int guest);
    void addCard(int id, const QString& code);
    void renewCard(int guest, int id, const QString& code);
    void setPhase(InviteCard& c, Phase phase, const QString& why = QString());
    InviteCard* card(int guest);
    void letIn(int guest);   // PairInviteCardsLetIn.cpp
    void removeCard(int guest);
    void dropCards();
    bool syncGuests();
    int cardsHeight() const;
    void fitCardButtons();
    void settleAfterSlides(const QList<QWidget*>& rows);

    Hooks hooks;
    QDialog* dlg;
    QTabWidget* tabs = nullptr;
    QLabel* guestsHint = nullptr;
    QWidget* cardsRow = nullptr;
    QScrollArea* cardScroll = nullptr;
    QVBoxLayout* cardList = nullptr;
    QPushButton* inviteBtn = nullptr;
    QList<InviteCard> cards;
    bool refitQueued = false;
    int guestNumber = 0;
    bool minting = false;   // an invite gathering its addresses: New invite waits for it
  };

}  // namespace stencil::gui
