#include "tables.hpp"

#include <cmath>

namespace stencil::support::runes {

  namespace {
    constexpr double PI = 3.14159265358979323846;

    // A square elbow: each arm runs half its width past the joint, so the corner is sharp and clean.
    QPointF past(QPointF a, QPointF b, double w) {
      const double L = std::hypot(b.x() - a.x(), b.y() - a.y());
      return {b.x() + (b.x() - a.x()) / L * w / 2, b.y() + (b.y() - a.y()) / L * w / 2};
    }
    Part corner(QPointF a, QPointF b, QPointF c, const QString& cls) {
      return part(all({blade(a, past(a, b, 2.5), 2.5, 0.35, 0), blade(c, past(c, b, 2.5), 2.5, 0.35, 0)}), cls);
    }
    Pieces speech() {
      return all({poly({{3, 3}, {21, 3}, {21, 16.5}, {9, 16.5}, {3.5, 21.5}, {5, 16.5}, {3, 16.5}}),
                  holes(poly({{5.1, 5.1}, {18.9, 5.1}, {18.9, 14.4}, {5.1, 14.4}}))});
    }
    Rune speechDots(const QString& cls) {
      Rune out;
      for (const double x : {8.5, 12.0, 15.5}) out.push_back(part(diamond(x, 9.8, 1.6), cls));
      return out;
    }
    // A painter's board: an oval with a bite out of its lower right, where the thumb goes.
    Pieces paletteBoard() {
      QVector<QPointF> pts;
      for (int n = 0; n < 45; ++n) {
        const int d = n * 8;
        const double a = d * PI / 180, k = d >= 20 && d <= 76 ? 1 - 0.42 * std::sin((d - 20) / 56.0 * PI) : 1;
        pts.push_back({12 + 10.2 * std::cos(a) * k, 12.2 + 8.8 * std::sin(a) * k});
      }
      return polyOf(pts);
    }
    Part waves(const QString& cls, int sign) {
      return part(all({arc(12, 7.8, 6.4, 1.4, 90 + sign * 60, 90 + sign * 120, 0.4, 0.4),
                       arc(12, 7.8, 9.4, 1.4, 90 + sign * 55, 90 + sign * 125, 0.4, 0.4)}), cls);
    }
    Pieces sunRays() {
      Pieces out;
      for (int a = 0; a < 360; a += 45) {
        const double c = std::cos(a * PI / 180), s = std::sin(a * PI / 180), far = a % 90 ? 9.6 : 11.4;
        out += blade({12 + c * 6.2, 12 + s * 6.2}, {12 + c * far, 12 + s * far}, 2.4, 0, 0.6);
      }
      return out;
    }
    Part node(double x, double y, double r, double hole) { return part(all({diamond(x, y, r), holeDiamond(x, y, hole)}), "ic-node"); }
  }  // namespace

  RuneTable chromeRunes() {
    const Rune refresh = {part(arcArrow(12, 12, 8.4, 2.6, 195, 335, 5.5, 7)), part(arcArrow(12, 12, 8.4, 2.6, 15, 155, 5.5, 7))};
    const Pieces chevronBracket = vee({8, 6.5}, {3, 12}, {8, 17.5}, 2.5);
    RuneTable t;
    t["moon"] = {part(all({arc(12, 12, 7.2, 5.4, -15, 255, 0.45, 0.45), star(18, 5.5, 3.2, 0.9)}))};
    t["sun"] = {part(all({ring(12, 12, 3.6, 2.4), diamond(12, 12, 1.2), sunRays()}))};
    t["maximize"] = {corner({3, 8.5}, {3, 3}, {8.5, 3}, "ic-corner-tl"), corner({15.5, 3}, {21, 3}, {21, 8.5}, "ic-corner-tr"),
                     corner({21, 15.5}, {21, 21}, {15.5, 21}, "ic-corner-br"), corner({8.5, 21}, {3, 21}, {3, 15.5}, "ic-corner-bl")};
    t["minimize"] = {corner({2.5, 8}, {8, 8}, {8, 2.5}, "ic-corner-tl"), corner({16, 2.5}, {16, 8}, {21.5, 8}, "ic-corner-tr"),
                     corner({21.5, 16}, {16, 16}, {16, 21.5}, "ic-corner-br"), corner({8, 21.5}, {8, 16}, {2.5, 16}, "ic-corner-bl")};
    t["fit"] = {part(frame(2, 3, 20, 18, 2, 2.5)), part(plate(7, 8.5, 10, 7, 1.6), "ic-inner", diamond(12, 12, 1.6))};
    t["link"] = {part(stadium({12.2, 11.8}, {17.8, 6.2}, 3.6, 2.2), "ic-link-a"), part(stadium({6.2, 17.8}, {11.8, 12.2}, 3.6, 2.2), "ic-link-b")};
    t["incognito"] = {part(all({blade({1, 12}, {23, 12}, 2, 0.12, 0.12), poly({{5, 11.2}, {7.2, 4.8}, {16.8, 4.8}, {19, 11.2}})}), "ic-brim"),
                      part(all({ring(6.5, 16.2, 2.6, 1.8), ring(17.5, 16.2, 2.6, 1.8), arc(12, 16.8, 2.8, 1.5, 200, 340)}), "ic-glasses")};
    t["lock"] = {part(all({arc(12, 8.2, 4.6, 2.3, 180, 360), bar({7.4, 8.2}, {7.4, 11.5}, 2.3), bar({16.6, 8.2}, {16.6, 11.5}, 2.3)}), "ic-shackle"),
                 part(all({plate(3.5, 11, 17, 11.5, 2.2), holeDiamond(12, 15.4, 1.7),
                           holes(poly({{11.3, 16.5}, {12.7, 16.5}, {13.1, 19.6}, {10.9, 19.6}}))}))};
    t["gear"] = {part(all({gear(12, 12, 7, 8), diamond(12, 12, 1.4)}))};
    Rune palette = {part(all({paletteBoard(), holes(disc(13.4, 15.6, 1.7))}))};
    for (const QPointF& at : {QPointF(5.6, 11.6), QPointF(8.4, 7.4), QPointF(12.6, 6.9), QPointF(17.0, 8.3)})
      palette.push_back(part({}, "ic-dot", disc(at.x(), at.y(), 1.9)));
    t["palette"] = palette;
    t["help"] = {part(ring(12, 12, 9.4, 2)), part(all({arc(12, 9.4, 3.2, 2.3, 190, 400, 0.15, 0), blade({13.8, 12}, {12, 14.6}, 2.2, 0, 0.1),
                                                     diamond(12, 17.6, 1.5)}), "ic-mark")};
    t["info"] = {part(ring(12, 12, 9.4, 2)), part(all({diamond(12, 7.4, 1.6), blade({12, 10.2}, {12, 18}, 2.5, 0, 0.25)}), "ic-mark")};
    t["refresh"] = refresh;
    t["refresh-cw"] = refresh;
    t["function"] = {part(all({arc(18.5, 7.2, 4.3, 2.3, 270, 180, 0.4, 0), bar({14.2, 7.2}, {14.2, 16.8}, 2.3),
                               arc(9.9, 16.8, 4.3, 2.3, 0, 90, 0, 0.45)}), "ic-curve"),
                     part(blade({7, 11}, {18, 11}, 2.1, 0.25, 0.25), "ic-bar")};
    t["message"] = {part(speech(), "ic-outline")};
    t["sparkle"] = Rune{part(speech())} + speechDots("ic-dot");
    t["chat-settings"] = Rune{part(speech())} + speechDots(QString()).mid(0, 2) + Rune{part(gear(17, 18, 3.6, 6), "ic-cog")};
    t["eye"] = {part(lens({1, 12}, {23, 12}, 8, 2)), part(diamond(12, 12, 1.6, 3.6), "ic-pupil")};
    t["external"] = {part(all({blade({10.5, 6}, {3, 6}, 2.2, 0.2, 0), bar({3, 6}, {3, 21}, 2.2), bar({3, 21}, {18, 21}, 2.2),
                               blade({18, 21}, {18, 13.5}, 2.2, 0, 0.2), diamond(3, 6, 1.6), diamond(3, 21, 1.6), diamond(18, 21, 1.6)})),
                     part(all({bar({10, 14}, {17.5, 6.5}, 2.4), arrowHead({21.5, 2.5}, -45, 7, 7.5)}), "ic-arrow")};
    t["share"] = {part(all({bar({8.6, 13.5}, {15.4, 17.5}, 1.8), bar({15.4, 6.5}, {8.6, 10.5}, 1.8)})),
                  node(18, 5, 3.4, 1.2), node(6, 12, 3.4, 1.2), node(18, 19, 3.4, 1.2)};
    t["monitor"] = {part(frame(2, 3, 20, 14, 2, 2.2), "ic-screen"),
                    part(all({poly({{10, 17}, {14, 17}, {15, 20}, {9, 20}}), blade({6.5, 21.2}, {17.5, 21.2}, 1.8, 0.3, 0.3)}))};
    t["top-menu"] = {part(all({frame(2, 2, 20, 20, 2, 2.5), bar({3, 9}, {21, 9}, 2)})), part(diamond(7.5, 5.6, 1.5), "ic-menu-key"),
                     part(diamond(12, 5.6, 1.5), "ic-menu-key"), part(diamond(16.5, 5.6, 1.5), "ic-menu-key")};
    t["server"] = {part(frame(2, 2, 20, 8, 2, 2)), part(frame(2, 14, 20, 8, 2, 2)), part(diamond(6.2, 6, 1.5), "ic-led"),
                   part(diamond(6.2, 18, 1.5), "ic-led")};
    t["peers"] = {node(5.6, 5.6, 4.2, 1.7), node(18.4, 18.4, 4.2, 1.7), part(arcArrow(12, 12, 9, 2, 250, 335, 4.5, 5.5), "ic-arrow"),
                  part(arcArrow(12, 12, 9, 2, 70, 155, 4.5, 5.5), "ic-arrow")};
    t["cloud"] = {part(all({disc(7.8, 15, 4.8), disc(12.8, 10.6, 6.2), disc(18, 15, 4.4), plate(7.8, 13, 10.2, 6.8, 0.5)}))};
    t["globe"] = {part(all({ring(12, 12, 9.6, 2), blade({3, 12}, {21, 12}, 1.7, 0.1, 0.1)})), part(lens({12, 2.4}, {12, 21.6}, 4.6, 1.8), "ic-meridian")};
    t["lightbulb"] = {part(all({disc(12, 9, 6.8), poly({{8, 12.5}, {16, 12.5}, {15, 17}, {9, 17}})}), "ic-bulb", star(12, 9, 3.4, 0.9)),
                      part(all({blade({8.8, 18.9}, {15.2, 18.9}, 1.8, 0.15, 0.15), blade({10, 21.9}, {14, 21.9}, 1.8, 0.2, 0.2)}))};
    t["alert"] = {part(all({poly({{12, 1.8}, {22.8, 21}, {1.2, 21}}), holes(poly({{12, 6.4}, {19.2, 19}, {4.8, 19}})),
                            blade({12, 9}, {12, 14.8}, 2.3, 0, 0.4), diamond(12, 17, 1.3)}))};
    t["send"] = {part(poly({{22, 2}, {15, 22}, {11.5, 12.5}, {2, 9}}), {}, {}, {{{21.5, 2.5}, {11.5, 12.5}}})};
    t["mic"] = {part(all({stadium({12, 5.2}, {12, 9.8}, 3.2), arc(12, 10.2, 5.6, 1.6, 0, 180, 0.15, 0.15), bar({12, 16}, {12, 20.5}, 1.8),
                          blade({8.2, 21.2}, {15.8, 21.2}, 1.8, 0.2, 0.2)}), "ic-body", {}, {{{10.8, 6}, {13.2, 6}}, {{10.8, 8.4}, {13.2, 8.4}}}),
                waves("ic-wave-l", 1), waves("ic-wave-r", -1)};
    t["terminal"] = {part(frame(1.5, 2.5, 21, 19, 2, 2.5)), part(vee({6, 8}, {10, 12}, {6, 16}, 2.3), "ic-prompt"),
                     part(blade({12.5, 17}, {18.5, 17}, 2, 0.1, 0.3))};
    t["code"] = Rune{part(chevronBracket, "ic-br-l")} + mirror({part(chevronBracket, "ic-br-r")}) +
                Rune{part(blade({14.5, 3.5}, {9.5, 20.5}, 2.3, 0.25, 0.25), "ic-slash")};
    return t;
  }

}  // namespace stencil::support::runes
