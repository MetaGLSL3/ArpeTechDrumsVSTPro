#include "Core/Product.h"

namespace ATD
{
std::string_view emptyCatalogJson() noexcept
{
    static_assert(schemaVersion == 1);
    return R"({"schema": 1, "samples": []})";
}
}
