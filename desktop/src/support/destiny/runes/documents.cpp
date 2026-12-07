#include "tables.hpp"

namespace stencil::support::runes {

  namespace {
    Pieces tray() {
      return all({blade({3, 14}, {3, 20.5}, 2.4, 0.3, 0), bar({3, 20.5}, {21, 20.5}, 2.4), blade({21, 20.5}, {21, 14}, 2.4, 0, 0.3),
                  diamond(3, 20.5, 1.8), diamond(21, 20.5, 1.8)});
    }
    Pieces down(double x, double y0, double y1, double head = 6.5) {
      return all({bar({x, y0}, {x, y1 - head * 0.6}, 2.6), arrowHead({x, y1}, 90, head, head * 1.25)});
    }
    Pieces up(double x, double y0, double y1, double head = 6.5) {
      return all({bar({x, y0}, {x, y1 + head * 0.6}, 2.6), arrowHead({x, y1}, -90, head, head * 1.25)});
    }
    Rune lines(const QString& cls, const QVector<double>& ys, double x0 = 8, double x1 = 16) {
      Rune out;
      for (int i = 0; i < ys.size(); ++i) {
        const double end = i == ys.size() - 1 && ys.size() > 2 ? 13.5 : x1;
        out.push_back(part(blade({x0, ys[i]}, {end, ys[i]}, 1.7, 0.1, 0.3), cls));
      }
      return out;
    }
    Pieces board() { return frame(4, 4, 16, 18, 2.1, 2.5); }
    Part clip() { return part(plate(8, 1.6, 8, 4.6, 1.3), "ic-clip"); }
    Rune ruler() {
      QVector<Cut> ticks;
      const double at[] = {0.2, 0.35, 0.5, 0.65, 0.8};
      for (int i = 0; i < 5; ++i) {
        const double x = 8 + 13 * at[i], y = 3 + 13 * at[i], len = i % 2 ? 2.2 : 3.4;
        ticks.push_back({{x - 0.2, y + 0.2}, {x - 0.71 * len, y + 0.71 * len}});
      }
      return {part(poly({{2.5, 8.5}, {8.5, 2.5}, {21.5, 15.5}, {15.5, 21.5}}), {}, {}, ticks)};
    }
    Pieces rectHole(double x0, double y0, double x1, double y1) { return holes(poly({{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}})); }
  }  // namespace

  RuneTable documentRunes() {
    const Rune page422 = {part(page(4, 2, 20, 22))};
    RuneTable t;
    t["trash"] = {part(all({blade({2.5, 6}, {21.5, 6}, 2.3, 0.12, 0.12), poly({{9, 5}, {10, 2}, {14, 2}, {15, 5}})}), "ic-lid"),
                  part(poly({{4.8, 8.3}, {19.2, 8.3}, {17.4, 22}, {6.6, 22}}), {}, {}, {{{9.8, 11}, {10.3, 19}}, {{14.2, 11}, {13.7, 19}}})};
    t["project-delete"] = {part(all({blade({1.8, 11.4}, {8.2, 14.6}, 1.6, 0.15, 0), blade({8.2, 14.6}, {14.6, 11.4}, 1.6, 0, 0.15)})),
                           part(all({blade({1.8, 8.5}, {8.2, 11.7}, 1.6, 0.15, 0), blade({8.2, 11.7}, {14.6, 8.5}, 1.6, 0, 0.15)})),
                           part(all({diamond(8.2, 5.3, 6.7, 3.3), holeDiamond(8.2, 5.3, 4.1, 1.7)}), "ic-layer-top"),
                           part(all({blade({14.25, 14.84}, {22.23, 14.84}, 1.6, 0.12, 0.12),
                                     poly({{16.98, 14.4}, {17.4, 13.08}, {19.08, 13.08}, {19.5, 14.4}})}), "ic-lid"),
                           part(poly({{15.22, 15.85}, {21.26, 15.85}, {20.51, 21.88}, {15.97, 21.88}}))};
    t["download"] = {part(tray()), part(down(12, 2, 16.5), "ic-arrow")};
    t["upload"] = {part(tray()), part(up(12, 16, 2), "ic-arrow")};
    t["copy"] = {part(frame(2, 2, 13, 13, 2, 2.2), "ic-back"), part(frame(9, 9, 13, 13, 2, 2.2), "ic-front")};
    t["duplicate"] = {part(frame(2, 2, 13, 13, 2, 2.2), "ic-back"), part(frame(9, 9, 13, 13, 2, 2.2)),
                      part(blade({15.5, 12}, {15.5, 19}, 1.9, 0.3, 0.3), "ic-plus"), part(blade({12, 15.5}, {19, 15.5}, 1.9, 0.3, 0.3), "ic-plus")};
    t["clipboard"] = {part(board()), clip()};
    t["paste"] = {part(board()), clip(), part(down(12, 9, 18, 5), "ic-arrow")};
    t["save"] = {part(all({poly({{3, 3}, {16.5, 3}, {21, 7.5}, {21, 21}, {3, 21}}), rectHole(5.2, 10.5, 18.8, 18.8),
                           plate(7.5, 3.6, 7, 4.4, 0.8), plate(7.2, 12.6, 9.6, 6.2, 1)}))};
    t["file-text"] = page422 + lines("ic-textline", {13, 17});
    t["description"] = page422 + lines("ic-text", {12, 15.5, 19});
    t["file-down"] = page422 + Rune{part(down(12, 9.5, 19, 5), "ic-arrow")};
    t["file-up"] = page422 + Rune{part(up(12, 19.5, 10, 5), "ic-arrow")};
    t["folder"] = {part(all({poly({{2, 4.5}, {9, 4.5}, {11.2, 7.2}, {22, 7.2}, {22, 20}, {2, 20}}), rectHole(4.2, 9.6, 19.8, 17.8),
                             diamond(12, 13.7, 1.6)}))};
    t["layers"] = {part(all({blade({2, 16.5}, {12, 21.5}, 2.2, 0.15, 0), blade({12, 21.5}, {22, 16.5}, 2.2, 0, 0.15)}), "ic-layer-bot"),
                   part(all({blade({2, 12}, {12, 17}, 2.2, 0.15, 0), blade({12, 17}, {22, 12}, 2.2, 0, 0.15)}), "ic-layer-mid"),
                   part(all({diamond(12, 7, 10.5, 5.2), holeDiamond(12, 7, 6.4, 2.6)}), "ic-layer-top")};
    Rune keywords;
    for (const double y : {4.5, 12.0, 19.5}) keywords.push_back(part(all({diamond(4.5, y, 2), blade({8.5, y}, {21.5, y}, 1.9, 0, 0.3)}), "ic-row"));
    t["keywords"] = keywords;
    t["script"] = {part(board()), clip(), part(gear(16.6, 17.6, 3.6, 6), "ic-cog")};
    t["calendar"] = {part(all({frame(3, 4, 18, 18, 2, 2.5), bar({3, 10}, {21, 10}, 2), diamond(12, 15.5, 2)})),
                     part(all({blade({8, 1.2}, {8, 7}, 2.2, 0.3, 0), blade({16, 1.2}, {16, 7}, 2.2, 0.3, 0)}), "ic-rings")};
    t["image"] = {part(frame(2.5, 2.5, 19, 19, 2.1, 2.5)),
                  part(poly({{4.8, 19.2}, {11, 11.5}, {14, 15}, {16.5, 12}, {19.2, 15.6}, {19.2, 19.2}}), "ic-ridge"),
                  part(diamond(8.5, 8.2, 2.3), "ic-orb")};
    t["ruler"] = ruler();
    t["pin"] = {part(all({poly({{8, 2}, {16, 2}, {14.8, 6}, {16, 10.5}, {19.5, 15.5}, {4.5, 15.5}, {8, 10.5}, {9.2, 6}}),
                          blade({12, 15.5}, {12, 23}, 1.9, 0, 0.6)}), {}, {}, {{{12, 4}, {12, 13.5}}})};
    t["flag"] = {part(blade({4.5, 1.5}, {4.5, 23}, 2, 0.12, 0.1)),
                 part(poly({{5.5, 3}, {21, 4.5}, {16, 9}, {21, 13.5}, {5.5, 14.5}}), "ic-cloth")};
    return t;
  }

}  // namespace stencil::support::runes
