#pragma once
#include "ChatDock.hpp"
#include "LlmClient.hpp"
#include "replyPictures.hpp"

#include <QImage>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QVector>
#include <functional>
#include <memory>
#include <optional>

class MainWindowGuiTest;
class QWidgetAction;

namespace stencil::llm {
  class PlanTarget;
  struct ExecResult;
  struct OpPlan;
}

namespace stencil::gui {

  class CanvasWidget;
  class MediaLoader;
  class Notifications;
  struct Settings;

  // One assistant conversation (llm-contract.md) across its two views, the dock and the menu
  // panel: the turn, the §7 history and attachments, the plan gate, the mirror and the §12 doc.
  // Editing, filing projects and storing the doc stay on MainWindow as hooks.
  class ChatSessionController : public QObject {
    Q_OBJECT
   public:
    struct Hooks {
      std::function<llm::LlmSettings()> llmSettings;
      std::function<void()> ensureClient;
      // The live editor a plan edits.
      std::function<std::unique_ptr<llm::PlanTarget>()> planTarget;
      // An editing plan on an empty canvas opens the turn's attachment first (§7).
      std::function<void(const QImage& image)> adoptAttachment;
      std::function<void()> planChanged;
      // A local project for a variant; the registry write waits for projectsAdded.
      std::function<QString(const QImage& image, const QString& name)> addVariantProject;
      std::function<void()> projectsAdded;
      std::function<void()> refreshActions;
      // §12: where the settled conversation is filed is the window's (project or server).
      std::function<void()> persist;
      std::function<void()> clearPersisted;
      std::function<void(const QString& path)> offerVideoUpload;
      // The dock's close slide is running: it still reports isVisible().
      std::function<bool()> dockClosing;
      std::function<void()> openChat;
      std::function<void(QRect anchorRect)> openSettings;
      std::function<void()> persistSettings;
    };

    ChatSessionController(QWidget* host, CanvasWidget* canvas, ChatDock* chatDock,
                          const QPointer<Notifications>& notify, Settings& settings,
                          std::unique_ptr<llm::LlmClient>& llmClient, Hooks hooks);

    void onChatSend(const QString& text);
    void onChatStop();
    void onChatClear();
    // Offered on BOTH surfaces, so the send path is a method rather than a lambda.
    void chatRetryTurn(const QString& text);
    void onChatVideoAttached(const QString& path);
    void refreshLlmStatus();
    // Parented to the WINDOW so the transcript survives the per-right-click menu rebuild.
    void ensureChatMenuPanel();
    void chatMirror(const QString& role, const QString& text, bool muted,
                    const QString& retryText = QString(), const QStringList& notes = {},
                    bool configure = false);
    void chatMirrorLateNote(const QString& text);
    // A "You" row someone else sent: a paired peer's shared-chat entry, under its name (§6c).
    void chatMirrorFrom(const QString& by, const QString& text) { turnBy = by; chatMirror(QStringLiteral("You"), text, false); }
    QJsonObject buildActiveChatDoc() const;
    void restoreChatFromDoc(const QJsonObject& doc);

    // §6c: a paired guest's turn on this host — its message by `by`, judged as it is sent and again as its answer
    // lands (a plan naming an op outside the ops refused whole with the note), the editor's picture sent only while
    // `shownShared` — and, as guest, where a send goes while the host's chat shows (true: taken).
    struct Judged { QString note; QStringList ops; };
    void onChatSendAs(const QString& text, const QString& by, std::function<Judged()> judge, bool shownShared,
                      const QList<QImage>& images = {});
    bool turnBusy() const { return (chatDock && chatDock->isBusy()) || planRunning; }
    bool guestTurn() const { return bool(turnJudge); }   // the last turn sent was a guest's
    std::function<bool(const QString& text)> sendElsewhere;
    // Why this editor's own turns may change nothing now ('' when they may: a viewer guest's, §6b).
    std::function<QString()> editGuard;
    // While a chat is shared (§6c), this editor's own is held: saved and reloaded as `heldDoc`, the shared one stored nowhere.
    bool holdOwnChat = false;
    QJsonObject heldDoc;
    // `images`: what the dock shows on the row — a message's attached pictures, an answer's results.
    struct SharedRow { QString role; QString text; QString by; qint64 serial = 0; QList<QImage> images; };
    QVector<SharedRow> sharedRows() const;
    bool pendingShown() const { return pendingOn; }
    // §6c: while a host's chat shows, its assistant answers here: `ok` unknown until the host says. Its status
    // stands in for this editor's own, whose settings are locked (`assistantLock`, '' when they are not).
    struct SharedAssistant { QString host; std::optional<bool> ok; };
    std::optional<SharedAssistant> sharedAssistant;
    QString assistantLock() const;
    std::function<void(bool ok)> ownProbed;   // each of this editor's own probes, for a sharing host to tell

    // True for the whole of an op plan, which an op waiting on I/O spreads across event-loop turns.
    bool planRunning = false;
    QVector<llm::ChatMessage> chatHistory;
    QList<QImage> chatTurnAttachments;
    QStringList chatTurnAttachmentNames;
    int chatActiveAttachment = 0;
    QString chatVideoPath;
    int chatVideoFrames = 0;
    MediaLoader* chatMedia = nullptr;
    // §10 clearChat is deferred to chatTurnSettled.
    bool chatClearPending = false;
    // The ACTION is parented to the window, not the menu, so it outlives the per-right-click rebuild.
    QWidgetAction* chatMenuAction = nullptr;
    QWidget* chatMenuPanel = nullptr;
    QWidget* chatMenuInput = nullptr;
    // llm-chat.md §14: what a reply picture's buttons and its bubble's menu do; the window's to fill.
    ReplyPictureActions pictureActions;

   signals:
    // A row recorded, the pending dots shown or hidden, or the log cleared.
    void mirrorChanged();

   private:
    friend class ::MainWindowGuiTest;
    void onChatReply(const llm::LlmReply& reply);
    // The rest of the turn, once the plan has answered.
    void onPlanDone(const llm::OpPlan& plan, llm::PlanTarget& target, const llm::ExecResult& res,
                    bool toastWanted);
    bool settleFailedChatReply(const llm::LlmReply& reply, bool toastWanted);
    void postChatReplyBubble(const llm::OpPlan& plan, bool hasWork, bool adoptAttachment);
    void renderChatAskCard(const llm::OpPlan& plan, llm::PlanTarget& target);
    void renderChatVariantCards(const llm::ExecResult& res);
    bool maybeContinueChat(const llm::OpPlan& plan);
    bool chatPlanLoadsWithoutTracing(const llm::OpPlan& plan) const;
    void flushHeldChatReply();
    void chatTurnSettled();
    void runDeferredChatClear();
    void resetChatState();
    QString chatSystemSuffix() const;
    void pushChatHistory(const llm::ChatMessage& m);
    // §7: last 32 messages; only this turn's images and the one before them ride along.
    QVector<llm::ChatMessage> wireChatMessages() const;
    // Browser closedToast parity: ~90 chars, click opens the chat.
    void showChatToast(const QString& text, bool success);
    // A dock mid-close counts as hidden: its slide keeps isVisible() true for 260 ms.
    bool chatSurfaceHidden() const;
    void chatError(const QString& text, const QString& toastError = QString());
    void chatUnreachable(const QString& text, const QString& toastError = QString());
    void chatMirrorPending(bool show);
    void chatMirrorStopped(const QString& retryText = QString());
    void chatMirrorBusy(bool on);
    void chatMirrorClear();
    static QString withChatWarnings(const QString& text, const QStringList& warnings);
    void chatLateNote(const QString& text);
    void chatNote(const QString& text);
    void chatMirrorProviderStatus(const QString& richTooltip, ChatDock::ProviderStatus status);

    QWidget* host;
    CanvasWidget* canvas;
    ChatDock* chatDock;
    // notify is made after the dock, and dies with the scroll viewport.
    const QPointer<Notifications>& notify;
    Settings& settings;
    std::unique_ptr<llm::LlmClient>& llmClient;
    Hooks h;

    struct MirrorRow {
      QString role;
      QString text;
      QString retryText;
      QStringList notes;
      bool muted = false;
      QString by;   // a paired guest's name on its message (§6c)
      qint64 serial = 0;   // this row for the life of the window, whatever the log's bound trims before it
      QList<QImage> images;
    };
    qint64 mirrorSerial = 0;
    QVector<MirrorRow> chatMirrorLog;
    // Short-TTL probe cache (browser chatSession cacheProbe), keyed by the effective settings.
    QString llmProbeKey;
    qint64 llmProbeAt = 0;
    llm::LlmProbeResult llmProbeCache;
    QString chatTextOnlyKey;
    QString chatLastPrompt;
    bool chatLastTyped = false;   // chatLastPrompt was typed by the user for that turn (§10's echo guard)
    QByteArray chatImageDigest;
    llm::ChatImage chatImageEncoded;
    llm::ChatImage chatEdgeMapEncoded;
    QWidget* chatToast = nullptr;
    bool chatStopRequested = false;
    bool chatContinued = false;
    bool chatPeerTurn = false;   // the turn in flight is a guest's: its wire replays no earlier picture (§6c)
    bool chatReplyHeld = false;
    QString chatHeldReply;
    QStringList chatHeldWarnings;
    QStringList chatHeldNotes;
    bool routedElsewhere(const QString& text);
    void keepForRetry(const QString& text);
    bool attachWorkingImage(llm::ChatMessage& user, const QString& llmKey);   // true when the §7 edge map rides
    void sendChatTurn(bool hadImages, bool edgeMapRides, const QString& llmKey);   // the wire, and the text-only retry
    bool showSharedStatus();
    bool ownProbeTaken(bool ok);
    QString turnBy;       // the next "You" row's sender, consumed by it
    QList<QImage> rowImages;   // the next row's pictures, consumed by it
    QList<QImage> turnImages;  // a guest's turn: its own pictures, never the host's staged ones
    QString turnRefuse;   // why this turn's plan may not run ('' when it may)
    std::optional<QStringList> turnOps;   // a guest's turn: the only ops its plan may name (§6c)
    std::function<Judged()> turnJudge;    // a guest's turn, asked again as its answer lands
    bool turnPicture = true;              // the editor's picture may ride this turn
    bool pendingOn = false;
    // This turn's reply pictures (ChatSessionPictures.cpp): shown on its one bubble, never in history (§14.4).
    llm::SettledPictures turnPictures;
    void takeReplyPictures(const llm::LlmReply& reply);
    QStringList withPicturesNote(const QStringList& warnings) const;
    void showTurnPictures(QWidget* card);
  };

}  // namespace stencil::gui
