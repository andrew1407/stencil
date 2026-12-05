// io/MediaLoader's remote branches behind one guard verdict, DNS included: a refused source fails
// before any media player exists, a remote clip is downloaded through the guard (its redirect
// refused, never followed) and played from its bytes, and every decode, an inline one too, is capped.
#include "MediaLoader.hpp"

#include <QBuffer>
#include <QHostAddress>
#include <QImage>
#include <QMediaPlayer>
#include <QString>
#include <QStringList>
#include <QTcpServer>
#include <QTcpSocket>
#include <cstdio>

#include "../support/check.hpp"
#include "mediaLoaderDrive.hpp"
#include "quickTimeClip.hpp"

using stencil::gui::MediaLoader;
using stencil::test::drive;
using stencil::test::Run;

void checkGuardedRemote() {
  // "localhost." is a name to the literal check, and resolves to loopback, which strict refuses.
  for (const QString& src : {QStringLiteral("http://localhost.:9/clip.mp4"), QStringLiteral("http://localhost.:9/picture")}) {
    MediaLoader loader;
    loader.setStrictFetch(true);
    const Run run = drive(loader, [&] { loader.load(src, 0); });
    check(run.fails == 1 && run.loads == 0, "a strict source whose name resolves to loopback fails once");
    check(run.error.contains(QStringLiteral("refusing to fetch")), "…refused by the guard, not by a timeout");
    check(loader.findChildren<QMediaPlayer*>().isEmpty(), "…before any media player was built");
  }
}

namespace {

  // Answers every request with `reply` and keeps each request line, so a test sees what was dialled.
  struct CannedServer {
    QTcpServer server;
    QByteArray reply;
    QStringList asked;
    bool listen() {
      QObject::connect(&server, &QTcpServer::newConnection, &server, [this] {
        QTcpSocket* s = server.nextPendingConnection();
        QObject::connect(s, &QTcpSocket::readyRead, s, [this, s] {
          asked << QString::fromLatin1(s->readAll().split('\r').value(0));
          s->write(reply);
          s->disconnectFromHost();
        });
        QObject::connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
      });
      return server.listen(QHostAddress::LocalHost, 0);
    }
    QString url(const char* path) const {
      return QStringLiteral("http://127.0.0.1:%1/%2").arg(server.serverPort()).arg(QLatin1String(path));
    }
  };

}  // namespace

void checkRemoteClip() {
  CannedServer bounce;
  check(bounce.listen(), "the redirecting server listens");
  bounce.reply = "HTTP/1.1 302 Found\r\nLocation: /moved.mp4\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
  MediaLoader loader;
  const Run run = drive(loader, [&] { loader.load(bounce.url("clip.mp4"), 0); });
  check(run.fails == 1 && run.error.contains(QStringLiteral("redirects")), "a remote clip's redirect is refused");
  check(bounce.asked == QStringList{QStringLiteral("GET /clip.mp4 HTTP/1.1")}, "…its target never asked for");
  check(loader.findChildren<QMediaPlayer*>().isEmpty(), "…and no media player dialled the URL itself");

  CannedServer clip;
  check(clip.listen(), "the clip server listens");
  const QByteArray mov = stencil::test::quickTimeClip(QSize(64, 48), 10);
  clip.reply = "HTTP/1.1 200 OK\r\nContent-Type: video/quicktime\r\nContent-Length: " + QByteArray::number(mov.size()) +
               "\r\nConnection: close\r\n\r\n" + mov;
  const Run played = drive(loader, [&] { loader.load(clip.url("clip.mov"), 0); });
  check(clip.asked.size() == 1, "a remote clip is downloaded once, by the guard");
  if (played.loads == 1) check(loader.isVideoSource(), "…and opens from its bytes through the video path");
  else std::printf("  (skip) this media backend plays no QuickTime clip: %s\n", qPrintable(played.error));
}

// The shared decode cap (io/mediaTypes.cpp decodeCapped): a header past LIMITS.imageMaxSide is refused
// before a pixel is allocated, and a picture past Qt's default 256 MB allocation limit, yet within
// the cap, decodes as it does on every other surface.
void checkDecodeCap() {
  // A real 20000 x 1 PNG: tiny on disk, one side past the cap.
  QByteArray png;
  {
    QImage wide(20000, 1, QImage::Format_RGB32);
    wide.fill(Qt::red);
    QBuffer out(&png);
    out.open(QIODevice::WriteOnly);
    wide.save(&out, "PNG");
  }
  bool tooLarge = false;
  check(stencil::gui::decodeCapped(png, &tooLarge).isNull() && tooLarge, "a header past the side cap is refused as too large");
  check(stencil::gui::imageTooLargeMessage().contains(QStringLiteral("16384")), "…with the shared message");
  MediaLoader loader;
  const Run inline_ = drive(loader, [&] { loader.load(QStringLiteral("data:image/png;base64,") + QString::fromLatin1(png.toBase64()), 0); });
  check(inline_.fails == 1 && inline_.error == stencil::gui::imageTooLargeMessage(), "…and so is an inline data: picture");

  QImage big(8200, 8200, QImage::Format_RGB32);   // 269 MB decoded: past Qt's own 256 MB default
  big.fill(Qt::darkGreen);
  QByteArray bytes;
  QBuffer buf(&bytes);
  buf.open(QIODevice::WriteOnly);
  big.save(&buf, "PNG", 100);
  big = QImage();
  const QImage back = stencil::gui::decodeCapped(bytes, &tooLarge);
  check(!tooLarge && back.size() == QSize(8200, 8200), "a 67 MP picture within the cap decodes");
}
