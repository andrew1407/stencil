#pragma once
// The window's pairing with the other Stencil windows of this machine (contracts/pair §8): as host an
// invite per window over the WindowRelay, let in through the controller as a code invite is; as guest an
// invite asked about once and answered through joinCode. Browser twins: browser/js/net/pair/rtc/tabInvites.js
// and ui/pair/modal.js onTabOffer.
#include "PairWindowsSection.hpp"

#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <functional>

class QDialog;
class QWidget;

namespace stencil::net::pair { class WindowRelay; }

namespace stencil::gui {

  class PairController;

  class PairWindows : public QObject {
    Q_OBJECT
   public:
    // `relay` is taken; `window` is where the question shows; `name` is the editor's project name.
    PairWindows(PairController* c, stencil::net::pair::WindowRelay* relay, QWidget* window, std::function<QString()> name);

    // Gives `c` its windows when the app installed a relay (signaling().windows); otherwise leaves it without.
    static void attach(PairController* c, QWidget* window, std::function<QString()> name);
    // A window as the others list it (browser tabLabel).
    static QString label(const QString& name);
    // The roll's labels, a second one that reads the same numbered.
    static QList<PairWindowsSection::Window> labelled(const QList<QPair<QString, QString>>& idAndName);
    // The Pairing window's section over this relay.
    PairWindowsSection::Hooks sectionHooks();

    void open(const QString& windowId, const QString& access, PairWindowsSection::Done done);
    void cancel(const QString& windowId);
    void setAccess(const QString& windowId, const QString& access);
    stencil::net::pair::WindowRelay* getRelay() const { return relay; }

   private:
    struct Pending {
      int seq = 0;
      int inviteId = 0;   // 0 while the offer still gathers
      QString access;
      PairWindowsSection::Done done;
      bool isLettingIn = false;   // answered: the controller holds the invite as spent from here on
    };
    void offered(int offerId, const QString& hostName, const QString& code);
    void ask(int offerId, const QString& hostName, const QString& code);
    void join(int offerId, const QString& code);
    void heardWithdrawn(int offerId);
    // A controller invite that closed under a window invite still waiting on its answer takes it along.
    void followInvites();
    // Invite `seq` to `windowId` ends: its place goes and its caller hears how.
    void settle(const QString& windowId, int seq, bool ok, const QString& why, bool withdrawn);
    // The invite to `windowId` taken back from the other window and from the controller, then settled so.
    void drop(const QString& windowId, const QString& why, bool withdrawn);

    QPointer<PairController> c;
    stencil::net::pair::WindowRelay* relay;
    QPointer<QWidget> window;
    std::function<QString()> name;
    QHash<QString, Pending> pending;   // window id -> its invite, gone once it settles
    int lastSeq = 0;
    int asking = 0;                    // the offer whose question is on screen, 0 for none
    int joining = 0;                   // the offer this window answered and is joining by, 0 for none
    bool wasWithdrawn = false;
    QList<QDialog*> promptsBefore;     // the window's questions already open when this one was asked: never closed here
  };

}  // namespace stencil::gui
