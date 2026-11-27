#pragma once
// The pairing session suite's sections, one TU each behind this header, called in this order from
// main(): an Editor — a RemoteSession, its ConnectionManager and the real RemoteSyncController
// whose hooks push and reload a layout of tagged lines, as the window's do — and the sections.
#include "PairSession.hpp"
#include "RemoteSession.hpp"
#include "RemoteSyncController.hpp"
#include "ServerClient.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QJsonArray>
#include <QSet>
#include <QThread>
#include <functional>
#include <memory>

#include "../../support/check.hpp"

namespace pairsession {

  using stencil::net::ConnectionManager;
  using stencil::net::ServerClient;
  using stencil::net::pair::PairSession;

  inline bool pumpUntil(const std::function<bool()>& ready, int ms = 4000) {
    QElapsedTimer t;
    t.start();
    while (!ready() && t.elapsed() < ms) {
      QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
      QThread::msleep(2);
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    return ready();
  }

  inline QJsonValue line(const QString& tag) { return QJsonObject{{"tag", tag}, {"points", QJsonArray{1, 2}}}; }

  struct Editor {
    explicit Editor(QObject* owner);

    bool has(const QString& tag) const;
    void edit(const QString& tag);
    void bindTo(const QString& address, const QString& id);
    ServerClient* client() const { return mgr->find(session.address()); }

    stencil::gui::RemoteSession session{nullptr, nullptr};
    ConnectionManager* mgr = nullptr;
    QJsonArray lines;
    bool reloading = false, pushing = false, planRunning = false;
    int reloads = 0, pushes = 0, conflicts = 0;
    std::unique_ptr<stencil::gui::RemoteSyncController> sync;

   private:
    void push();
    void reload();
  };

  struct Pairing {
    QObject owner;
    std::unique_ptr<Editor> host, guest;
    PairSession* hostSession = nullptr;
    PairSession* guestSession = nullptr;
    QString secret;
    QString address;
    // The layout the host's backing was last handed.
    QJsonValue written;
    // The objects under `owner` before the pairing began.
    int baseline = 0;
  };

  // The host shares p1 and links its editor to its own guest; the guest joins with the secret.
  bool setUp(Pairing& p);
  void serverActionsLeaveThePairing(Pairing& p);
  void editsCrossTheLink(Pairing& p);
  void concurrentEditsMerge(Pairing& p);
  void wrongSecretRefused(Pairing& p);
  void oneGuestRemoved(Pairing& p);
  void accessIsTheHosts(Pairing& p);
  void chatIsTheHosts(Pairing& p);
  void chatPicturesCross(Pairing& p);
  void everythingGivenBack(Pairing& p);

}  // namespace pairsession
