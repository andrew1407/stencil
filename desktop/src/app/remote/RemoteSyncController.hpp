#pragma once
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <functional>

class QTimer;

namespace stencil::net {
  class ConnectionManager;
  class LiveFeed;
  class TransportFeed;
}

namespace stencil::gui {

  class RemoteSession;

  // Live co-edit engine: the sync timers + the LiveFeed subscription, mirroring the browser's
  // remote/syncController.js. The canvas-driving actions stay on MainWindow as hooks.
  class RemoteSyncController : public QObject {
    Q_OBJECT
   public:
    struct Hooks {
      std::function<bool()> syncToServer;
      std::function<bool()> incognito;
      // Every push, landed, failed or refused, ends in pushFinished().
      std::function<void()> saveToServer;
      std::function<void(const QString& addr, const QString& id, bool silent)> openServerProject;
      std::function<void()> serverProjectDeleted;
      // Renders and uploads the baked result; `done` runs once it has landed or failed.
      std::function<void(std::function<void()> done)> uploadResult;
    };

    RemoteSyncController(QObject* parent, RemoteSession* session, const bool* remoteReloading,
                         const bool* remotePushing, const bool* planRunning, Hooks hooks);

    void scheduleRemotePush();
    // The debounced push and the pending result are dropped unsent: the edits they carry are no longer this
    // editor's to send (a guest made a viewer, contracts/pair §6b).
    void dropPendingWrites();
    void startRemotePoll();
    void stopRemotePoll();

    // The peer-change entry: a LiveFeed event, or a version the poll found ahead of ours.
    void onRemoteProjectEvent(const QString& id, qint64 version, bool deleted);

    // A committed layout push leaves the result stale; it is re-rendered once edits idle, never
    // twice within the gap. Flush starts it now; the bool says whether anything was left to send.
    void scheduleResultUpload();
    bool flushResultUpload(std::function<void()> settled = {});
    bool resultBusy() const { return resultDirty || resultInFlight; }
    // A closing window waits for its last result; true once, when it must close again.
    bool holdCloseForResult(std::function<void()> reclose);
    // A pending or in-flight layout push: fired now and waited for. Both holds share one deadline.
    bool holdCloseForPush(std::function<void()> reclose);
    void setCloseHoldCap(int ms) { closeHoldCapMs = ms; }
    // Every push calls it once it has settled, whatever started it.
    void pushFinished();
    // `fn` once no push is in flight: at once, or as the one in flight settles, ahead of a debounced push.
    void whenPushIdle(std::function<void()> fn);
    void setResultTiming(int idleMs, int gapMs) { resultIdleMs = idleMs; resultGapMs = gapMs; }
    void setPushDelay(int ms) { pushDelayMs = ms; }   // ms of quiet before a push, under the 1.5 s max-wait

    // ms, constants.json COEDIT.resultIdleMs / resultMinGapMs and POLL.remoteMs, read once; the
    // constants are what a build without the qrc uses, held equal to the table by the suite.
    static int tableMs(const char* section, const char* key, int fallback);
    static constexpr int RESULT_IDLE_MS = 2000;
    static constexpr int RESULT_GAP_MS = 10000;
    static constexpr int POLL_MS = 2000;
    static constexpr int LIVE_POLL_FACTOR = 10;   // the poll's slowdown while the live feed is up
    static constexpr int CLOSE_HOLD_CAP_MS = 5000;   // the push and the result holds together

   private:
    void ensureLiveFeed();
    // A connection whose transport carries the feed itself (a pairing) is followed instead of dialled.
    void followFeed(stencil::net::TransportFeed* feed);
    void dropFollowedFeed();
    void firePush();
    void pollRemoteForUpdate();
    void armResultTimer();
    void startResultUpload();
    bool localWriteBusy() const;

    QTimer* pushTimer;
    QTimer* pollTimer;
    QTimer* reloadTimer;
    QTimer* resultTimer;
    stencil::net::LiveFeed* liveFeed = nullptr;
    QPointer<stencil::net::TransportFeed> followed;
    qint64 pushBurstStart = 0;   // start of the current debounce burst (max-wait cap)
    int pushDelayMs = 350;
    bool reloadPending = false;  // a peer change queued during a reload's nested loop
    qint64 reloadVersion = 0;    // the newest peer version queued; our own echo never reloads
    bool resultDirty = false;
    bool resultInFlight = false;
    int resultSeq = 0;   // the upload that owns resultInFlight; a left project's late answer is ignored
    qint64 resultDirtySince = 0;   // ms epoch; caps the idle wait under continuous editing
    qint64 lastResultAt = 0;
    int resultIdleMs = tableMs("COEDIT", "resultIdleMs", RESULT_IDLE_MS);
    int resultGapMs = tableMs("COEDIT", "resultMinGapMs", RESULT_GAP_MS);
    std::function<void()> resultSettled;
    bool closeHeld = false;
    std::function<void()> pushSettled;
    QList<std::function<void()>> pushIdle;   // writes waiting for the push in flight, oldest first
    bool pushCloseHeld = false;
    int closeHoldCapMs = CLOSE_HOLD_CAP_MS;
    qint64 closeDeadline = 0;   // ms epoch, set by the first hold
    int closeHoldLeftMs();
    RemoteSession* session;       // the server-project session (link state + connections)
    const bool* remoteReloading;  // owned by MainWindow (true while an async reload is in flight)
    const bool* remotePushing;    // owned by MainWindow (true while an async push is in flight)
    const bool* planRunning;      // owned by ChatSessionController (true while an op plan holds the canvas)
    Hooks h;
  };

}  // namespace stencil::gui
