#include "args.hpp"

#include "diagnostics.hpp"
#include "values.hpp"
#include "text.hpp"

#include <array>
#include <cmath>
#include <initializer_list>
#include <string_view>
#include <utility>

namespace stencil::core::script {

  namespace {

    constexpr std::array<std::string_view, 5> CROP_KEYS = {"x1", "x2", "y1", "y2", "aspect"};
    constexpr int ASPECT_SLOT = 4;

    bool isCropKey(const std::string& w, int& slot) {
      const std::string k = toLowerAscii(w);
      for (std::size_t i = 0; i < CROP_KEYS.size(); ++i)
        if (k == CROP_KEYS[i]) { slot = static_cast<int>(i); return true; }
      return false;
    }

    // "-10%" flips to the far edge; an inset is the same distance from either side.
    std::string mirror(const std::string& tok) {
      if (!tok.empty() && tok[0] == '-') return tok.substr(1);
      return "-" + tok;
    }

    // The CROP_ASPECT form resolveCropRect applies: two whole numbers above zero, "W:H".
    bool isAspectRatio(std::string_view s) {
      const std::size_t colon = s.find(':');
      if (colon == std::string_view::npos) return false;
      for (std::string_view side : {s.substr(0, colon), s.substr(colon + 1)}) {
        bool positive = false;
        for (char ch : side) {
          if (ch < '0' || ch > '9') return false;
          positive = positive || ch != '0';
        }
        if (!positive) return false;
      }
      return true;
    }

    // What the two turns say when their arguments do not read.
    struct TurnWords {
      const char* usage;
      const char* range;
      const char* shape;
    };

    constexpr TurnWords TILT_WORDS = {
        "@tilt needs degrees, e.g. '@tilt 7.5' or '@tilt -30 at (120, 80)'",
        "a tilt is at most 360 degrees either way",
        "@tilt takes degrees and an optional 'at (x, y)'"};
    constexpr TurnWords ROTATE_LINE_WORDS = {
        "@rotate-line needs a line and degrees, e.g. '@rotate-line 1 30' or '@rotate-line -1 90 at (120, 80)'",
        "a line turns at most 360 degrees either way",
        "@rotate-line takes a line, degrees and an optional 'at (x, y)'"};
    constexpr double MAX_LINE_NUMBER = 1000000.0;  // so every host may hold it in an int

    // The `<degrees> [at (x,y)]` tail @tilt and @rotate-line share -> toks{x, y}, nums + degrees.
    bool readTurn(const Stmt& st, ArgCursor& c, const EvalState& state, const TurnWords& say, Op& op,
                  std::vector<Diagnostic>& diags) {
      if (c.atEnd() || c.peek().kind != TokenKind::NUMBER) {
        diags.push_back(makeDiag(Severity::ERROR, "E_ARG_COUNT", argErrorToken(st), say.usage));
        return false;
      }
      const double degrees = numberValue(c.peek().text);
      if (!(degrees >= -360.0 && degrees <= 360.0)) {
        diags.push_back(makeDiag(Severity::ERROR, "E_BAD_TOKEN", c.peek(), say.range));
        return false;
      }
      ++c.i;
      std::vector<std::string> pivot;
      if (!c.atEnd()) {
        const Token at = c.peek();
        if (at.kind != TokenKind::IDENT || toLowerAscii(at.text) != "at") {
          diags.push_back(makeDiag(Severity::ERROR, "E_BAD_TOKEN", at, say.shape));
          return false;
        }
        ++c.i;
        if (!readPointList(c, state.unit, pivot, diags)) return false;
        if (pivot.size() != 2) {
          diags.push_back(makeDiag(Severity::ERROR, "E_BAD_TOKEN", at,
                                   "'at' takes exactly one point (x, y)"));
          return false;
        }
      }
      op.toks = std::move(pivot);
      op.nums.push_back(degrees);
      return true;
    }

  }  // namespace

  bool argsCrop(const Stmt& st, const EvalState& state, Op& op, std::vector<Diagnostic>& diags) {
    ArgCursor c{&st.args, 0};
    std::string edges[4];  // x1, x2, y1, y2
    std::string aspect;
    bool sawKey = false, sawPositional = false;
    std::vector<std::string> positional;

    while (!c.atEnd()) {
      skipPunct(c, ",");
      if (c.atEnd()) break;
      const Token& t = c.peek();
      int slot = 0;
      if (t.kind == TokenKind::IDENT && isCropKey(t.text, slot)) {
        sawKey = true;
        ++c.i;
        skipPunct(c, "=");
        if (slot == ASPECT_SLOT) {  // aspect takes a raw "W:H" word, not a length
          if (c.atEnd()) {
            diags.push_back(makeDiag(Severity::ERROR, "E_BAD_TOKEN", t, "'aspect' needs a W:H ratio"));
            return false;
          }
          const Token& value = c.peek();
          aspect = unquoteWord(value.text);
          ++c.i;
          // The lexer splits "3:2" on the ':'; re-join the far side.
          if (!c.atEnd() && isPunct(c.peek(), ":")) {
            ++c.i;
            if (!c.atEnd()) { aspect += ":" + c.peek().text; ++c.i; }
          }
          if (!isAspectRatio(aspect)) {
            diags.push_back(makeDiag(Severity::ERROR, "E_BAD_TOKEN", value,
                                     "'aspect' needs a W:H ratio of two whole numbers above 0"));
            return false;
          }
          continue;
        }
        std::string tok;
        if (!readLength(c, state.unit, tok)) {
          diags.push_back(makeDiag(Severity::ERROR, "E_BAD_TOKEN",
                                   c.atEnd() ? t : c.peek(),
                                   "'" + toLowerAscii(t.text) + "' needs a length"));
          return false;
        }
        edges[slot] = tok;
        continue;
      }
      if (t.kind == TokenKind::NUMBER) {
        sawPositional = true;
        std::string tok;
        readLength(c, state.unit, tok);
        positional.push_back(tok);
        continue;
      }
      if (t.kind == TokenKind::IDENT && toLowerAscii(t.text) == "landscape") {
        op.nums.assign(1, 1.0);
        ++c.i;
        continue;
      }
      if (isMalformedNumber(t)) {
        diags.push_back(makeDiag(Severity::ERROR, "E_BAD_TOKEN", t, malformedNumberMessage(t)));
        return false;
      }
      diags.push_back(makeDiag(Severity::ERROR, "E_CROP_UNKNOWN_KEY", t,
                               "'" + t.text + "' is not a crop key (x1, x2, y1, y2, aspect)"));
      return false;
    }

    if (sawKey && sawPositional) {
      diags.push_back(makeDiag(Severity::ERROR, "E_CROP_MIXED_FORM", argErrorToken(st),
                               "@crop takes either key=value pairs or bare insets, not both"));
      return false;
    }
    if (sawPositional) {
      if (positional.size() == 1) {
        edges[0] = positional[0];
        edges[1] = mirror(positional[0]);
        edges[2] = positional[0];
        edges[3] = mirror(positional[0]);
      } else if (positional.size() == 2) {
        edges[0] = positional[0];
        edges[1] = mirror(positional[0]);
        edges[2] = positional[1];
        edges[3] = mirror(positional[1]);
      } else if (positional.size() == 4) {
        edges[0] = positional[0];
        edges[2] = positional[1];
        edges[1] = positional[2];
        edges[3] = positional[3];
      } else {
        diags.push_back(makeDiag(Severity::ERROR, "E_CROP_ARITY", argErrorToken(st),
                                 "@crop takes 1, 2 or 4 insets, got " +
                                     std::to_string(positional.size())));
        return false;
      }
    }
    if (!sawKey && !sawPositional) {
      diags.push_back(makeDiag(Severity::ERROR, "E_ARG_COUNT", argErrorToken(st),
                               "@crop needs an argument"));
      return false;
    }

    op.strs.assign(1, aspect);
    op.toks.assign(edges, edges + 4);
    if (op.nums.empty()) op.nums.assign(1, 0.0);
    return true;
  }

  bool argsTilt(const Stmt& st, const EvalState& state, Op& op, std::vector<Diagnostic>& diags) {
    ArgCursor c{&st.args, 0};
    return readTurn(st, c, state, TILT_WORDS, op, diags);
  }

  bool argsRotateLine(const Stmt& st, const EvalState& state, Op& op, std::vector<Diagnostic>& diags) {
    if (st.args.empty() || st.args[0].kind != TokenKind::NUMBER) {
      diags.push_back(makeDiag(Severity::ERROR, "E_ARG_COUNT", argErrorToken(st), ROTATE_LINE_WORDS.usage));
      return false;
    }
    const double n = numberValue(st.args[0].text);
    if (!(std::fabs(n) >= 1.0 && std::fabs(n) <= MAX_LINE_NUMBER) || n != std::floor(n)) {
      diags.push_back(makeDiag(Severity::ERROR, "E_BAD_TOKEN", st.args[0],
                               "a line is a whole number: 1 is the first, -1 the last"));
      return false;
    }
    op.nums.assign(1, n);
    ArgCursor c{&st.args, 1};
    return readTurn(st, c, state, ROTATE_LINE_WORDS, op, diags);
  }

}  // namespace stencil::core::script
