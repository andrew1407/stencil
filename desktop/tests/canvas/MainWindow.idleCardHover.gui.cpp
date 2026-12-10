// MainWindow GUI e2e — a session skin's "＋ Blank image" tile eases into its hover as the browser transitions it
// (tiles.css .idle-create-btn:hover): a mid frame is neither face, the glyph grows, and feelstencil's tile lifts on a
// black drop (--fl-hover), never a white glow (user report: it snapped lit at half way, its glyph still).
#include "../MainWindowSkin.gui.hpp"
#include "../../src/canvas/overlay/idleCardFace.hpp"

#include <QPainter>

namespace support = stencil::support;

class MainWindowGuiTest : public QObject {
  Q_OBJECT

  static constexpr int PAD = 40;
  static QRectF cardBox() { return QRectF(PAD, PAD, 150, 96); }
  static QImage paintAt(double t, int iconPx = 32) {
    const auto rest = support::skinLook().idleFace(false, 32, 1.0, -1), hot = support::skinLook().idleFace(true, 32, 1.0, -1);
    QImage img(230, 176, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    QPainter p(&img);
    QFont font = p.font();
    font.setPixelSize(13);
    auto bare = [iconPx](support::SkinLookStrategy::IdleFace f) { if (!iconPx) f.glyph = QImage(); return f; };
    stencil::gui::paintFaceCard(p, cardBox(), QStringLiteral("＋ Blank image"), font, 32, 6, 16, bare(*rest), bare(*hot), t, -1);
    p.end();
    return img;
  }
  static int differing(const QImage& a, const QImage& b) {
    int n = 0;
    for (int y = 0; y < a.height(); ++y)
      for (int x = 0; x < a.width(); ++x) n += a.pixel(x, y) != b.pixel(x, y);
    return n;
  }
  // The glyph's rows: where the card painted with it differs from the same card without it.
  static int glyphRows(double t) {
    const QImage with = paintAt(t), without = paintAt(t, 0);
    int rows = 0;
    for (int y = 0; y < with.height(); ++y) {
      bool inked = false;
      for (int x = 0; x < with.width() && !inked; ++x) inked = with.pixel(x, y) != without.pixel(x, y);
      rows += inked;
    }
    return rows;
  }

 private slots:
  void initTestCase() { prepareGuiTestCase(); }

  void aSkinsTileEasesIntoItsHover() {
    MainWindow win(nullptr, /*restoreLast=*/false);
    QVERIFY(shown(win));
    for (const char* skin : {"destiny", "creed", "playstencil", "feelstencil"}) {
      const auto toggle = [&win, skin] {
        const QString s = QString::fromLatin1(skin);
        if (s == "destiny") win.parts.theme.toggleDestiny();
        else if (s == "creed") win.parts.theme.toggleCreed();
        else if (s == "playstencil") win.parts.theme.togglePlayStencil();
        else win.parts.theme.toggleFeelStencil();
      };
      toggle();
      QVERIFY2(support::skinLook().idleFace(false, 32, 1.0, -1).has_value(), skin);
      const QImage rest = paintAt(0.0), mid = paintAt(0.5), hot = paintAt(1.0);
      QVERIFY2(differing(rest, mid) > 200 && differing(mid, hot) > 200, skin);
      const QPoint face(int(cardBox().left()) + 6, int(cardBox().center().y()));   // the tile's own fill, every frame
      QVERIFY2(rest.pixelColor(face).alpha() > 20 && mid.pixelColor(face).alpha() > 20 && hot.pixelColor(face).alpha() > 20, skin);
      QVERIFY2(glyphRows(1.0) > glyphRows(0.0), qPrintable(QStringLiteral("%1: %2 → %3 rows").arg(skin)
               .arg(glyphRows(0.0)).arg(glyphRows(1.0))));
      if (QString::fromLatin1(skin) == "feelstencil") {
        const QPoint under(int(cardBox().center().x()), int(cardBox().bottom()) + 8);
        const QColor drop = hot.pixelColor(under);
        QVERIFY2(drop.alpha() > 40 && qGray(drop.rgb()) < 40, qPrintable(drop.name(QColor::HexArgb)));
        QCOMPARE(rest.pixelColor(under).alpha(), 0);
      }
      toggle();
    }
  }
};

STENCIL_GUI_SUITE(MainWindowGuiTest)
#include "MainWindow.idleCardHover.gui.moc"
