#include "ProjectTitleController.hpp"
#include "Notifications.hpp"
#include "ProjectNameBar.hpp"
#include "RemoteSession.hpp"
#include "RemoteState.hpp"
#include "ServerClient.hpp"
#include "../../support/control/reveal/controlReveal.hpp"
#include "../../support/control/reveal/modeGhost.hpp"
#include "../../support/control/reveal/revealNeon.hpp"
#include "../../support/drag/colorDrag.hpp"
#include "../../support/motion/DisintegrateOverlay.hpp"
#include "../../support/motionPrefs.hpp"

#include <QCursor>
#include <QGraphicsOpacityEffect>
#include <QLineEdit>
#include <QPointer>

// Editing the project name in place: enter, commit, cancel, and the chips' hover.

namespace stencil::gui {

  // Qt has no `visibility: hidden` — a hidden widget leaves its layout; an opacity effect paints it out while it keeps its slot.
  void ProjectTitleController::setPaintedOut(QWidget* widget, bool out) {
    static constexpr const char* STATE_PROP = support::PAINTED_OUT_PROPERTY;
    if (!widget) return;
    // The LOGICAL state lives in a property: a veil mid-flight reads as "half out" and desynced the transitions.
    const QVariant prev = widget->property(STATE_PROP);
    const bool changed = !prev.isValid() || prev.toBool() != out;
    widget->setProperty(STATE_PROP, out);
    auto* fx = qobject_cast<QGraphicsOpacityEffect*>(widget->graphicsEffect());
    // Same state again: touch nothing, or an unrelated refresh snaps a forming veil to its end value.
    if (!changed && fx) return;
    if (!fx) fx = veilBehindDust(widget);
    if (prev.isValid() && changed && (neonPaint(widget, out, fx) || modePaint(widget, out, fx))) return;
    if (!prev.isValid() || !changed || !support::isDustMotionOk() || !widget->isVisible()
        || widget->width() < 8 || widget->height() < 8) {
      fx->setOpacity(out ? 0.0 : 1.0);
      return;
    }
    // One flight per control; settleReveal drops the previous one first.
    paintRevealInPlace(widget, host, out);
  }

  // Neon traces the chip's own rim in or out as it is wiped in or cut away (browser projectNameField.js neonReveal);
  // false where no light can play, and the veil is set at once.
  bool ProjectTitleController::neonPaint(QWidget* widget, bool out, QGraphicsOpacityEffect* fx) {
    if (!support::isNeonMotion() || support::motionReduced() || !widget->isVisible() || widget->width() < 8) return false;
    fx->setEnabled(false);
    const QPixmap shot = widget->grab();
    fx->setEnabled(true);
    const QRect at(widget->mapTo(widget->window(), QPoint(0, 0)), widget->size());
    QPointer<QGraphicsOpacityEffect> veil(fx);
    QPointer<QWidget> chip(widget);
    if (out) fx->setOpacity(0.0);
    // Shown only if it is still meant to be: a hover left mid-trace paints it out, and this landing must not undo that.
    return playNeonReveal(widget, !out, out ? NEON_REVEAL_OUT_MS : NEON_REVEAL_IN_MS, shot, at, {}, nullptr, [veil, chip, out] {
      if (veil && chip && !out && !chip->property(support::PAINTED_OUT_PROPERTY).toBool()) veil->setOpacity(1.0);
    });
  }

  // Sliding slides the chip's picture through its own box and Transition grows it from 60% (browser modeGhost.js revealInPlace);
  // false outside those modes, and the veil is set at once.
  bool ProjectTitleController::modePaint(QWidget* widget, bool out, QGraphicsOpacityEffect* fx) {
    if (!modeGhostMotion() || !host || !widget->isVisible() || widget->width() < 8 || widget->height() < 8) return false;
    fx->setEnabled(false);
    const QPixmap shot = widget->grab();
    fx->setEnabled(true);
    const QRect at(widget->mapTo(host, QPoint(0, 0)), widget->size());
    QPointer<QGraphicsOpacityEffect> veil(fx);
    QPointer<QWidget> chip(widget);
    const bool played = playModeGhost(host, shot, at, at, !out, Qt::Horizontal, out ? NEON_REVEAL_OUT_MS : NEON_REVEAL_IN_MS,
                                      [veil, chip, out] {
      if (veil && chip && !out && !chip->property(support::PAINTED_OUT_PROPERTY).toBool()) veil->setOpacity(1.0);
    });
    if (played) fx->setOpacity(0.0);   // the picture stands for the chip while it moves
    return played;
  }

  // GEOMETRIC, not underMouse(): the three widgets have gaps between them, and every gap flickered the hover.
  void ProjectTitleController::updateNameHover() {
    // The container's own rect (browser .project-name-field parity), gaps INSIDE it.
    const bool over = nameBar.group && nameBar.group->isVisible()
        && nameBar.group->rect().contains(nameBar.group->mapFromGlobal(QCursor::pos()));
    if (over != nameBar.hover) {
      nameBar.hover = over;
      refreshProjectNameButtons();
    }
  }

  void ProjectTitleController::enterNameEdit() {
    if (!nameBar.field || !nameBar.field->isEnabled() || nameBar.editing) return;
    if (h.viewerRefused && h.viewerRefused()) return;
    nameBar.editing = true;
    nameBar.field->setReadOnly(false);
    applyProjectNameStyle(true);  // show the accent-outlined input look
    nameBar.field->setFocus();
    nameBar.field->selectAll();
    refreshProjectNameButtons();  // reveal ✓/✗, hide ✎
  }

  void ProjectTitleController::commitProjectName() {
    const QString newName = nameBar.field->text().trimmed();
    // Server-linked session: push the rename to the server, version-guarded (mirrors setActiveProjectColor); else rename locally.
    if (!remote.session->getLink().id.isEmpty()) {
      stencil::net::ServerClient* c = remote.conns() ? remote.conns()->find(remote.session->getLink().address) : nullptr;
      if (!newName.isEmpty() && newName != remote.session->getLink().name && c && !(h.viewerRefused && h.viewerRefused())) {
        QPointer<ProjectTitleController> self(this);
        const QString id = remote.session->getLink().id;
        remote.session->putMetaAsync(
            c, remote.session->getLink().address, id,
            [c, id, newName](qint64 version, std::function<void(bool, qint64, bool)> cb) {
              c->updateProjectNameAsync(id, newName, version, cb);
            },
            // The editor may hold another project by now: that link is left alone.
            [newName](RemoteLink& link) { link.name = newName; },
            [this, self, c, newName](bool ok, qint64) {
              if (!self) return;
              if (ok) notify->success(QString("Renamed to \"%1\"").arg(newName));
              else notify->error(QString("Rename failed: %1").arg(c->lastError()));
              updateProjectTitle();   // reflect the stored name (renamed, or reverted on failure)
            });
      }
    } else if (!activeProjectId.isEmpty()) {
      h.renameLocal(activeProjectId, nameBar.field->text());
    }
    nameBar.editing = false;   // leave edit mode → field back to read-only, ✎ returns
    nameBar.field->clearFocus();
    updateProjectTitle();   // force the field/title back to the stored name
  }

  void ProjectTitleController::cancelProjectName() {
    nameBar.editing = false;   // leave edit mode
    nameBar.field->clearFocus();
    updateProjectTitle();   // revert the field to the stored name
  }
}  // namespace stencil::gui
