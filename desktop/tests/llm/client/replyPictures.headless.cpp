// A reply's pictures in the chat (llm-chat.md §14, src/llm/client/generatedPictures): the decode under maxSide,
// clips kept, the dropped line, the §14.3 names and description, the §14.2 places and the saved notice.
// Browser twin: browser/js/llm/generatedPictures.js.
#include "generatedPictures.hpp"

#include <QBuffer>
#include <QCoreApplication>
#include <QImage>

#include "../../support/check.hpp"
#include "../../support/media/animatedGif.hpp"

using namespace stencil::llm;

namespace {
  ChatImage png(int w, int h) {
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(Qt::red);
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return {QStringLiteral("image/png"), bytes.toBase64()};
  }

  void settles() {
    const SettledPictures s = settleReplyPictures({png(4, 3), png(9, 2), {QStringLiteral("image/png"), "iVBORw0KGgo="}}, 8, 64);
    check(s.pictures.size() == 1 && s.pictures[0].image.size() == QSize(4, 3), "a picture within maxSide decodes");
    check(s.pictures.value(0).mediaType == QLatin1String("image/png") && !s.pictures.value(0).bytes.isEmpty(),
          "it keeps the bytes the model sent and their type");
    check(s.dropped == 2, "one past maxSide and one that does not decode are dropped");
    const QByteArray gif = stencil::testsupport::animatedGif(QSize(6, 4), {Qt::red, Qt::green}, {10, 10});
    const QByteArray wide = stencil::testsupport::animatedGif(QSize(9, 4), {Qt::red}, {10});
    const SettledPictures c = settleReplyPictures({{QStringLiteral("image/gif"), gif.toBase64()},
                                                   {QStringLiteral("image/gif"), wide.toBase64()},
                                                   {QStringLiteral("video/mp4"), "AAAAGGZ0eXBpc29t"}}, 8, 64);
    check(c.pictures.size() == 2 && c.pictures[0].isClip() && c.pictures[0].image.size() == QSize(6, 4) &&
              c.pictures[0].bytes == gif, "a GIF clip keeps its bytes and shows its first frame");
    check(c.pictures.value(1).mediaType == QLatin1String("video/mp4") && c.pictures.value(1).image.isNull(),
          "a video is kept for its player to decode");
    check(c.dropped == 1, "a GIF past maxSide is dropped");
    const SettledPictures p = settleReplyPictures({png(8, 4), png(8, 5)}, 8, 32);
    check(p.pictures.size() == 1 && p.pictures[0].image.size() == QSize(8, 4) && p.dropped == 1,
          "a picture past maxPixels is dropped though each side fits");
  }

  void notes() {
    check(droppedPicturesNote(0).isEmpty(), "nothing dropped, no line");
    check(droppedPicturesNote(1) == QLatin1String("1 picture from the model was dropped (unsupported or too large)"),
          "one dropped, singular");
    check(droppedPicturesNote(3) == QLatin1String("3 pictures from the model were dropped (unsupported or too large)"),
          "several dropped, plural");
    check(pictureExtension("image/jpeg") == "jpg" && pictureExtension("image/webp") == "webp" &&
              pictureExtension("image/png") == "png", "extensions by media type");
    check(pictureExtension("image/gif") == "gif" && pictureExtension("video/mp4") == "mp4" &&
              pictureExtension("video/webm") == "webm", "a clip's extension by its type");
  }

  void names() {
    check(generatedName("Plan", "photo") == "Plan (generated)", "a project's name first");
    check(generatedName("", "photo") == "photo (generated)", "else an open image's base name");
    check(generatedName("", "") == "Generated image", "else Generated image");
    check(generatedDescription("Plan", "") == "Generated from \"Plan\"", "the description names the source");
    check(generatedDescription("", "").isEmpty(), "no source, no description");
    check(freeGeneratedName("Plan (generated)", {"plan (generated) ", "Plan (generated) 2"}) == "Plan (generated) 3",
          "freed past taken names, trimmed and case-insensitive");
    check(freeGeneratedName("Generated image", {"Other"}) == "Generated image", "a free name is kept");
  }

  void places() {
    using Kind = PictureDestination::Kind;
    const QVector<PictureDestination> none = pictureDestinations({}, {}, {});
    check(none.size() == 1 && none[0].kind == Kind::LOCAL && none[0].label == "Locally", "no connection: Locally alone");
    const QVector<PictureDestination> all =
        pictureDestinations({"https://a.example/", "http://b.example"}, "https://x.pair.invalid", "Studio");
    check(all.size() == 4 && all[1].kind == Kind::SERVER && all[1].label == "a.example" && all[2].label == "b.example",
          "each live server by its host, in order");
    check(all[3].kind == Kind::HOST && all[3].label == "Studio", "then the paired host by its device name");
    check(homeDestination(all, "http://b.example").label == "b.example", "Save a copy goes home when home is live");
    check(homeDestination(all, "https://gone.example").kind == Kind::LOCAL, "else locally");
    check(savedPictureNotice("N", all[0], false) == QStringLiteral("Saved “N” locally"), "a local save's notice");
    check(savedPictureNotice("N", all[3], true) == QStringLiteral("Saved and opened “N” on the host Studio"),
          "a host save-and-open's notice");
  }
}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  settles();
  notes();
  names();
  places();
  std::printf("\n%s (%d failure%s)\n", failures ? "FAILURE" : "SUCCESS", failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
