#pragma once
// Following the host's editor (contracts/pair §6a): the host shares what its editor opens and leads
// every guest there, or to an empty editor; a guest opens what it is led to, asking once first when
// it joined with work of its own open. Browser twin: browser/js/net/pair/follow.js.
#include "PairSession.hpp"

#include <QObject>
#include <QString>
#include <functional>
#include <optional>

class QTimer;

namespace stencil::gui {

  class PairFollow : public QObject {
    Q_OBJECT
   public:
    struct Hooks {
      std::function<stencil::net::pair::PairSession*()> session;
      // The project the editor shows; empty for none.
      std::function<QString()> activeId;
      // The editor holds a picture or a project.
      std::function<bool()> hasWork;
      // The id the editor's project has under `address`, or "" when it is not one of that peer's.
      std::function<QString(const QString& address)> linkedTo;
      std::function<void(const QString& id)> share;
      std::function<QString(const QString& id)> projectName;
      std::function<bool(const QString& hostName, const QString& projectName)> confirm;
      std::function<void(const QString& address, const QString& id, const QString& name)> open;
      std::function<void()> clear;
    };

    PairFollow(Hooks hooks, QObject* parent);

    // On unless the user turned it off (stateDir()/pairFollow.json); a missing or bad file reads as on.
    // Read from the file once per state dir and kept: writeOn is the one thing that changes it.
    static bool readOn();
    static void writeOn(bool on);
    bool isOn() const { return readOn(); }
    void setOn(bool on);

    // As host, from the event loop: the guests are told what the editor shows. `share` false (after
    // an unshare) never re-shares the open project; it leads to an empty editor instead.
    void lead(bool share = true);
    // As guest: the host's editor moved to `f.projectId` (empty: to an empty editor).
    void follow(const stencil::net::pair::PairFocus& f);
    // The guest's join settled: the lead that came during it is followed now.
    void joined();
    void reset();

   private:
    void leadNow(bool share);

    Hooks h;
    QTimer* leadTimer;
    bool leadShares = true;
    int seq = 0;           // a newer lead or follow supersedes one still waiting on an answer
    bool asked = false;    // a guest asks at most once per pairing, on the first lead
    bool asking = false;   // that question is on screen: a lead arriving under it is parked in `pending`
    std::optional<stencil::net::pair::PairFocus> pending;
  };

}  // namespace stencil::gui
