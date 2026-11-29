#pragma once

#include <span>

#include <vanadium/core/Program.h>

namespace vanadium::ls::aux {
std::optional<std::vector<core::Program*>> SortPrograms(std::span<core::Program* const> programs);
}
