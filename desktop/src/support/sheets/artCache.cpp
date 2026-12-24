#include "artCache.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>
#include <utility>

namespace stencil::support {

  namespace {
    // The keys this run wrote: a key is drawn once a run, so a file an older run left is never read.
    QSet<QString>& written() {
      static QSet<QString> keys;
      return keys;
    }

    // The art an older build wrote at the cache folder's root, before the versioned folder; dropped once a run.
    void dropRootArt() {
      static bool done = false;
      if (std::exchange(done, true)) return;
      const QDir root(QStandardPaths::writableLocation(QStandardPaths::CacheLocation));
      for (const QString& f : root.entryList({"caret-*.png", "wc-*.png", "aq-*.png", "vice-*.png"}, QDir::Files))
        QFile::remove(root.filePath(f));
    }

    bool save(const QString& path, const QImage& img) {
      QSaveFile file(path);
      return file.open(QIODevice::WriteOnly) && img.save(&file, "PNG") && file.commit();
    }
  }  // namespace

  QString artCacheDir() {
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) +
           QStringLiteral("/art-v%1").arg(ART_CACHE_VERSION);
  }

  void pruneArtFamily(const QString& family) {
    const QString dir = artCacheDir();
    QHash<QString, QDateTime> newest;   // key (its 1x and 2x as one) → the later of its two files
    for (const QFileInfo& f : QDir(dir).entryInfoList({family + "-*.png"}, QDir::Files)) {
      QString key = f.completeBaseName();
      if (key.endsWith(QLatin1String("@2x"))) key.chop(3);
      if (!newest.contains(key) || newest[key] < f.lastModified()) newest[key] = f.lastModified();
    }
    QStringList keys = newest.keys();
    std::sort(keys.begin(), keys.end(), [&newest](const QString& a, const QString& b) { return newest[a] > newest[b]; });
    const QDateTime recent = QDateTime::currentDateTime().addDays(-ART_CACHE_KEEP_DAYS);
    for (qsizetype i = ART_CACHE_CAP; i < keys.size(); ++i)
      if (!written().contains(keys[i]) && newest[keys[i]] < recent)
        for (const char* suffix : {".png", "@2x.png"}) QFile::remove(dir + '/' + keys[i] + suffix);
  }

  QString cachedArt(const QString& key, const std::function<QImage(int)>& draw, bool withRetina) {
    const QString dir = artCacheDir();
    const QString path = dir + '/' + key + QStringLiteral(".png");
    if (written().contains(key) && QFile::exists(path)) return path;   // another run may have pruned it
    dropRootArt();
    QDir().mkpath(dir);
    for (const int scale : {1, 2}) {
      if (scale == 2 && !withRetina) break;
      if (!save(scale == 1 ? path : dir + '/' + key + QStringLiteral("@2x.png"), draw(scale))) return QString();
    }
    written().insert(key);
    pruneArtFamily(key.section('-', 0, 1));
    return path;
  }

  QString cachedArtPath(const QString& key, const QSize& size, const std::function<void(QPainter&)>& paint, bool isRetina) {
    return cachedArt(key, [&](int k) {
      QImage img(size * k, QImage::Format_ARGB32_Premultiplied);
      img.fill(Qt::transparent);
      QPainter p(&img);
      p.setRenderHint(QPainter::Antialiasing);
      p.scale(k, k);
      paint(p);
      p.end();
      return img;
    }, isRetina);
  }

}  // namespace stencil::support
