// The sheets' drawn-picture cache (src/support/sheets/artCache): a key is drawn once a run at 1x and 2x and
// found after, a family is pruned to its newest ART_CACHE_CAP keys with this run's and the recent ones kept, and
// another family is never touched. Runs under its own application name, so the cache folder is its own, removed at the end.
#include "artCache.hpp"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <cstdio>

#include "../../support/check.hpp"

namespace sup = stencil::support;

namespace {
  // A file an older run left: written straight to the folder, dated `ageS` seconds back.
  void plant(const QString& dir, const QString& name, int ageS) {
    QFile f(dir + '/' + name);
    if (f.open(QIODevice::WriteOnly)) f.write("png");
    f.flush();   // a write flushed at close would date the file now
    f.setFileTime(QDateTime::currentDateTime().addSecs(-ageS), QFileDevice::FileModificationTime);
  }
}  // namespace

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  QCoreApplication::setApplicationName(QStringLiteral("stencil-artcache-test"));
  const QString dir = sup::artCacheDir();
  QDir(dir).removeRecursively();
  check(dir.endsWith(QStringLiteral("/art-v%1").arg(sup::ART_CACHE_VERSION)), "the folder carries the cache version");

  int draws = 0;
  const auto draw = [&draws](int scale) {
    ++draws;
    QImage img(4 * scale, 4 * scale, QImage::Format_ARGB32);
    img.fill(Qt::red);
    return img;
  };
  const QString path = sup::cachedArt(QStringLiteral("tt-art-fresh"), draw);
  check(path == dir + QStringLiteral("/tt-art-fresh.png") && QFile::exists(path) &&
            QImage(dir + QStringLiteral("/tt-art-fresh@2x.png")).width() == 8 && draws == 2,
        "a key is drawn at 1x and 2x into the folder");
  check(sup::cachedArt(QStringLiteral("tt-art-fresh"), draw) == path && draws == 2, "…and found, not redrawn, for the rest of the run");
  check(sup::cachedArt(QStringLiteral("tt-art-flat"), draw, false) != QString() && draws == 3 &&
            !QFile::exists(dir + QStringLiteral("/tt-art-flat@2x.png")),
        "without retina only the 1x is written");

  // An older run's files: CAP + 5 keys in the family (each 1x and 2x), one of another family, all older than
  // this run's. The family keeps its newest CAP keys counting this run's, so the 7 oldest planted ones go.
  const int planted = sup::ART_CACHE_CAP + 5, past = sup::ART_CACHE_KEEP_DAYS * 86400;
  for (int i = 0; i < planted; ++i) {
    plant(dir, QStringLiteral("tt-art-old%1.png").arg(i, 2, 10, QLatin1Char('0')), past + 100 + i);
    plant(dir, QStringLiteral("tt-art-old%1@2x.png").arg(i, 2, 10, QLatin1Char('0')), past + 100 + i);
  }
  plant(dir, QStringLiteral("zz-other-old.png"), 100000);
  sup::pruneArtFamily(QStringLiteral("tt-art"));
  const QStringList left = QDir(dir).entryList({QStringLiteral("tt-art-old*.png")}, QDir::Files);
  const int dropped = planted + 2 - sup::ART_CACHE_CAP;
  bool newestKept = true, oldestGone = true;
  for (int i = 0; i < planted; ++i) {
    const QString one = QStringLiteral("tt-art-old%1.png").arg(i, 2, 10, QLatin1Char('0'));
    const QString two = QStringLiteral("tt-art-old%1@2x.png").arg(i, 2, 10, QLatin1Char('0'));
    if (i < planted - dropped) newestKept = newestKept && left.contains(one) && left.contains(two);
    else oldestGone = oldestGone && !left.contains(one) && !left.contains(two);
  }
  check(newestKept && oldestGone && left.size() == 2 * (planted - dropped),
        "past the cap a family drops its oldest keys, both files of each");
  check(QFile::exists(path) && QFile::exists(dir + QStringLiteral("/tt-art-flat.png")), "the keys this run wrote are kept");
  check(QFile::exists(dir + QStringLiteral("/zz-other-old.png")), "another family is never pruned");

  // A key this run wrote outlives a prune even when dated older than every other key past the cap.
  QFile fresh(path);
  check(fresh.open(QIODevice::ReadWrite) &&
            fresh.setFileTime(QDateTime::currentDateTime().addSecs(-1000000), QFileDevice::FileModificationTime),
        "this run's 1x file is back-dated");
  fresh.close();
  QFile::remove(dir + QStringLiteral("/tt-art-fresh@2x.png"));
  for (int i = 0; i < 5; ++i) plant(dir, QStringLiteral("tt-art-new%1.png").arg(i), 10);
  sup::pruneArtFamily(QStringLiteral("tt-art"));
  check(QFile::exists(path), "this run's key stays however old its file looks");
  check(QDir(dir).entryList({QStringLiteral("tt-art-*.png")}, QDir::Files).size() < 2 * (planted - dropped) + 2 + 5,
        "…while the same prune drops older run's keys");

  // Another Stencil running now wrote these: past the cap, but too recent to drop.
  for (int i = 0; i < planted; ++i) plant(dir, QStringLiteral("tt-live-%1.png").arg(i), 100 + i);
  sup::pruneArtFamily(QStringLiteral("tt-live"));
  check(QDir(dir).entryList({QStringLiteral("tt-live-*.png")}, QDir::Files).size() == planted, "a recent file is kept past the cap");

  QFile::remove(path);
  const int before = draws;
  check(sup::cachedArt(QStringLiteral("tt-art-fresh"), draw) == path && QFile::exists(path) && draws == before + 2,
        "a file gone from under this run is drawn again");

  QDir(dir).removeRecursively();
  QDir().rmdir(QFileInfo(dir).path());   // the test's own app folder, now empty
  std::printf("artCache: %s\n", failures ? "FAILED" : "OK");
  return failures ? 1 : 0;
}
