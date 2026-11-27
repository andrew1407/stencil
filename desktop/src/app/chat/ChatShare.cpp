#include "ChatShare.hpp"
#include "ChatDock.hpp"
#include "PairController.hpp"
#include "chatDockShared.hpp"
#include "session/ChatSessionController.hpp"

#include <QJsonDocument>
#include <QTimer>
#include <algorithm>
#include <utility>

namespace stencil::gui {

  namespace pair = stencil::net::pair;

  namespace {
    constexpr int TURN_POLL_MS = 250;   // between looks at a busy turn before a guest's message runs
    QString keyOf(const pair::PairChatEntry& e) {
      return QString::fromUtf8(QJsonDocument(pair::chatEntryMessage(e)).toJson(QJsonDocument::Compact));
    }
  }  // namespace

  QString ChatShare::viewerOwnNote(const QString& host) {
    return tr("You joined %1 as a viewer, so nothing was changed — ask the host to make you an editor.")
        .arg(host.isEmpty() ? tr("the host") : host);
  }

  QString ChatShare::viewerGuestNote(const QString& name) {
    return tr("%1 joined as a viewer, so nothing was changed — make them an editor in the Pairing window to let "
              "their requests edit.").arg(name.isEmpty() ? tr("This guest") : name);
  }

  QString ChatShare::guestOpsNote(const QString& name) {
    return tr("%1's message can only edit the shared picture, so nothing was changed.").arg(name.isEmpty() ? tr("A guest") : name);
  }

  QString ChatShare::unsharedNote(const QString& name) {
    return tr("The editor shows a project that is not shared, so %1's message changed nothing.")
        .arg(name.isEmpty() ? tr("the guest") : name);
  }

  QString ChatShare::goneNote(const QString& name) {
    return tr("%1 left the pairing, so nothing was changed.").arg(name.isEmpty() ? tr("The guest") : name);
  }

  // A guest named as the host is told apart wherever the shared chat shows it; the wire's `by` is a name, no more.
  QString ChatShare::guestBy(const QString& name, const QString& hostName) {
    static const QString mark = QStringLiteral(" (guest)");
    const QString by = name.isEmpty() ? tr("Guest") : name;
    const auto fold = [](const QString& s) { return s.normalized(QString::NormalizationForm_KC).trimmed().toLower(); };
    return fold(by) == fold(hostName) ? pair::cutChars(by, pair::config().caps.maxNameChars - mark.size()) + mark : by;
  }

  ChatShare::ChatShare(PairController* pairing, ChatSessionController* chat, ChatDock* dock, Hooks hooks, QObject* parent)
      : QObject(parent), pairing(pairing), chat(chat), dock(dock), h(std::move(hooks)) {
    chat->editGuard = [this] { return h.viewing && h.viewing() ? viewerOwnNote(this->pairing->state().peerName) : QString(); };
    connect(pairing, &PairController::changed, this, [this] {
      syncHost();
      const QString st = this->pairing->state().status;
      if (mine && st != QLatin1String("joined") && st != QLatin1String("joining")) putBack();
      // §6c: a guest's turn stops once sharing stops, the pairing ends or that guest is gone.
      if (running && (!sharing || this->pairing->guestAccess(running).isEmpty())) abortGuestTurn();
    });
    connect(chat, &ChatSessionController::mirrorChanged, this, [this] { if (sharing) sendRows(); });
    chat->ownProbed = [this](bool ok) { if (sharing) this->pairing->chatStatus(ok); };
    connect(pairing, &PairController::chatReady, this, [this](bool ready) {
      if (!mine || !this->chat->sharedAssistant) return;
      this->chat->sharedAssistant->ok = ready;
      this->chat->refreshLlmStatus();
    });
    connect(pairing, &PairController::chatPosted, this,
            [this](int guestId, const QString& name, const QString& text, const QList<pair::PairChatImage>& images) {
      if (!sharing) return this->pairing->chatAnswered(guestId);
      takePost({guestId, name, text, {}}, images);
    });
    connect(pairing, &PairController::chatShared, this, [this](bool on) { on ? show() : putBack(); });
    connect(pairing, &PairController::chatEntryArrived, this, &ChatShare::onEntry);
  }

  // ── Host ──
  void ChatShare::syncHost() {
    const PairController::State s = pairing->state();
    const bool on = s.role == QLatin1String("host") && s.status == QLatin1String("hosting") && s.chatShare;
    if (on == sharing) return;
    sharing = on;
    if (on) {
      chat->heldDoc = chat->buildActiveChatDoc();   // §6c: the shared chat is stored nowhere; its own comes back after
      chat->holdOwnChat = true;
      pairing->chatStatus(h.hasAssistant && h.hasAssistant());   // before the transcript carries it; a probe refines it
      reshare();
      return chat->refreshLlmStatus();
    }
    if (chat && chat->holdOwnChat) {
      const QJsonObject own = std::exchange(chat->heldDoc, QJsonObject());
      chat->holdOwnChat = false;
      chat->restoreChatFromDoc(own);
    }
    idOf.clear();
    imagesOf.clear();
    sent.clear();
    pendingId = 0;
    queue.clear();   // what waited is never answered in a later sharing; the host forgets its count with the transcript
    abortGuestTurn();
    pairing->shareChat(std::nullopt);
  }

  void ChatShare::reshare() {
    idOf.clear();
    imagesOf.clear();
    sent.clear();
    pendingId = 0;
    QList<pair::PairChatEntry> entries;
    for (const auto& r : chat->sharedRows()) {
      const bool user = r.role == QLatin1String("user");
      imagesOf.insert(r.serial, shareImages(r.images));
      const pair::PairChatEntry e{++seq, r.role, r.text, user ? (r.by.isEmpty() ? h.hostName() : r.by) : QString(), false,
                                  imagesOf.value(r.serial)};
      entries << e;
      idOf.insert(r.serial, e.id);
      sent.insert(e.id, keyOf(e));
    }
    pairing->shareChat(entries);
  }

  // A row keeps its entry id by its serial, so the log's bound trimming old rows moves no id onto another row.
  void ChatShare::sendRows() {
    const auto rows = chat->sharedRows();
    // None of the rows sent is left (a clear, another project's chat): every guest's transcript restarts.
    const bool known = std::any_of(rows.begin(), rows.end(), [this](const auto& r) { return idOf.contains(r.serial); });
    if (!idOf.isEmpty() && !known) return reshare();
    for (const auto& r : rows) {
      const bool user = r.role == QLatin1String("user");
      auto at = idOf.find(r.serial);
      if (at == idOf.end()) at = idOf.insert(r.serial, !user && pendingId ? std::exchange(pendingId, 0) : ++seq);
      if (!imagesOf.contains(r.serial)) imagesOf.insert(r.serial, shareImages(r.images));
      const pair::PairChatEntry e{at.value(), r.role, r.text, user ? (r.by.isEmpty() ? h.hostName() : r.by) : QString(), false,
                                  imagesOf.value(r.serial)};
      const QString key = keyOf(e);
      if (sent.value(e.id) == key) continue;
      sent.insert(e.id, key);
      pairing->chatEntry(e);
    }
    for (auto it = idOf.begin(); it != idOf.end() && !rows.isEmpty();) {
      if (it.key() >= rows.first().serial) { ++it; continue; }
      sent.remove(it.value());   // trimmed here; the guests keep what they show
      imagesOf.remove(it.key());
      it = idOf.erase(it);
    }
    if (chat->pendingShown() && !pendingId) {
      pendingId = ++seq;
      pairing->chatEntry({pendingId, QStringLiteral("assistant"), QStringLiteral("…"), QString(), true, {}});
    }
  }

  // One guest message at a time, each after any turn already running.
  void ChatShare::drain() {
    if (queue.isEmpty() || !sharing || !queue.first().ready) return;   // its pictures' decode drains when done
    if (chat->turnBusy()) {
      QTimer::singleShot(TURN_POLL_MS, this, &ChatShare::drain);
      return;
    }
    const Post p = queue.takeFirst();
    pairing->chatAnswered(p.id);
    if (!pairing->guestAccess(p.id).isEmpty()) {   // removed or gone while it waited: not answered
      const bool shown = !h.showsShared || h.showsShared();
      running = p.id;
      chat->onChatSendAs(p.text, guestBy(p.name, h.hostName ? h.hostName() : QString()), judgeOf(p), shown, p.images);
      if (!chat->turnBusy()) running = 0;
    }
    if (!queue.isEmpty()) QTimer::singleShot(TURN_POLL_MS, this, &ChatShare::drain);
  }

  // What a guest's turn may do, asked as it starts and again as its answer lands (§6c): its access then, and edits
  // only on a project the host shares.
  std::function<ChatSessionController::Judged()> ChatShare::judgeOf(const Post& p) {
    return [this, id = p.id, name = p.name]() -> ChatSessionController::Judged {
      const QString access = pairing ? pairing->guestAccess(id) : QString();
      if (access.isEmpty()) return {goneNote(name), {}};
      if (access == QLatin1String("view")) return {viewerGuestNote(name), {}};
      if (h.showsShared && !h.showsShared()) return {unsharedNote(name), {}};
      return {guestOpsNote(name), pair::config().chatGuestOps};
    };
  }

  void ChatShare::abortGuestTurn() {
    if (std::exchange(running, 0) && chat && chat->turnBusy() && chat->guestTurn()) chat->onChatStop();
  }

}  // namespace stencil::gui
