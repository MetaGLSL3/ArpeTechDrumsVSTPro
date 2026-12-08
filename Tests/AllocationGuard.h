#pragma once

#include <cstddef>

namespace ATD::Testing
{
bool allocationGuardAvailable() noexcept;

class AllocationGuard
{
public:
    AllocationGuard() noexcept;
    ~AllocationGuard();
    AllocationGuard(const AllocationGuard&) = delete;
    AllocationGuard& operator=(const AllocationGuard&) = delete;
};

std::size_t guardedOperations() noexcept;
}
