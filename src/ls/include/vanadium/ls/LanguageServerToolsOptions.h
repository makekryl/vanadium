#pragma once

#include <expected>
#include <optional>

#include <vanadium/lib/Error.h>

#include "vanadium/format/AstPrinter.h"
#include "vanadium/lint/Linter.h"

namespace vanadium {

namespace tooling {
class Project;
}

namespace ls::tools {

struct PartialToolsSection {
  std::optional<format::PrintOptions> fmt;
  std::optional<lint::LinterOptions> lint;
};

struct PartialManifest {
  std::optional<PartialToolsSection> tools{PartialToolsSection{}};
};

std::expected<PartialManifest, Error> ReadPartialManifest(const tooling::Project&);

}  // namespace ls::tools

}  // namespace vanadium
