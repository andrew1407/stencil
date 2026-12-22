// The host's backing: every write a pairing accepts lands in the window's local projects — a project
// a guest creates becomes a local one, its picture saved with it, a peer's layout, name, colour,
// description and keywords reach the shared record, and a guest's blank colour is redrawn here.
// Browser twin: browser/js/net/pair/entries.js storeBacking.
#include "PairWindow.hpp"
#include "MainWindow.hpp"
#include "MediaLoader.hpp"
#include "PairHostStore.hpp"
#include "ProjectFlows.hpp"
#include "ProjectTitleController.hpp"
#include "RemoteSession.hpp"
#include "ServerClient.hpp"
#include "SharedState.hpp"
#include "fileBytes.hpp"
#include "stamps.hpp"
#include "rowWork.hpp"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QSize>

namespace stencil::gui {

  namespace pair = stencil::net::pair;

  namespace {
    struct GuestPicture {
      QByteArray png;
      QSize size;
    };

    // The record's meta fields (the wire drops what is empty).
    void adoptRecord(Project& p, const QJsonObject& rec) {
      if (rec.contains("name")) p.meta.name = rec.value("name").toString().toStdString();
      p.meta.updatedAt = static_cast<long long>(rec.value("updatedAt").toDouble());
      p.meta.color = rec.value("color").toString().toStdString();
      p.meta.description = rec.value("description").toString().toStdString();
      p.meta.keywords.clear();
      for (const QJsonValue& k : rec.value("keywords").toArray()) p.meta.keywords.push_back(k.toString().toStdString());
      p.meta.blankColor = rec.value("blankColor").toString().toStdString();
      p.meta.blank = !p.meta.blankColor.empty();
    }
  }  // namespace

  pair::PairBacking PairWindow::backing() {
    pair::PairBacking b;
    b.newId = [this] { return QString::fromStdString(hooks.projectHost->projectsStore.createId(nowMs(), makeSalt())); };
    b.created = [this](const QJsonObject& rec, const QJsonValue& layout) {
      const QString id = rec.value("id").toString();
      if (id.isEmpty() || hooks.projectHost->findProject(id.toStdString())) return;
      Project p;
      p.meta.id = id.toStdString();
      p.meta.createdAt = static_cast<long long>(rec.value("createdAt").toDouble());
      p.meta.expiresAt = 0;   // a new project never expires
      adoptRecord(p, rec);
      int w = 0, h = 0;
      if (layout.isObject())
        p.lines = fileStore::parseLayoutJson(layout.toObject(), w, h, &p.cropRect, &p.rotationQuarters, &p.mirrored, &p.imageTurn);
      hooks.projectHost->projectList.push_back(p);
      SharedState::instance().saveProjects(&this->w);
    };
    b.updated = [this](const QJsonObject& rec, const QJsonValue& layout) {
      const QString id = rec.value("id").toString();
      Project* p = hooks.projectHost->findProject(id.toStdString());
      if (!p) return;
      int w = 0, h = 0;
      if (layout.isObject())
        p->lines = fileStore::parseLayoutJson(layout.toObject(), w, h, &p->cropRect, &p->rotationQuarters, &p->mirrored, &p->imageTurn);
      adoptRecord(*p, rec);
      SharedState::instance().saveProjects(&this->w);
      if (id == hooks.projectHost->activeProjectId) hooks.projectTitle()->updateProjectTitle();
    };
    // A picture a guest gave a project, decoded and re-encoded on the pool; the editor's own one is its own to keep.
    const auto takes = [this](const QString& id) {
      const RemoteLink& link = hooks.remote->session->getLink();
      return hooks.projectHost->findProject(id.toStdString()) && id != hooks.projectHost->activeProjectId &&
             !(net::ServerClient::isPairAddress(link.address) && link.id == id);
    };
    b.fileWritten = [this, takes](const QJsonObject& rec, const QString& kind, const QByteArray& bytes, const QString&) {
      const QString id = rec.value("id").toString();
      if (kind != QLatin1String("original") || !takes(id)) return;
      // A guest's bytes: under the cap every picture is opened with.
      support::runOnPool<GuestPicture>(&w, [bytes] {
        const QImage img = decodeCapped(bytes);
        return img.isNull() ? GuestPicture{} : GuestPicture{pngBytes(img), img.size()};
      }, [this, takes, id](GuestPicture pic) {
        const QString dir = fileStore::stateDir() + QStringLiteral("/images");
        const QString path = dir + QLatin1Char('/') + id + QStringLiteral(".png");
        if (pic.png.isEmpty() || !takes(id) || !QDir().mkpath(dir) || !writeFileBytes(path, pic.png)) return;
        Project* p = hooks.projectHost->findProject(id.toStdString());
        p->imagePath = path;
        p->meta.hasImage = true;
        p->meta.imageW = pic.size.width();
        p->meta.imageH = pic.size.height();
        SharedState::instance().saveProjects(&w);
      });
    };
    // A guest recoloured a shared blank (§6a): redrawn from the colour, never a guest's bytes, at the size
    // of the picture the host holds (its file's header, else its own record), never a size a guest named.
    b.blankRecoloured = [this](const QJsonObject& rec, pair::PairBacking::BlankWrite write) {
      const QColor c(rec.value("blankColor").toString());
      const QString id = rec.value("id").toString();
      if (!c.isValid()) return;
      if (id == hooks.projectHost->activeProjectId ||
          (net::ServerClient::isPairAddress(hooks.remote->session->getLink().address) && hooks.remote->session->getLink().id == id))
        return hooks.projectHost->flows.applyBlankColor(c);
      const Project* p = hooks.projectHost->findProject(id.toStdString());
      if (!p) return;
      const QString path = p->imagePath;
      const QSize held(p->meta.imageW, p->meta.imageH);
      support::runOnPool<GuestPicture>(&w, [path, held, c] {
        QImageReader reader(path);
        const QSize size = path.isEmpty() ? held : reader.size();
        if (size.isEmpty() || !withinDecodeCap(size)) return GuestPicture{};
        QImage img(size, QImage::Format_RGB32);
        img.fill(c);
        return img.isNull() ? GuestPicture{} : GuestPicture{pngBytes(img), size};
      }, [write](GuestPicture pic) {
        if (!pic.png.isEmpty()) write(pic.png, pic.size.width(), pic.size.height());
      });
    };
    return b;
  }

}  // namespace stencil::gui
