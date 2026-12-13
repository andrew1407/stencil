#include "ScriptHost.hpp"
#include "WindowActions.hpp"
#include "CanvasWidget.hpp"
#include "ScriptBuffer.hpp"
#include "fetchGuard.hpp"

#include <QApplication>
#include <QDateTime>
#include <QTimer>

// What reaches the script from outside the window: a stencil:// link's script, opened in the
// Script window, never run (browser twin js/index.js openLaunchScript).
namespace stencil::gui {

  namespace {

    constexpr int PICTURE_POLL_MS = 100;

  }  // namespace

  void ScriptHost::adoptLinkedScript(const QString& text, std::optional<LinkedPictureWait> wait) {
    // The linked picture decodes off the event loop: wait for the canvas to show another one or
    // the load to fail, bounded by the fetch deadline (a server link's connect can stall), and for
    // any question already up to be answered, so the Script window never opens over it.
    auto* poll = new QTimer(hooks.window);
    const qint64 deadline = QDateTime::currentMSecsSinceEpoch() + net::fetchGuard::fetchTimeoutMs() * 2;
    QObject::connect(poll, &QTimer::timeout, hooks.window, [this, poll, text, wait, deadline] {
      const bool settled = !wait || hooks.loadFailures() != wait->failuresBefore ||
                           (hooks.canvas()->hasImage() &&
                            hooks.canvas()->getOriginalImage().cacheKey() != wait->pictureBefore);
      if (!settled && QDateTime::currentMSecsSinceEpoch() < deadline) return;
      if (QApplication::activeModalWidget()) return poll->setInterval(PICTURE_POLL_MS);
      poll->stop();
      poll->deleteLater();
      model::ScriptBuffer::instance().setText(text, /*fromLink=*/true);
      hooks.acts->script->trigger();
    });
    poll->start(wait ? PICTURE_POLL_MS : 0);
  }

}  // namespace stencil::gui
