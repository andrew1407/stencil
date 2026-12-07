// The picture an empty editor gets with a skin's word (browser js/ui/skin/scene.js): the skin's own picture and
// word under the skin's name, or the project it made before. A versioned scene (retrowave's) remembers which project
// it made for which picture, so a newer picture is painted fresh and an older project stays as the user left it.
#include "MainWindow.hpp"
#include "ThemePainterParts.hpp"
#include "CanvasWidget.hpp"
#include "ChatPlanTarget.hpp"
#include "fileStore.hpp"

#include <QCoreApplication>
#include <QJsonObject>

namespace stencil::gui {

  namespace {
    QJsonObject recordOf(const QString& skin) {
      QJsonObject scenes;
      fileStore::loadSkin(&scenes);
      return scenes.value(skin).toObject();
    }
    // Written beside the skin on now, which the toggle has just stored.
    void writeRecord(const QString& skin, const QString& id, int version) {
      QJsonObject scenes;
      const QString on = fileStore::loadSkin(&scenes);
      scenes.insert(skin, QJsonObject{{"id", id}, {"version", version}});
      fileStore::saveSkin(on, &scenes);
    }
  }  // namespace

  void ThemePainter::settleSkinScene(const SkinShow& show) {
    if (show.sceneVersion <= 0) {
      if (!openSkinProject(show.projectName())) skinScene(show);
      return;
    }
    const QJsonObject rec = recordOf(QString(show.name));
    const QString id = rec.value("id").toString();
    if (rec.value("version").toInt() == show.sceneVersion && !id.isEmpty() && openSkinProject(show.projectName(), id)) return;
    skinScene(show);
    if (!hooks.projectHost->activeProjectId.isEmpty()) writeRecord(QString(show.name), hooks.projectHost->activeProjectId, show.sceneVersion);
  }

  // The local project the skin named before (or, with `id`, that one project), reopened; false without one.
  bool ThemePainter::openSkinProject(const QString& name, const QString& onlyId) {
    const QString want = name.trimmed().toLower();
    for (const Project& p : hooks.projectHost->projectList) {
      const QString id = QString::fromStdString(p.meta.id);
      if ((onlyId.isEmpty() ? QString::fromStdString(p.meta.name).trimmed().toLower() != want : id != onlyId) ||
          hooks.projectHost->projectOpenInOtherWindow(id))
        continue;
      if (hooks.projectHost->incognito) hooks.acts->incognito->setChecked(false);
      if (hooks.projectHost->loadProjectIntoCanvas(id)) return true;
    }
    return false;
  }

  // Mirrors createBlankImage: a synthetic picture with no provenance, the word as one step on the user's
  // own history, and a local project under the skin's name; a guest's editor leaves its host's project first.
  void ThemePainter::skinScene(const SkinShow& show) {
    hooks.sourceOpener->leavePairedProject();   // a demo scene never becomes a shared project's picture
    if (hooks.projectHost->incognito) hooks.acts->incognito->setChecked(false);
    if (hooks.settings->imageFilter != QLatin1String("none")) hooks.applyImageFilter("none", /*asUndoStep=*/false);
    hooks.projectHost->activeProjectId.clear();
    hooks.canvas()->loadFromImage(show.paint());
    hooks.projectHost->docSource.setBytes({}, {});
    hooks.projectHost->docSource.currentSource.clear();
    hooks.projectHost->docSource.currentResource.clear();
    hooks.projectHost->docSource.blankColor.clear();
    hooks.canvas()->setBlankPage(false);
    const QSize picture = hooks.canvas()->getImage().size();
    core::Lines lines = hooks.canvas()->getLines();
    for (const support::WordLine& wl : show.words(picture.width(), picture.height())) {
      core::Line line;
      line.locked = true;
      line.color = wl.color.toStdString();
      line.fillColor = wl.fillColor.toStdString();
      line.thickness = wl.thickness;
      for (const QPointF& p : wl.points) line.points.push_back(core::Point{p.x(), p.y()});
      lines.push_back(line);
    }
    ChatPlanTarget(w).commitLayoutLines(lines);
    hooks.refreshActions();
    // The picture's controls re-wrap the toolbar: the view settles before the fit, and the arrival measures what it leaves.
    for (int i = 0; i < 2; ++i) QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
    hooks.fitToWindow();
    hooks.playImageArrival();   // browser settle.js playCanvasArrival: the scene lands like any picture
    hooks.projectHost->createLocalProject(show.projectName(), /*announce=*/false);
  }

}  // namespace stencil::gui
