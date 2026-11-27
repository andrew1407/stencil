#pragma once
// A guest's own local projects it saved to its host (contracts/pair §7), linked in memory for the
// pairing's life only, since a pair address is never saved: the Projects window shows the host row for
// each, and the pairing's end gives each back as a plain local project. An editor on the host's other
// work holds no local project here. Browser twin: browser/js/net/pair/links.js and guestEnd.js.
#include "PairConfig.hpp"

#include <QHash>
#include <QString>
#include <functional>

namespace stencil::gui {

  // What a guest's window does once its pairing ends, or the host stops sharing a project: `keep` takes
  // the canvas back as that local project, `clear` empties the editor, `unlink` drops its pair link.
  struct GuestEnd {
    QString keep;
    bool clear = false;
    bool unlink = false;
  };

  class PairLinks {
   public:
    // The joined host's address, or "" while this window is not a joined guest.
    explicit PairLinks(std::function<QString()> liveAddress) : live(std::move(liveAddress)) {}

    // The guest's own `localId` now stands for the host's `remoteId` at `address`; any other address is ignored.
    void note(const QString& localId, const QString& address, const QString& remoteId) {
      if (localId.isEmpty() || remoteId.isEmpty() || address.isEmpty() || address != live()) return;
      for (auto it = byLocal.begin(); it != byLocal.end();)
        it = it.value() == remoteId && it.key() != localId ? byLocal.erase(it) : std::next(it);
      byLocal.insert(localId, remoteId);
    }
    // Local id → host id, empty while not joined.
    QHash<QString, QString> all() const { return live().isEmpty() ? QHash<QString, QString>() : byLocal; }
    // The local project standing for the host's `remoteId`, or ""; read on the pairing's end too, before clear().
    QString find(const QString& remoteId) const { return remoteId.isEmpty() ? QString() : byLocal.key(remoteId); }
    // The editor's link names whose work it shows: the guest's own saved project is kept, the host's clears.
    GuestEnd guestEnd(const QString& linkAddress, const QString& linkId) const {
      GuestEnd end;
      end.unlink = stencil::net::pair::isPairAddress(linkAddress);
      end.keep = end.unlink ? find(linkId) : QString();
      end.clear = end.unlink && end.keep.isEmpty();
      return end;
    }
    // The host stopped sharing `remoteId` (§6): an editor on it lets go, the guest's own project kept as its
    // own; the link is forgotten.
    GuestEnd drop(const QString& linkAddress, const QString& linkId, const QString& remoteId) {
      GuestEnd end;
      const QString local = find(remoteId);
      end.unlink = stencil::net::pair::isPairAddress(linkAddress) && linkAddress == live() && linkId == remoteId;
      end.keep = end.unlink ? local : QString();
      end.clear = end.unlink && local.isEmpty();
      if (!local.isEmpty()) byLocal.remove(local);
      return end;
    }
    void clear() { byLocal.clear(); }

   private:
    std::function<QString()> live;
    QHash<QString, QString> byLocal;
  };

}  // namespace stencil::gui
