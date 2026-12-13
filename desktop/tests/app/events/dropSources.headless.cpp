// What the NATIVE drag pasteboard adds to the ranked candidates (app/events/dropSources.cpp):
// the html flavor Qt never maps, the urls it dropped, and a promised file. AppKit is not
// reachable from a synthesised drag, so the finds are injected through the DragPasteboard seam
// and the promise's bounded wait is driven by a poll of the test's own.
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QMimeData>
#include <QStringEncoder>
#include <QUrl>
#include <cstdio>

#include "dragPasteboard.hpp"
#include "dropSources.hpp"
#include "support/check.hpp"

using stencil::gui::DropSrc;
using stencil::gui::droppableSource;
using stencil::gui::isLinkOnlyDrag;
using stencil::gui::rankedImageUrls;
using stencil::support::DragPasteboard;

namespace {
  const QString AVATAR = QStringLiteral("https://avatars.githubusercontent.com/u/43030001?v=4");
  const QString LINK = QStringLiteral("https://github.com/account");
  const QString FULL_SIZE = QStringLiteral("https://example.com/full.jpg");
  const QString BITMAP = QStringLiteral("data:image/png;base64,iVBORw0KGgo=");
  const QString PROMISED = QStringLiteral("/tmp/stencil-drop/dragged.png");

  QString wrappedImg(const QString& src) {
    return QStringLiteral("<a href=\"/account\"><img class=\"avatar\" src=\"%1\" /></a>").arg(src);
  }

  void linkOnlyDrag(QMimeData& mime) {
    mime.setUrls({QUrl(LINK)});
    mime.setText(LINK);
  }

  QString joined(const QStringList& l) { return l.join(QLatin1Char(' ')); }

  void checkList(const QStringList& got, const QStringList& want, const char* msg) {
    check(got == want, msg);
    if (got != want)
      std::printf("       got  [%s]\n       want [%s]\n", qPrintable(joined(got)),
                  qPrintable(joined(want)));
  }
}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);

  // The reported failure: Chrome crossed the pasteboard, Qt showed only the wrapper link.
  {
    QMimeData mime;
    linkOnlyDrag(mime);
    DragPasteboard native;
    native.html = wrappedImg(AVATAR).toUtf8();
    checkList(rankedImageUrls(&mime, QString(), native), {AVATAR, LINK},
              "the native html flavor recovers the <img> the link wrapped");
  }

  // A page can put anything in a drag: a script, a local path or a root-relative src is never a candidate.
  {
    QMimeData mime;
    mime.setUrls({QUrl(QStringLiteral("javascript:alert(1)"))});
    mime.setHtml(QStringLiteral("<img src=\"file:///etc/hosts\"><img src=\"/me.png\">"));
    mime.setText(QStringLiteral("file:///Users/me/secret.png"));
    DragPasteboard native;
    native.urls = {QStringLiteral("javascript:void(0)"), QStringLiteral("/relative.png"), FULL_SIZE};
    checkList(rankedImageUrls(&mime, QString(), native), {FULL_SIZE}, "script, file and root-relative urls are dropped");
  }

  // A local file: url is a Finder drag's alone; beside a page's html it is the page's word.
  {
    const QUrl script = QUrl::fromLocalFile(QStringLiteral("/Users/me/Downloads/run.stc"));
    QMimeData finder;
    finder.setUrls({script});
    check(droppableSource(&finder).kind == DropSrc::LOCAL_FILE, "a Finder drag of a script is a local file");
    QMimeData page;
    page.setUrls({script});
    page.setHtml(QStringLiteral("<a href=\"#\">drag me</a>"));
    check(droppableSource(&page).kind == DropSrc::NONE, "a page's uri-list naming a local script is never one");
    QMimeData moz;
    moz.setUrls({script});
    moz.setData(QStringLiteral("text/x-moz-url"), script.toString().toUtf8());
    check(droppableSource(&moz).kind == DropSrc::NONE, "…nor beside a text/x-moz-url");
    DragPasteboard native;
    native.html = QByteArrayLiteral("<a href=\"#\">drag me</a>");
    check(droppableSource(&finder, QString(), native).kind == DropSrc::NONE,
          "…nor beside the html only the native pasteboard holds");
  }

  // The gate in front of the page scan: only a drag whose every candidate is a page url.
  {
    QMimeData bare;
    linkOnlyDrag(bare);
    check(isLinkOnlyDrag(&bare), "a wrapper link alone is a link-only drag");
    DragPasteboard native;
    native.html = wrappedImg(AVATAR).toUtf8();
    check(!isLinkOnlyDrag(&bare, QString(), native), "an <img> src on the pasteboard is not");
    native = {};
    native.filePath = PROMISED;
    check(!isLinkOnlyDrag(&bare, QString(), native), "nor is a promised file");
    check(!isLinkOnlyDrag(&bare, BITMAP), "nor is a rendered bitmap");
    QMimeData named;
    named.setUrls({QUrl(FULL_SIZE)});
    check(!isLinkOnlyDrag(&named), "nor is a url that names an image");
    QMimeData local;
    local.setUrls({QUrl::fromLocalFile(QStringLiteral("/tmp/a.png"))});
    check(!isLinkOnlyDrag(&local), "nor is a local file");
  }

  // A promised file is bytes in hand, so it backs up the url that names an image, never replaces it.
  {
    QMimeData mime;
    mime.setUrls({QUrl(FULL_SIZE)});
    DragPasteboard native;
    native.filePath = PROMISED;
    checkList(rankedImageUrls(&mime, BITMAP, native), {FULL_SIZE, PROMISED, BITMAP},
              "a named url keeps the head and the promised file catches it");
  }

  // Nothing here names an image: the file the browser wrote beats both the link and the bitmap.
  {
    QMimeData mime;
    linkOnlyDrag(mime);
    DragPasteboard native;
    native.filePath = PROMISED;
    checkList(rankedImageUrls(&mime, BITMAP, native), {PROMISED, BITMAP, LINK},
              "a promised file outranks the rendered bitmap and the wrapper link");
  }

  // What browsers put on a drag, Qt's flavors alone: a wrapped avatar (url list = the wrapper link, the picture only in
  // the html), its src serialised with &amp;, a text/x-moz-url ("URL\ntitle"), UTF-16 html with a BOM, a bitmap.
  {
    const auto avatarDrag = [](QMimeData& m, const QString& src) { m.setUrls({QUrl(LINK)}); m.setHtml(wrappedImg(src)); m.setText(LINK); };
    QMimeData avatar, escaped, moz, utf16, gallery, bare;
    avatarDrag(avatar, AVATAR);
    avatarDrag(escaped, QStringLiteral("https://avatars.githubusercontent.com/u/43030001?s=64&amp;v=4"));
    moz.setUrls({QUrl(LINK)});
    moz.setData(QStringLiteral("text/x-moz-url"), QByteArrayLiteral("https://example.com/cat.png\nCat"));
    QByteArray le = QStringEncoder(QStringEncoder::Utf16LE).encode(wrappedImg(AVATAR));
    utf16.setUrls({QUrl(LINK)});
    utf16.setData(QStringLiteral("text/html"), le.prepend("\xFF\xFE", 2));
    gallery.setUrls({QUrl(FULL_SIZE)});
    linkOnlyDrag(bare);
    checkList(rankedImageUrls(&avatar), {AVATAR, LINK}, "a wrapped avatar ranks the <img> src ahead of its link, kept as a fallback");
    checkList(rankedImageUrls(&escaped), {QStringLiteral("https://avatars.githubusercontent.com/u/43030001?s=64&v=4"), LINK},
              "an escaped src is decoded before it is fetched");
    checkList(rankedImageUrls(&moz), {QStringLiteral("https://example.com/cat.png"), LINK}, "a moz-url-only drag still carries the picture");
    checkList(rankedImageUrls(&utf16), {AVATAR, LINK}, "a UTF-16 html fragment is read by its BOM");
    checkList(rankedImageUrls(&bare, BITMAP), {BITMAP, LINK}, "a dragged bitmap beats a url that names no image");
    checkList(rankedImageUrls(&gallery, BITMAP), {FULL_SIZE, BITMAP}, "a url naming an image keeps the head; the bitmap backs it");
  }

  // A url flavor Qt left on the pasteboard is a candidate like any other.
  {
    QMimeData mime;
    linkOnlyDrag(mime);
    DragPasteboard native;
    native.urls = {QStringLiteral("ftp://example.com/x.png"), FULL_SIZE};
    checkList(rankedImageUrls(&mime, QString(), native), {FULL_SIZE, LINK},
              "a native url joins the walk, and a scheme we cannot fetch does not");
  }

  // Off Apple, and on any drag the reader finds nothing in, the ranking is the one shipped before.
  {
    QMimeData mime;
    mime.setUrls({QUrl(LINK)});
    mime.setHtml(wrappedImg(AVATAR));
    mime.setText(LINK);
    checkList(rankedImageUrls(&mime, BITMAP, DragPasteboard{}),
              rankedImageUrls(&mime, BITMAP), "an empty native find ranks identically");
    checkList(rankedImageUrls(&mime, BITMAP), {AVATAR, BITMAP, LINK},
              "…and that ranking is still the shipped one");
  }

  {
    QElapsedTimer clock;
    clock.start();
    const QString gaveUp = stencil::support::awaitFile([] { return QString(); }, 120);
    const qint64 spent = clock.elapsed();
    check(gaveUp.isEmpty() && spent >= 120, "a promise that never lands gives up on its deadline");
    check(spent < 1000, "…and gives up AT the deadline, so the walk carries on");

    int calls = 0;
    const QString landed = stencil::support::awaitFile(
        [&calls] { return ++calls < 3 ? QString() : PROMISED; }, 5000);
    check(landed == PROMISED, "a promise that lands is taken as soon as it does");
  }

  {
    const QString dir = stencil::support::dropScratchDir();
    check(!dir.isEmpty() && QDir(dir).exists(), "the promise scratch dir is created");
    const QFile::Permissions perms = QFile::permissions(dir);
    check(!(perms & (QFileDevice::ReadGroup | QFileDevice::ReadOther)),
          "…owner-only, so a promised file is never world-readable");
    QFile stale(QDir(dir).filePath(QStringLiteral("stale.png")));
    check(stale.open(QIODevice::WriteOnly), "a leftover file can be planted");
    stale.close();
    check(stencil::support::dropScratchDir() == dir && !stale.exists(),
          "…and the next read takes the previous drop's file away");
  }

#ifndef Q_OS_MACOS
  {
    const stencil::support::pasteboard::Offer offer = stencil::support::pasteboard::read();
    check(offer.html.isEmpty() && offer.urls.isEmpty() && !offer.promise,
          "the non-Apple stub offers nothing");
    check(!stencil::support::pasteboard::fetch(QStringLiteral("/tmp"))
              && stencil::support::pasteboard::poll().isEmpty(),
          "…and fetches nothing, so readDragPasteboard() is inert there");
  }
#endif

  std::printf("\n%s (%d failure%s)\n", failures ? "FAILURE" : "SUCCESS", failures,
              failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
