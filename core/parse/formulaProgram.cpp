#include "formulaProgram.hpp"
#include "decimal.hpp"
#include "formulaParser.hpp"
#include "text.hpp"
#include <cmath>
#include <limits>

namespace stencil::core {

  namespace {

    using Op = FormulaProgram::Op;

    bool isNameStart(char c) { return isAsciiAlpha(c) || c == '_'; }
    bool isNamePart(char c) { return isNameStart(c) || isAsciiDigit(c); }

    // Math.pow, which differs from std::pow on a NaN exponent and on (±1) ** ±Infinity.
    double jsPow(double base, double exp) {
      if (std::isnan(exp) || (std::fabs(base) == 1.0 && std::isinf(exp)))
        return std::numeric_limits<double>::quiet_NaN();
      return std::pow(base, exp);
    }

    // Emits postfix steps; on a syntax error `ok` clears and the parse unwinds.
    class Compiler {
     public:
      Compiler(const std::string& src, FormulaProgram& out) : src(src), out(out) {}

      bool run() {
        parseExpr();
        skipSpaces();
        return ok && pos == src.size();
      }

     private:
      const std::string& src;
      FormulaProgram& out;
      std::size_t pos = 0;
      bool ok = true;
      int depth = 0;

      // Recursion cap: untrusted '(' runs must not overflow the stack; past it the parse is
      // invalid (-> identity). Identical to formulaEngine.js MAX_DEPTH so wasm and JS agree.
      static constexpr int MAX_DEPTH = 256;

      // Decrements on unwind, so sibling subexpressions don't accumulate depth.
      struct DepthGuard {
        int& d;
        bool ok;
        explicit DepthGuard(int& depth) : d(depth), ok(++depth <= MAX_DEPTH) {}
        ~DepthGuard() { --d; }
      };

      void emit(Op op, double num = 0.0, std::uint32_t name = 0) {
        out.steps.push_back({op, num, name});
      }

      void skipSpaces() {
        while (pos < src.size() && isAsciiSpace(src[pos])) ++pos;
      }

      char peek() {
        skipSpaces();
        return pos < src.size() ? src[pos] : '\0';
      }

      bool match(char a, char b) {  // two-char operator like **
        skipSpaces();
        if (pos + 1 < src.size() && src[pos] == a && src[pos + 1] == b) {
          pos += 2;
          return true;
        }
        return false;
      }

      bool match(char a) {
        skipSpaces();
        if (pos < src.size() && src[pos] == a) {
          ++pos;
          return true;
        }
        return false;
      }

      void parseExpr() {
        DepthGuard g(depth);
        if (!g.ok) { ok = false; return; }
        parseTerm();
        while (ok) {
          if (match('+')) { parseTerm(); emit(Op::ADD); }
          else if (match('-')) { parseTerm(); emit(Op::SUB); }
          else break;
        }
      }

      void parseTerm() {
        // parsePower has already consumed any '**', so '*' here is never half of one.
        parseUnary();
        while (ok) {
          if (match('*')) { parseUnary(); emit(Op::MUL); }
          else if (match('/')) { parseUnary(); emit(Op::DIV); }
          else break;
        }
      }

      void parseUnary() {
        DepthGuard g(depth);
        if (!g.ok) { ok = false; return; }
        skipSpaces();
        if (match('+')) return parseUnary();
        if (match('-')) { parseUnary(); emit(Op::NEG); return; }
        parsePower();
      }

      void parsePower() {
        parsePrimary();
        if (match('*', '*')) {  // right-associative: 2 ** 3 ** 2
          parseUnary();
          emit(Op::POW);
        }
      }

      void parsePrimary() {
        if (match('(')) {
          parseExpr();
          if (!match(')')) ok = false;
          return;
        }
        const char c = peek();
        if (isAsciiDigit(c) || c == '.') return parseNumber();
        if (isNameStart(c)) return parseIdentifier();
        ok = false;
      }

      void parseNumber() {
        skipSpaces();
        const std::size_t start = pos;
        while (pos < src.size() && (isAsciiDigit(src[pos]) || src[pos] == '.')) ++pos;
        // optional exponent: e / E [+/-] digits
        if (pos < src.size() && (src[pos] == 'e' || src[pos] == 'E')) {
          std::size_t save = pos;
          ++pos;
          if (pos < src.size() && (src[pos] == '+' || src[pos] == '-')) ++pos;
          if (pos < src.size() && isAsciiDigit(src[pos])) {
            while (pos < src.size() && isAsciiDigit(src[pos])) ++pos;
          } else {
            pos = save;  // not an exponent after all
          }
        }
        // parseFloat's reading: the longest numeric prefix ("1.2.3" is 1.2), and no infinity.
        const auto v = parseDecimalPrefix(std::string_view(src).substr(start, pos - start));
        if (!v || !std::isfinite(*v)) { ok = false; return; }
        emit(Op::NUM, *v);
      }

      // Longest run wins: `PAGE_WIDTHS` is one unknown name, not a constant plus junk.
      void parseIdentifier() {
        skipSpaces();
        const std::size_t start = pos;
        while (pos < src.size() && isNamePart(src[pos])) ++pos;
        emit(Op::NAME, 0.0, static_cast<std::uint32_t>(out.names.size()));
        out.names.push_back(src.substr(start, pos - start));
      }
    };

  }  // namespace

  FormulaProgram FormulaProgram::compile(const std::string& expr) {
    FormulaProgram p;
    if (expr.size() > FormulaParser::MAX_CHARS) return p;
    p.ok = Compiler(expr, p).run();
    if (!p.ok) p.steps.clear();
    return p;
  }

  std::optional<double> FormulaProgram::run(char varName, double varValue,
                                            const FormulaContext& ctx,
                                            std::vector<double>& stack) const {
    if (!ok) return std::nullopt;
    stack.clear();
    for (const Step& s : steps) {
      if (s.op == Op::NUM) { stack.push_back(s.num); continue; }
      if (s.op == Op::NAME) {
        double v = 0.0;
        if (!formulaConstant(ctx, names[s.name], varName, varValue, v)) return std::nullopt;
        stack.push_back(v);
        continue;
      }
      if (s.op == Op::NEG) { stack.back() = -stack.back(); continue; }
      const double b = stack.back();
      stack.pop_back();
      double& a = stack.back();
      if (s.op == Op::ADD) a = a + b;
      else if (s.op == Op::SUB) a = a - b;
      else if (s.op == Op::MUL) a = a * b;
      else if (s.op == Op::DIV) a = a / b;
      else a = jsPow(a, b);
    }
    if (stack.size() != 1 || !std::isfinite(stack.back())) return std::nullopt;
    return stack.back();
  }

}  // namespace stencil::core
