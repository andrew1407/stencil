#include "doctest.h"
#include "decimal.hpp"
#include "formulaParser.hpp"
#include "lengthTokens.hpp"

#include <clocale>
#include <string>

using namespace stencil::core;


// Mirrors browser/tests/core/parse/formula.test.js.

TEST_CASE("validate: blank is the identity; a syntax error, an unknown name and a non-finite value are not") {
  const struct { const char* expr; bool valid; } rows[] = {
      {"", true}, {"  ", true}, {"x*2", true}, {"x+", false}, {"foo(x)", false}, {"1/0", false}};
  for (const auto& r : rows) CHECK_MESSAGE(FormulaParser::validate(r.expr, 'x') == r.valid, r.expr);
}

// One row per rule of the grammar and of apply's fallbacks. `how`: 'e' = evaluate and apply both
// give `want`; 'a' = apply alone (the identity fallbacks); 'x' = evaluate has no value.
TEST_CASE("evaluate and apply: precedence, associativity, substitution, and the identity fallbacks") {
  const struct { const char* expr; char var; double value; bool allow; char how; double want; } rows[] = {
      {"x*2", 'x', 5, true, 'e', 10},
      {"x*2", 'x', 5, false, 'a', 5},        // formulas off: the raw value
      {"", 'x', 5, true, 'a', 5},            // empty: identity
      {"x+", 'x', 5, true, 'a', 5},          // invalid: the original value
      {"2+3*4", 'x', 0, true, 'e', 14},
      {"(2+3)*4", 'x', 0, true, 'e', 20},
      {"2**3**2", 'x', 0, true, 'e', 512},   // right-associative: 2^(3^2)
      {"2*3**2", 'x', 0, true, 'e', 18},     // power binds tighter than multiply
      {"-2**2", 'x', 0, true, 'e', -4},      // -(2^2)
      {"2**-2", 'x', 0, true, 'e', 0.25},
      {"y/2+1", 'y', 10, true, 'e', 6},
      {"  1.5 *  x ", 'x', 4, true, 'e', 6},
      {"x + 9", 'x', 3, true, 'e', 12},      // the page-coordinate examples
      {"(y-7)*4", 'y', 10, true, 'e', 12},
      {"2*", 'x', 0, true, 'x', 0},
      {"(2+3", 'x', 0, true, 'x', 0},
      {"2)", 'x', 0, true, 'x', 0},
      {"y", 'x', 1, true, 'x', 1},           // the other axis's name
  };
  for (const auto& r : rows) {
    CAPTURE(r.expr);
    const auto v = FormulaParser::evaluate(r.expr, r.var, r.value);
    if (r.how == 'x') { CHECK_FALSE(v.has_value()); continue; }
    CHECK(FormulaParser::apply(r.expr, r.var, r.value, r.allow) == doctest::Approx(r.want));
    if (r.how == 'e') CHECK(v.value_or(r.want + 1) == doctest::Approx(r.want));
  }
}

// Security/robustness: untrusted input must never crash or hang the parser.
TEST_CASE("deeply nested parens are invalid (identity), not a stack overflow") {
  // Far past the recursion cap: this used to overflow the stack; now it's invalid.
  const std::string deep(200000, '(');
  CHECK_FALSE(FormulaParser::validate(deep, 'x'));
  CHECK_FALSE(FormulaParser::evaluate(deep, 'x', 1).has_value());
  // A balanced but very deeply nested expression is likewise rejected as invalid,
  // and apply() falls back to the identity value rather than misbehaving.
  const std::string balanced = std::string(5000, '(') + "x" + std::string(5000, ')');
  CHECK_FALSE(FormulaParser::validate(balanced, 'x'));
  CHECK(FormulaParser::apply(balanced, 'x', 42.0, true) == doctest::Approx(42.0));
  // A long unary-sign chain recurses through parseUnary — also capped.
  CHECK_FALSE(FormulaParser::validate(std::string(200000, '-') + "x", 'x'));
}

TEST_CASE("past the recursion cap is invalid within the length cap too") {
  const std::string over = std::string(300, '(') + "x" + std::string(300, ')');
  REQUIRE(over.size() <= FormulaParser::MAX_CHARS);
  CHECK_FALSE(FormulaParser::validate(over, 'x'));
  CHECK(FormulaParser::validate(std::string(100, '(') + "x" + std::string(100, ')'), 'x'));
}

TEST_CASE("a long flat expression stays linear and valid") {
  // No nesting -> handled by the iterative +/* loops, not recursion. 0+1+1… is 1 + 2n chars.
  std::string flat = "0";
  for (int i = 0; i < 499; ++i) flat += "+1";
  REQUIRE(flat.size() == 999);
  const auto v = FormulaParser::evaluate(flat, 'x', 0.0);
  REQUIRE(v.has_value());
  CHECK(*v == doctest::Approx(499.0));
}

TEST_CASE("an expression past MAX_CHARS is invalid (identity), however simple") {
  CHECK(FormulaParser::MAX_CHARS == 1000);  // LIMITS.formulaMaxChars in common/config/constants.json
  const std::string at = "x" + std::string(FormulaParser::MAX_CHARS - 1, ' ');
  CHECK(FormulaParser::validate(at, 'x'));
  CHECK_FALSE(FormulaParser::validate(at + " ", 'x'));
  CHECK(FormulaParser::apply(at + " ", 'x', 7.0, true) == doctest::Approx(7.0));
  CHECK(FormulaParser::validate(std::string(5000, ' '), 'x'));  // blank: identity, never parsed
}

TEST_CASE("numeric overflow yields invalid (identity), matching the finite contract") {
  CHECK_FALSE(FormulaParser::evaluate("9e999", 'x', 0).has_value());        // a literal of inf
  CHECK_FALSE(FormulaParser::evaluate("1e308*1e308", 'x', 0).has_value());  // -> +inf
  CHECK_FALSE(FormulaParser::evaluate("2**2**2**2**2", 'x', 0).has_value()); // 2^65536 -> inf
  CHECK(FormulaParser::apply("1e308*1e308", 'x', 7.0, true) == doctest::Approx(7.0));
}

// The wasm build has no exceptions: each of these once threw out of std::stod and aborted it.
TEST_CASE("formula: the inputs the browser reads differently parse as its parseFloat does") {
  CHECK_FALSE(FormulaParser::validate(".", 'x'));
  CHECK_FALSE(FormulaParser::validate("x*1e999", 'x'));
  CHECK(FormulaParser::evaluate("1e-400", 'x', 0).value_or(-1.0) == 0.0);  // underflow is 0
  CHECK(FormulaParser::evaluate("1.2.3", 'x', 0).value_or(0.0) == 1.2);   // the longest prefix
  CHECK_FALSE(FormulaParser::validate("1**(1/0)", 'x'));                  // Math.pow(1, inf) is NaN
  CHECK(FormulaParser::evaluate("0.5**(1/0)", 'x', 0).value_or(-1.0) == 0.0);
  CHECK(FormulaParser::evaluate("(0/0)**0", 'x', 0).value_or(-1.0) == 1.0);
  CHECK_FALSE(FormulaParser::validate("\xC2\xA0x", 'x'));  // U+00A0 is not whitespace here
  CHECK_FALSE(FormulaParser::validate("\xC2\xA0", 'x'));
  CHECK(FormulaParser::validate(" \t\v\f\r\n", 'x'));
}

TEST_CASE("formula: a host locale with a ',' point still reads '.'") {
  const std::string saved = std::setlocale(LC_NUMERIC, nullptr);
  if (std::setlocale(LC_NUMERIC, "de_DE.UTF-8") || std::setlocale(LC_NUMERIC, "de_DE")) {
    CHECK(FormulaParser::evaluate("x*1.5", 'x', 2.0).value_or(0.0) == doctest::Approx(3.0));
    CHECK(parseDecimal("2.25").value_or(0.0) == 2.25);
    CHECK(parseLengthToken("1.5cm")->value == doctest::Approx(1.5));
  }
  std::setlocale(LC_NUMERIC, saved.c_str());
  CHECK_FALSE(parseDecimal("1,5").has_value());
  CHECK_FALSE(parseDecimal("0x10").has_value());
  CHECK_FALSE(parseDecimal("inf").has_value());
  CHECK_FALSE(parseDecimal(".").has_value());
  std::size_t used = 0;
  CHECK(parseDecimalPrefix("12.5.7", &used).value_or(0.0) == 12.5);
  CHECK(used == 4);
}
