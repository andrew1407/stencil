#pragma once
// The window's pairing: one PairSession at a time, hosting the projects the window ticks (the open
// one relinked through the host's own responder while it shows), invites by code, joining, and
// leaving back to plain local projects. The window reaches it, and it the window, only through
// Hooks; WebRTC arrives through net/pair/PairSignaling.hpp. Browser twin:
// browser/js/net/pair/controller.js.
#include "PairFollow.hpp"
#include "PairLinks.hpp"
#include "PairSession.hpp"
#include "PairSignaling.hpp"

#include <QMap>
#include <memory>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QStringList>
#include <functional>
#include <optional>

class MainWindowGuiTest;  // QtTest e2e and the use-case capture

namespace stencil::gui {

  class PairWindows;

  class PairController : public QObject {
    Q_OBJECT
   public:
    using Done = std::function<void(bool ok, QString result)>;
    struct Hooks {
      std::function<stencil::net::ConnectionManager*()> connections;
      std::function<QString()> localName;
      std::function<QString()> activeProjectId;
      // A local project as a share entry; nullopt when it cannot be shared.
      std::function<std::optional<stencil::net::pair::PairEntry>(const QString& id)> entryOf;
      // Where a guest's accepted writes land locally.
      std::function<stencil::net::pair::PairBacking()> backing;
      // The editor's project now saves through the pairing (`address`, `id`, at `version`) …
      std::function<void(const QString& address, const QString& id, qint64 version)> relink;
      // … and back to what it was linked to before, the local project `localId` taking the canvas.
      std::function<void(const QString& localId)> unlink;
      // Following (PairFollow.hpp): the editor's server link, whether it holds work, the guest's
      // one question, opening a peer's project and clearing the editor.
      std::function<QString()> linkAddress;
      std::function<QString()> linkId;
      std::function<bool()> hasWork;
      std::function<bool(const QString& hostName, const QString& projectName)> confirmFollow;
      std::function<void(const QString& address, const QString& id)> openRemote;
      std::function<void()> clearEditor;
      // A local project's name, color, description and keywords as a record's fields.
      std::function<QJsonObject(const QString& id)> metaOf = {};
      // As guest, the pairing ended: the window lets go of the host's work, its own saved projects kept (§7).
      std::function<void(const PairLinks& links)> guestEnded = {};
      // As guest, the host stopped sharing its project `id` at `address`; the links still name it.
      std::function<void(const QString& address, const QString& id)> hostDropped = {};
    };
    // What the window shows: the session's status word and the rest of the band. A guest's code is
    // `verification`; a host's are each guest's own, in `peers`.
    struct State {
      QString role, status, address, peerName, verification, endCode;
      QList<stencil::net::pair::PairHost::GuestView> peers;
      bool follow = true;       // the host leads its guests' editors (§6a)
      bool chatShare = false;   // the host shares its assistant chat (§6c)
      QString access = QStringLiteral("edit");   // as guest, what the host lets it do (§6b)
    };

    PairController(QObject* parent, Hooks hooks);
    ~PairController() override;

    stencil::net::pair::PairSession* session() const { return current; }
    bool isActive() const { return current && current->isActive(); }
    // A session holds the place from the role it takes until it ends: a host still starting is HOST and IDLE.
    bool occupied() const {
      return current && current->getRole() != stencil::net::pair::PairSession::Role::NONE &&
             current->getStatus() != stencil::net::pair::PairSession::Status::ENDED;
    }
    // This window hosts the pairing whose address is `address`.
    bool hostsAt(const QString& address) const {
      return isActive() && current->getRole() == stencil::net::pair::PairSession::Role::HOST && !address.isEmpty() &&
             address == current->getAddress();
    }
    State state() const;
    // A joined guest whose access is `view` (§6b), whatever its editor shows: the host takes no write of its.
    bool viewer() const {
      return isActive() && current->getRole() == stencil::net::pair::PairSession::Role::GUEST &&
             current->getStatus() == stencil::net::pair::PairSession::Status::JOINED &&
             current->getAccess() == QLatin1String("view");
    }
    // As a viewer guest, true while `linkAddress` is the host's (§6b): that editor offers no edit.
    bool viewing(const QString& linkAddress) const {
      return viewer() && !linkAddress.isEmpty() && linkAddress == current->getAddress();
    }
    bool webrtcAvailable() const { return bool(stencil::net::pair::signaling().invite); }
    // "stun:host:port", or "" for host candidates only.
    QString stun;
    // The STUN address and the session's TURN login (TurnLogin), as an invite or answer made now reads them.
    stencil::net::pair::IceServers ice() const;

    // Shares `ids` (empty: the open project) and relinks the editor to the host's own responder.
    void host(const QStringList& ids, Done done);
    // A fresh WebRTC invite, hosting first when this window is not yet: `done` with its id and code, or
    // why not. Open invites and guests together stay under caps.maxGuests; each is let in once.
    using Made = std::function<void(bool ok, int inviteId, QString codeOrWhy)>;
    void invite(Made done);
    // An answer that does not decode leaves the invite open; once one does, the invite is spent, and
    // a connection that then fails withdraws it.
    void letIn(int inviteId, const QString& answerCode, Done done);
    void cancelInvite(int inviteId);
    // What invite `inviteId`'s guest gets once welcomed (§6b); a choice before then still counts.
    void setInviteAccess(int inviteId, const QString& access);
    // As host, sets what joined guest `guestId` may do and tells it; false for no such guest.
    bool setGuestAccess(int guestId, const QString& access);
    void dropInvites();
    int openInvites() const { return invites.size(); }
    bool inviteOpen(int inviteId) const { return invites.contains(inviteId); }
    // ms an invite waits for its answer before it is withdrawn; a suite shortens it.
    int inviteTtlMs = stencil::net::pair::config().timing.inviteTtlMs;
    // No room for one more invite: caps.maxGuests invites and guests are out.
    bool full() const;
    static int guestCap();
    // A joining link (the session takes it), let in by the invite's `secret`.
    bool addGuestLink(stencil::net::pair::PairLink* link, const stencil::net::pair::PairHost::LinkOptions& opts);
    // Joining from an invite code: `answered` with the code to send back, `joined` once welcomed.
    void joinCode(const QString& offerCode, Done answered, Done joined);
    // Joining over a link already open: `done` once welcomed.
    void join(stencil::net::pair::PairLink* link, const QString& secret, Done done);
    void leave(const QString& code = QStringLiteral("leaving"));
    // As host, one guest leaves (`bye removed`); the pairing and the other guests stay.
    bool removeGuest(int guestId) { return current && current->removeGuest(guestId); }

    // Following (PairControllerFollow.cpp): the host's own setting, on by default.
    bool following() const { return PairFollow::readOn(); }
    void setFollowing(bool on) { follower->setOn(on); }
    // As host: share a ticked project, or stop; either leads without re-sharing the open one.
    void share(const QString& id);
    void unshare(const QString& id);
    // The window's editor may show another project: a shared one goes through the responder, and
    // the guests are led there.
    void editorMoved();
    // As host: a shared project's name, colour, description or keywords changed here; the guests get it.
    void localMetaChanged(const QString& id);
    // As guest: its own local projects saved to the host, linked for this pairing only.
    PairLinks links;
    // The other Stencil windows of this machine this window can invite or be invited by; null without a relay.
    PairWindows* windows = nullptr;

    // §6c: as host, its chat shared with every guest — off again once a pairing ends.
    bool chatShare = false;
    void setChatShare(bool on) { chatShare = on; emit changed(); }
    void shareChat(const std::optional<QList<stencil::net::pair::PairChatEntry>>& entries) { if (current) current->shareChat(entries); }
    void chatEntry(const stencil::net::pair::PairChatEntry& e) { if (current) current->chatEntry(e); }
    void chatStatus(bool ready) { if (current) current->chatStatus(ready); }   // whether this host's assistant answers
    void chatAnswered(int guestId) { if (current) current->chatAnswered(guestId); }   // one of that guest's messages answered or dropped
    // What guest `id` may do now (§6b); '' once it is gone.
    QString guestAccess(int id) const;
    // As host, true while `linkAddress` is this pairing's: the editor shows a project it shares.
    bool hosting(const QString& linkAddress) const {
      return isActive() && current->getRole() == stencil::net::pair::PairSession::Role::HOST && !linkAddress.isEmpty() &&
             linkAddress == current->getAddress();
    }
    // As guest, a message to the host's shared chat with its pictures: `done(status)`, 0 when nothing answered;
    // one picture of the host's transcript: `done(status, bytes)`. As host, a picture an entry will show, by id.
    void postChat(const QString& text, const QList<stencil::net::pair::PairChatImage>& images, std::function<void(int status)> done) {
      if (current) current->postChat(text, std::move(done), images); else done(0);
    }
    void fetchChatImage(const QString& id, std::function<void(int status, QByteArray bytes)> done) {
      if (current) current->fetchChatImage(id, std::move(done)); else done(0, QByteArray());
    }
    QString addChatImage(const stencil::net::pair::PairChatImage& img) { return current ? current->addChatImage(img) : QString(); }

   signals:
    void changed();
    // A toast's worth of the pairing, `kind` ok, info or fail (contract §6b): a guest's join with its access,
    // the host's change to it, a failed or dropped link; a host's guests coming, changing and going.
    void notice(const QString& text, const QString& kind);
    // §6c: as guest the host's shared chat on or off and one entry of it; as host a guest's message.
    void chatShared(bool on);
    void chatEntryArrived(const stencil::net::pair::PairChatEntry& entry);
    void chatReady(bool ready);
    void chatPosted(int guestId, const QString& name, const QString& text, const QList<stencil::net::pair::PairChatImage>& images);

   private:
    friend class ::MainWindowGuiTest;
    stencil::net::pair::PairSession* begin();
    void onStatus(stencil::net::pair::PairSession* s);
    // The notices: a status measured against the last one said, a guest's event, a guest's removed file.
    void sayStatus();
    void sayPeer(const QString& type, const stencil::net::pair::PairHost::GuestView& g, const QString& code);
    void sayRemoved(const stencil::net::pair::PairHost::GuestView& g, const QString& projectId, const QString& kind,
                    const QString& project);
    void makeInvite(Made done);
    // Hosting is still starting: the invite is made once that start answers, never by hosting again over it.
    void inviteOnceHosting(Made done);
    void withdraw(int inviteId);
    void watchOffer(int inviteId, stencil::net::pair::PairInvite* inv);
    void dropAnswer();
    PairFollow* makeFollow();
    bool shareEntry(const QString& id);   // false only when the host refused the record
    // The editor's project `id`, when shared, saves through the host's own responder.
    void relink(const QString& id);

    Hooks h;
    QPointer<stencil::net::pair::PairSession> current;
    struct Invite {
      QPointer<stencil::net::pair::PairInvite> offer;
      bool spent = false;
      std::shared_ptr<QString> access = std::make_shared<QString>(stencil::net::pair::newGuestAccess());
    };
    QMap<int, Invite> invites;
    int lastInviteId = 0;
    QPointer<stencil::net::pair::PairAnswer> pendingAnswer;
    QString clientId;
    QString verification;
    // The local project the editor was relinked from, while it is.
    QString relinkedId;
    // What the host's editor showed when the guests were last led.
    QString shownId;
    PairFollow* follower;
    State said;                                              // what the last notice was measured against
    QPointer<stencil::net::pair::PairSession> leftHere;      // this side's own Disconnect: its end says nothing
    QString joiningHost;                                     // the invite's host name, before its welcome names it
  };

}  // namespace stencil::gui
