#pragma once
// The paired host as a place to keep work (contracts/pair §6a): its name where a server picker lists
// it, the question a guest's new image, frame or blank asks, and the rule that only the host replaces
// what the host owns. Projects' host rows are dialogs/projects/row/ProjectsRowHost.cpp, below app/.
// Browser twin: browser/js/ui/pair/guest/target.js (and rowItems.js).
#include "PairConfig.hpp"

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>
#include <optional>

namespace stencil::gui {

  class PairController;
  struct ProjectsPairParts;

  namespace pairTarget {

    // A guest's greyed bin says it.
    using stencil::net::pair::HOST_OWNS;

    struct Host {
      QString address;
      QString name;
    };
    // The pairing this window joined as a guest, once joined; nullopt otherwise.
    std::optional<Host> joinedHost(const PairController* c);
    // `address` is the joined host's: a link to it is one of the host's projects.
    bool hostOwns(const PairController* c, const QString& address);
    // Real servers only: a pairing's address is never a server.
    QStringList serverUrls(const QStringList& urls);
    // What a "Save to" picker offers: the servers, and the host while this window is its editor guest.
    QStringList targetUrls(const PairController* c, const QStringList& urls);
    // "Host · <name>" for the joined host, else the url itself.
    QString targetLabel(const PairController* c, const QString& url);
    // Where a row or a toast says a project lives: a server's url, a joined host by name, else "Paired host".
    QString hostBadgeLabel(const PairController* c, const QString& url);
    // Where a sentence says a project went: a server's url, or "the host" for a pairing's address (§7).
    inline QString spokenPlace(const QString& url) {
      return stencil::net::pair::isPairAddress(url) ? QStringLiteral("the host") : url;
    }
    // The pairing as the Projects window lists it: a guest's host and links, a host's own address.
    ProjectsPairParts projectsPair(const PairController* c);

    // Where a new image goes: `address` empty = this device; `fresh` = the editor was cleared first,
    // so the image starts a project of its own instead of landing on the host's.
    struct Placed {
      QString address;
      bool fresh = false;
    };
    // The guest's answer: nullopt backed out, true the host, false this device.
    using Ask = std::function<std::optional<bool>(const QString& question)>;
    QString placeQuestion(const QString& hostName);
    // While joined, asks unless `answered`, then runs `clear` when the image goes to the host or the editor shows
    // a host project; a viewer is never asked, its work stays here. nullopt: the user backed out, or refused.
    std::optional<Placed> placeNewImage(const PairController* c, const QString& linkAddress, const QString& address,
                                        bool answered, const Ask& ask, const std::function<void()>& clear);

    // A viewer guest's editor on its host's project (§6b): each control, an action or a widget, greys with
    // VIEW_ONLY as its tip's reason; `on` false gives each its own enabled state and reason back.
    inline constexpr const char* VIEW_ONLY = "View only — the host lets you look, not edit";
    void lockForViewer(const QList<QObject*>& controls, bool on);
    // VIEW_ONLY while this window is a viewer guest of the host at `address`, else "": the one question
    // every way of changing such a project asks first, and the one reason each refusal gives.
    QString viewerRefusal(const PairController* c, const QString& address);

  }  // namespace pairTarget

}  // namespace stencil::gui
