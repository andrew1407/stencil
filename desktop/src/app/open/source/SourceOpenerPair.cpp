// Where a new picture lands beside a pairing (contracts/pair §6a): a guest's question between the
// host and this device, a guest leaving the host's project before anything loads over it, and a
// picture laid over an open server-linked project replacing that project's image in place.
// Browser twin: ui/pair/guest/target.js, core/image/loadFlow.js and net/pair/controller.js.
#include "MainWindow.hpp"
#include "CanvasWidget.hpp"
#include "PairController.hpp"
#include "RemoteSession.hpp"
#include "RemoteSyncController.hpp"
#include "ServerClient.hpp"
#include "SourceOpener.hpp"
#include "modalChrome.hpp"

namespace stencil::gui {

  std::optional<pairTarget::Placed> SourceOpener::placeNewImage(const QString& address, bool answered, QWidget* over) {
    const auto ask = [this, over](const QString& question) -> std::optional<bool> {
      ConfirmSpec spec;
      spec.title = MainWindow::tr("Save the new image");
      spec.titleIcon = QStringLiteral("peers");
      spec.message = question;
      spec.confirmLabel = MainWindow::tr("On the host");
      spec.confirmIcon = QStringLiteral("peers");
      spec.altLabel = MainWindow::tr("This device");
      spec.altIcon = QStringLiteral("monitor");
      const ConfirmChoice c = confirmModalChoice(over ? over : &w, spec);
      if (c == ConfirmChoice::CANCEL) return std::nullopt;
      return c == ConfirmChoice::CONFIRM;
    };
    return pairTarget::placeNewImage(hooks.pairing(), hooks.remote->session->getLink().address, address, answered, ask,
                                     [this] { newEditor(); });
  }

  // Browser newEditor: what is open is kept, then the editor starts over unlinked.
  void SourceOpener::newEditor() {
    keepWhatIsOpen();
    hooks.remoteSync()->stopRemotePoll();
    hooks.projectHost->flows.resetToBlankEditor();
  }

  bool SourceOpener::leaveHostProject() {
    if (!pairTarget::hostOwns(hooks.pairing(), hooks.remote->session->getLink().address)) return false;
    newEditor();
    return true;
  }

  bool SourceOpener::leavePairedProject() {
    if (!net::ServerClient::isPairAddress(hooks.remote->session->getLink().address)) return false;
    newEditor();
    return true;
  }

  bool SourceOpener::confirmBlankOverServer() {
    const QString address = hooks.remote->session->getLink().address;
    if (!hooks.canvas()->hasImage() || hooks.projectHost->incognito || address.isEmpty() || pairTarget::hostOwns(hooks.pairing(), address))
      return true;
    return confirmReplaceWithBlank(&w, /*overWindow=*/true);
  }

  bool SourceOpener::loadOverCurrent(const QImage& img, const QString& blankColor) {
    if (leaveHostProject()) return false;   // a guest never replaces its host's picture: it starts a local project
    if (img.isNull() || !hooks.canvas()->hasImage() || hooks.projectHost->incognito || hooks.remote->session->getLink().address.isEmpty())
      return false;
    hooks.canvas()->loadFromImage(img);   // the lines go with the old picture; the binding stays
    hooks.projectHost->docSource.setBytes({}, {});
    hooks.projectHost->docSource.currentSource.clear();
    hooks.projectHost->docSource.currentResource.clear();
    hooks.projectHost->docSource.blankColor = blankColor;
    hooks.canvas()->setBlankPage(!blankColor.isEmpty());
    hooks.refreshActions();
    hooks.fitToWindow();
    hooks.playImageArrival();
    QPointer<MainWindow> self(&w);
    replaceServerOriginal([this, self] { if (self) hooks.projectHost->saveToActiveProject(); }, blankColor);
    return true;
  }

}  // namespace stencil::gui
