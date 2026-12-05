#include "formulaParser.hpp"
#include "formulaContext.hpp"
#include "formulaProgram.hpp"

#include <vector>

namespace stencil::core {

  std::optional<double> FormulaParser::evaluate(const std::string& expr, char varName,
                                                double varValue,
                                                const FormulaContext& ctx) {
    std::vector<double> stack;
    return FormulaProgram::compile(expr).run(varName, varValue, ctx, stack);
  }

  std::optional<double> FormulaParser::evaluate(const std::string& expr,
                                                char varName,
                                                double varValue) {
    return evaluate(expr, varName, varValue, FormulaContext{});
  }

  void FormulaParser::applyPoints(const std::string& exprX, const std::string& exprY, double* xy,
                                  std::size_t count, FormulaContext ctx) {
    if (!xy) return;
    const FormulaProgram fx = isBlankFormula(exprX) ? FormulaProgram{} : FormulaProgram::compile(exprX);
    const FormulaProgram fy = isBlankFormula(exprY) ? FormulaProgram{} : FormulaProgram::compile(exprY);
    if (!fx.ok && !fy.ok) return;
    std::vector<double> stack;
    for (std::size_t i = 0; i < count; ++i) {
      ctx.x = xy[2 * i];
      ctx.y = xy[2 * i + 1];
      if (const auto r = fx.run('x', ctx.x, ctx, stack)) xy[2 * i] = *r;
      if (const auto r = fy.run('y', ctx.y, ctx, stack)) xy[2 * i + 1] = *r;
    }
  }

  bool FormulaParser::validate(const std::string& expr, char varName) {
    if (isBlankFormula(expr)) return true;  // empty = identity = valid
    return evaluate(expr, varName, 1.0).has_value();
  }

  double FormulaParser::apply(const std::string& expr, char varName,
                              double value, bool allowFormulas) {
    if (!allowFormulas || isBlankFormula(expr)) return value;
    const auto result = evaluate(expr, varName, value);
    return result.has_value() ? *result : value;
  }

}
