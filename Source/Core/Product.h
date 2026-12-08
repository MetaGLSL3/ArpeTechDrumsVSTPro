#pragma once

#include <string_view>

namespace ATD
{
inline constexpr int schemaVersion = 1;

std::string_view emptyCatalogJson() noexcept;
}
