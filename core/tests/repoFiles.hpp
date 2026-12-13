#pragma once
// The checkout as the core tests read it: the repo root (the nearest ancestor of the working
// directory that holds CLAUDE.md), a file under it read whole, and one number out of
// common/config/constants.json, the canon a drift test holds a native constant to.
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>

namespace repoFiles {

  // Empty when no ancestor within 16 levels holds CLAUDE.md.
  inline std::filesystem::path root() {
    std::filesystem::path dir = std::filesystem::current_path();
    for (int i = 0; i < 16; ++i) {
      if (std::filesystem::exists(dir / "CLAUDE.md")) return dir;
      if (!dir.has_parent_path() || dir.parent_path() == dir) break;
      dir = dir.parent_path();
    }
    return {};
  }

  inline std::filesystem::path coreRoot() {
    const std::filesystem::path repo = root();
    return repo.empty() ? repo : repo / "core";
  }

  // "" when the file is missing or unreadable.
  inline std::string read(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    std::stringstream buf;
    buf << in.rdbuf();
    return buf.str();
  }

  inline std::string constantsJson() { return read(root() / "common" / "config" / "constants.json"); }

  // The number at `"key":` after `"table"` in constants.json; NaN when either is missing.
  inline double constant(const std::string& table, const std::string& key) {
    const std::string json = constantsJson();
    const std::size_t from = json.find("\"" + table + "\"");
    const std::size_t at = from == std::string::npos ? from : json.find("\"" + key + "\"", from);
    if (at == std::string::npos) return std::numeric_limits<double>::quiet_NaN();
    return std::strtod(json.c_str() + json.find(':', at) + 1, nullptr);
  }

}  // namespace repoFiles
