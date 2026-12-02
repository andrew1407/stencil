// The picture an empty editor gets with a skin's word (browser js/ui/skin/scene.js): the skin's own picture and
// word under the skin's name, or the project it made before. A versioned scene (retrowave's) remembers which project
// it made for which picture, so a newer picture is painted fresh and an older project stays as the user left it.
#include "MainWindow.hpp"
#include "ThemePainterParts.hpp"
#include "CanvasWidget.hpp"
#include "ChatPlanTarget.hpp"
#include "fileStore.hpp"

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
    if (!w.projectHost.activeProjectId.isEmpty()) writeRecord(QString(show.name), w.projectHost.activeProjectId, show.sceneVersion);
  }

  // The local project the skin named before (or, with `id`, that one project), reopened; false without one.
  bool ThemePainter::openSkinProject(const QString& name, const QString& onlyId) {
    const QString want = name.trimmed().toLower();
    for (const Project& p : w.projectHost.projectList) {
      const QString id = QString::fromStdString(p.meta.id);
      if ((onlyId.isEmpty() ? QString::fromStdString(p.meta.name).trimmed().toLower() != want : id != onlyId) ||
          w.projectHost.projectOpenInOtherWindow(id))
        continue;
      if (w.projectHost.incognito) w.acts.incognito->setChecked(false);
      if (w.projectHost.loadProjectIntoCanvas(id)) return true;
    }
    return false;
  }

  // Mirrors createBlankImage: a synthetic picture with no provenance, the word as one step on the user's
  // own history, and a local project under the skin's name; a guest's editor leaves its host's project first.
  void ThemePainter::skinScene(const SkinShow& show) {
    w.parts.sourceOpener.leavePairedProject();   // a demo scene never becomes a shared project's picture
    if (w.projectHost.incognito) w.acts.incognito->setChecked(false);
    if (w.settings.imageFilter != QLatin1String("none")) w.applyImageFilter("none", /*asUndoStep=*/false);
    w.projectHost.activeProjectId.clear();
    w.canvas->loadFromImage(show.paint());
    w.projectHost.docSource.setBytes({}, {});
    w.projectHost.docSource.currentSource.clear();
    w.projectHost.docSource.currentResource.clear();
    w.projectHost.docSource.blankColor.clear();
    w.canvas->setBlankPage(false);
    const QSize picture = w.canvas->getImage().size();
    core::Lines lines = w.canvas->getLines();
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
    w.refreshActions();
    w.fitToWindow();
    w.projectHost.createLocalProject(show.projectName(), /*announce=*/false);
  }

}  // namespace stencil::gui
