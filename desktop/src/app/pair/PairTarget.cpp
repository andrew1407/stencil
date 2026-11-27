#include "PairTarget.hpp"
#include "PairController.hpp"
#include "ServerClient.hpp"
#include "projectsDialogState.hpp"
#include "tipContent.hpp"

#include <QAction>
#include <QWidget>

#include <QCoreApplication>

namespace stencil::gui::pairTarget {

  namespace {
    QString tr(const char* text) { return QCoreApplication::translate("PairTarget", text); }
  }  // namespace

  void lockForViewer(const QList<QObject*>& controls, bool on) {
    static constexpr const char* HELD = "stencilViewerHeld";   // the control's own [enabled, reason], while locked
    for (QObject* o : controls) {
      if (!o) continue;
      auto* a = qobject_cast<QAction*>(o);
      auto* w = qobject_cast<QWidget*>(o);
      const QVariant held = o->property(HELD);
      if (on) {
        if (!held.isValid()) o->setProperty(HELD, QVariantList{a ? a->isEnabled() : w && w->isEnabled(), o->property(TIP_REASON_PROPERTY)});
        if (a) a->setEnabled(false); else if (w) w->setEnabled(false);
        if (o->property(TIP_REASON_PROPERTY).toString() != QLatin1String(VIEW_ONLY)) setTipReason(o, QString::fromUtf8(VIEW_ONLY));
      } else if (held.isValid()) {
        const QVariantList was = held.toList();
        if (a) a->setEnabled(was.value(0).toBool()); else if (w) w->setEnabled(was.value(0).toBool());
        setTipReason(o, was.value(1).toString());
        o->setProperty(HELD, QVariant());
      }
    }
  }

  QString viewerRefusal(const PairController* c, const QString& address) {
    return c && c->viewing(address) ? QString::fromUtf8(VIEW_ONLY) : QString();
  }

  std::optional<Host> joinedHost(const PairController* c) {
    if (!c) return std::nullopt;
    const PairController::State s = c->state();
    if (s.role != QLatin1String("guest") || s.status != QLatin1String("joined")) return std::nullopt;
    return Host{s.address, s.peerName};
  }

  bool hostOwns(const PairController* c, const QString& linkAddress) {
    const std::optional<Host> host = joinedHost(c);
    return host && !linkAddress.isEmpty() && linkAddress == host->address;
  }

  QStringList serverUrls(const QStringList& urls) {
    QStringList out;
    for (const QString& u : urls)
      if (!stencil::net::ServerClient::isPairAddress(u)) out << u;
    return out;
  }

  QStringList targetUrls(const PairController* c, const QStringList& urls) {
    QStringList out;
    for (const QString& u : urls)
      if (!stencil::net::ServerClient::isPairAddress(u) || (hostOwns(c, u) && !c->viewer())) out << u;
    return out;
  }

  QString targetLabel(const PairController* c, const QString& url) {
    if (!hostOwns(c, url)) return url;
    const QString name = joinedHost(c)->name;
    return tr("Host · %1").arg(name.isEmpty() ? tr("paired Stencil") : name);
  }

  QString hostBadgeLabel(const PairController* c, const QString& url) {
    if (!stencil::net::ServerClient::isPairAddress(url)) return url;
    return hostOwns(c, url) ? targetLabel(c, url) : tr("Paired host");
  }

  ProjectsPairParts projectsPair(const PairController* c) {
    ProjectsPairParts parts;
    if (const std::optional<Host> host = joinedHost(c)) {
      parts.host = host->address;
      parts.hostName = host->name;
      parts.linked = c->links.all();
      parts.viewer = c->viewer();
    } else if (c && c->isActive() && c->state().role == QLatin1String("host")) {
      parts.own = c->state().address;
    }
    return parts;
  }

  QString placeQuestion(const QString& hostName) {
    return tr("You are paired with “%1”. Keep the new image on the host, where its guests see it, or on this "
              "device only?").arg(hostName.isEmpty() ? tr("a host") : hostName);
  }

  std::optional<Placed> placeNewImage(const PairController* c, const QString& linkAddress, const QString& address,
                                      bool answered, const Ask& ask, const std::function<void()>& clear) {
    const std::optional<Host> host = joinedHost(c);
    if (!host) return Placed{address, false};
    if (c->viewer() && address == host->address) return std::nullopt;   // a viewer keeps no new work on the host
    QString where = address;
    if (c->viewer()) answered = true;
    if (!answered && where.isEmpty()) {
      const std::optional<bool> toHost = ask ? ask(placeQuestion(host->name)) : std::optional<bool>(false);
      if (!toHost) return std::nullopt;
      where = *toHost ? host->address : QString();
    }
    const bool fresh = !where.isEmpty() || hostOwns(c, linkAddress);
    if (fresh && clear) clear();
    return Placed{where, fresh};
  }

}  // namespace stencil::gui::pairTarget
