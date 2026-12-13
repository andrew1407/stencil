#include "args.hpp"

#include "diagnostics.hpp"
#include "values.hpp"
#include "models.hpp"
#include "text.hpp"

#include <algorithm>
#include <array>

namespace stencil::core::script {

  namespace {
    // The word forms of @filter; anything else is a colour, i.e. the custom tint.
    constexpr std::array<std::string_view, 5> FILTER_WORDS = {"bw", "sepia", "invert",
                                                              "contour", "none"};

    // The list's own spelling of `word`, matched case-insensitively; "" when none matches.
    template <std::size_t N>
    std::string canonicalWord(const std::array<std::string_view, N>& words, std::string_view word) {
      const auto hit = std::find_if(words.begin(), words.end(),
                                    [&](std::string_view c) { return equalsIgnoreAsciiCase(c, word); });
      return hit == words.end() ? std::string() : std::string(*hit);
    }

    // A PAGE_FIT spelling as a script writes it: kebab case, "placeLandscape" -> "place-landscape".
    std::string kebabOf(std::string_view camel) {
      std::string out;
      for (const char c : camel) {
        if (c >= 'A' && c <= 'Z') out.push_back('-');
        out.push_back(toLowerAsciiChar(c));
      }
      return out;
    }

    // Whether `word` is kebabOf(camel), any case — compared in place, nothing allocated.
    bool isKebabOf(std::string_view camel, std::string_view word) {
      std::size_t j = 0;
      for (const char c : camel) {
        if (c >= 'A' && c <= 'Z' && (j == word.size() || word[j++] != '-')) return false;
        if (j == word.size() || toLowerAsciiChar(word[j++]) != toLowerAsciiChar(c)) return false;
      }
      return j == word.size();
    }

    // The PAGE_FIT spelling of a script's kebab word ("bottom-center" -> "bottomCenter"), any
    // case; the camel form is no match (stc-contract §3). On none, "" after an E_UNKNOWN_FIT —
    // "'placeLandscape' is not a page fit — write 'place-landscape'" for the camel form.
    template <std::size_t N>
    std::string fitWord(const std::array<std::string_view, N>& words, const Token& tok,
                        std::string_view what, std::vector<Diagnostic>& diags) {
      const auto hit = std::find_if(words.begin(), words.end(),
                                    [&](std::string_view c) { return isKebabOf(c, tok.text); });
      if (hit != words.end()) return std::string(*hit);
      std::string msg = "'" + tok.text + "' is not a page " + std::string(what);
      const std::string camel = canonicalWord(words, tok.text);
      if (!camel.empty() && camel != kebabOf(camel)) msg += " — write '" + kebabOf(camel) + "'";
      diags.push_back(makeDiag(Severity::ERROR, "E_UNKNOWN_FIT", tok, msg));
      return {};
    }

    // The args a page fit or anchor is spelled in: every one but the punctuation.
    std::vector<const Token*> fitArgs(const Stmt& st) {
      std::vector<const Token*> words;
      for (const Token& t : st.args)
        if (t.kind != TokenKind::PUNCT) words.push_back(&t);
      return words;
    }
  }  // namespace

  SourceKind classifySource(const std::string& spec) {
    if (spec.empty()) return SourceKind::PROJECT;
    const std::string low = toLowerAscii(spec);
    if (low.rfind("http://", 0) == 0 || low.rfind("https://", 0) == 0) return SourceKind::URL;
    if (spec.find('*') != std::string::npos || spec.find('?') != std::string::npos ||
        spec.find('[') != std::string::npos)
      return SourceKind::GLOB;
    if (spec.back() == '/') return SourceKind::DIR;
    return SourceKind::FILE;
  }

  bool argsFilter(const Stmt& st, Op& op, std::vector<Diagnostic>& diags) {
    const std::string word = joinWords(st.args);
    if (word.empty()) {
      diags.push_back(makeDiag(Severity::ERROR, "E_ARG_COUNT", argErrorToken(st),
                               "@filter needs a mode (bw, sepia, invert, contour, none) or a colour"));
      return false;
    }
    const std::string low = toLowerAscii(word);
    if (contains(FILTER_WORDS, low)) {
      op.strs = {low, ""};
      return true;
    }
    if (isColorToken(st.args[0]) && st.args.size() == 1) {
      op.strs = {"custom", word};
      return true;
    }
    diags.push_back(makeDiag(Severity::ERROR, "E_UNKNOWN_FILTER", argErrorToken(st),
                             "'" + word + "' is not a filter mode or a colour"));
    return false;
  }

  bool argsShape(const Stmt& st, const EvalState& state, bool locked, Op& op,
                 std::vector<Diagnostic>& diags) {
    ArgCursor c{&st.args, 0};
    std::vector<std::string> pts;
    if (!readPointList(c, state.unit, pts, diags)) return false;
    const std::size_t count = pts.size() / 2;
    if (count < 2) {
      diags.push_back(makeDiag(Severity::ERROR, "E_LINE_NEEDS_POINTS", argErrorToken(st),
                               std::string(locked ? "@rect" : "@line") +
                                   " needs at least two points"));
      return false;
    }
    op.strs = {state.style.color, state.style.style, state.style.fillColor,
               state.style.pointColor};
    op.toks = std::move(pts);
    op.nums = {state.style.thickness, state.style.pointSize, locked ? 1.0 : 0.0};
    return true;
  }

  bool argsLayout(const Stmt& st, Op& op, std::vector<Diagnostic>& diags) {
    std::vector<Token> words;
    std::string mode = "combine";
    for (const Token& t : st.args) {
      if (t.kind == TokenKind::PUNCT) continue;
      const std::string low = toLowerAscii(t.text);
      if (low == "combine" || low == "replace") { mode = low; continue; }
      words.push_back(t);
    }
    const std::string src = joinWords(words);
    if (src.empty()) {
      diags.push_back(makeDiag(Severity::ERROR, "E_ARG_COUNT", argErrorToken(st),
                               "@layout needs a path or URL"));
      return false;
    }
    op.strs = {src, mode};
    op.nums = {static_cast<double>(classifySource(src))};
    return true;
  }

  bool argsFit(const Stmt& st, Op& op, std::vector<Diagnostic>& diags) {
    const std::string name = "@" + st.directive;
    const auto words = fitArgs(st);
    if (words.empty()) {
      diags.push_back(makeDiag(Severity::ERROR, "E_ARG_COUNT", argErrorToken(st),
                               name + " needs a mode (crop, fit-portrait, fit-landscape, place-portrait, place-landscape)"));
      return false;
    }
    if (words.size() > 2) {
      diags.push_back(makeDiag(Severity::ERROR, "E_BAD_TOKEN", *words[2],
                               name + " takes a mode and an optional anchor"));
      return false;
    }
    std::string fit = fitWord(PAGE_FIT_MODES, *words[0], "fit", diags);
    if (fit.empty()) return false;
    std::string anchor = words.size() == 2 ? fitWord(PAGE_FIT_ANCHORS, *words[1], "anchor", diags) : std::string();
    if (words.size() == 2 && anchor.empty()) return false;
    op.strs = {std::move(fit), std::move(anchor)};
    return true;
  }

  bool argsPageAnchor(const Stmt& st, Op& op, std::vector<Diagnostic>& diags) {
    const auto words = fitArgs(st);
    if (words.empty()) {
      diags.push_back(makeDiag(Severity::ERROR, "E_ARG_COUNT", argErrorToken(st),
                               "@page-anchor needs an anchor (center, top-left … bottom-right)"));
      return false;
    }
    if (words.size() > 1) {
      diags.push_back(makeDiag(Severity::ERROR, "E_BAD_TOKEN", *words[1],
                               "@page-anchor takes one anchor"));
      return false;
    }
    std::string anchor = fitWord(PAGE_FIT_ANCHORS, *words[0], "anchor", diags);
    if (anchor.empty()) return false;
    op.strs = {std::string(), std::move(anchor)};
    return true;
  }

  bool argsSetting(const Stmt& st, Op& op, std::vector<Diagnostic>& diags) {
    if (st.kind == Directive::SAVE) return argsSave(st, op, diags);
    return st.kind == Directive::PAGE_ANCHOR ? argsPageAnchor(st, op, diags) : argsFit(st, op, diags);
  }

  bool argsSave(const Stmt& st, Op& op, std::vector<Diagnostic>& diags) {
    (void)diags;
    op.strs.assign(1, joinWords(st.args));
    return true;
  }

  bool argsFrame(const Stmt& st, Op& op, std::vector<Diagnostic>& diags) {
    if (st.args.empty() || st.args[0].kind != TokenKind::NUMBER) {
      diags.push_back(makeDiag(Severity::ERROR, "E_ARG_COUNT", argErrorToken(st),
                               "@frame needs a frame index"));
      return false;
    }
    const int n = parseIntClamped(st.args[0].text);
    if (n < 0) {
      diags.push_back(makeDiag(Severity::ERROR, "E_BAD_TOKEN", st.args[0],
                               "a frame index cannot be negative"));
      return false;
    }
    op.nums.assign(1, static_cast<double>(n));
    return true;
  }

}  // namespace stencil::core::script
