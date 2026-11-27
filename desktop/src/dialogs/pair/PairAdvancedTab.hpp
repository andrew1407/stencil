#pragma once
// The Pairing window's Advanced page (contracts/pair/pair-contract.md §8): a STUN address, and a TURN
// relay's address, username and password held for this session only (app/pair/TurnLogin), the
// password never shown back; each address is refused when entered. Browser twin: ui/pair/modal.js
// wireTurn and markup.js advancedPanel.
#include "PairConfig.hpp"

#include <QWidget>
#include <functional>

class QLineEdit;
class QPushButton;

namespace stencil::gui {

  class PairAdvancedTab : public QWidget {
    Q_OBJECT
   public:
    struct Hooks {
      std::function<QString()> stun;
      std::function<void(const QString& stun)> setStun;
      // The held relay login, or an empty one.
      std::function<stencil::net::pair::TurnServer()> turn;
      std::function<void(const stencil::net::pair::TurnServer& login)> holdTurn;
      std::function<void()> forgetTurn;
    };
    using Say = std::function<void(const QString& note, bool failed)>;

    PairAdvancedTab(Hooks hooks, Say say, QWidget* parent);
    // Re-reads the login once it came or went (forgotten, expired); what is being typed stays.
    void refresh();

   protected:
    void showEvent(QShowEvent* event) override;

   private:
    QLineEdit* field(const char* objectName, const QString& placeholder, const QString& name);
    QWidget* buildTurnHead();
    void commitStun();
    void commitTurn();
    void sync();

    Hooks h;
    Say say;
    QLineEdit* stunField = nullptr;
    QLineEdit* turnField = nullptr;
    QLineEdit* userField = nullptr;
    QLineEdit* passField = nullptr;
    QPushButton* forgetBtn = nullptr;
    bool shownHeld = false;
  };

}  // namespace stencil::gui
