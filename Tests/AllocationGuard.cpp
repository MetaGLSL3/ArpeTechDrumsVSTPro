#include "AllocationGuard.h"

#include <atomic>
#include <cstdlib>
#include <malloc.h>
#include <new>

namespace
{
thread_local bool armed = false;
std::atomic<std::size_t> operations{0};
}

namespace ATD::Testing
{
AllocationGuard::AllocationGuard() noexcept
{
    armed = true;
}

AllocationGuard::~AllocationGuard()
{
    armed = false;
}

std::size_t guardedOperations() noexcept
{
    return operations.load();
}

bool allocationGuardAvailable() noexcept
{
#if defined(__SANITIZE_ADDRESS__)
    return false;
#else
    return true;
#endif
}
}

#if !defined(__SANITIZE_ADDRESS__)

namespace
{
void record() noexcept
{
    if (armed)
        ++operations;
}

void* allocate(std::size_t size) noexcept
{
    record();
    return std::malloc(size == 0 ? 1 : size);
}

void* allocateAligned(std::size_t size, std::align_val_t alignment) noexcept
{
    record();
    return _aligned_malloc(size == 0 ? 1 : size, static_cast<std::size_t>(alignment));
}

void release(void* memory) noexcept
{
    if (memory == nullptr)
        return;
    record();
    std::free(memory);
}

void releaseAligned(void* memory) noexcept
{
    if (memory == nullptr)
        return;
    record();
    _aligned_free(memory);
}

void* required(void* memory)
{
    if (memory == nullptr)
        throw std::bad_alloc{};
    return memory;
}
}

void* operator new(std::size_t size) { return required(allocate(size)); }
void* operator new[](std::size_t size) { return required(allocate(size)); }
void* operator new(std::size_t size, const std::nothrow_t&) noexcept { return allocate(size); }
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept { return allocate(size); }
void* operator new(std::size_t size, std::align_val_t alignment) { return required(allocateAligned(size, alignment)); }
void* operator new[](std::size_t size, std::align_val_t alignment) { return required(allocateAligned(size, alignment)); }

void* operator new(std::size_t size, std::align_val_t alignment, const std::nothrow_t&) noexcept
{
    return allocateAligned(size, alignment);
}

void* operator new[](std::size_t size, std::align_val_t alignment, const std::nothrow_t&) noexcept
{
    return allocateAligned(size, alignment);
}

void operator delete(void* memory) noexcept { release(memory); }
void operator delete[](void* memory) noexcept { release(memory); }
void operator delete(void* memory, std::size_t) noexcept { release(memory); }
void operator delete[](void* memory, std::size_t) noexcept { release(memory); }
void operator delete(void* memory, const std::nothrow_t&) noexcept { release(memory); }
void operator delete[](void* memory, const std::nothrow_t&) noexcept { release(memory); }
void operator delete(void* memory, std::align_val_t) noexcept { releaseAligned(memory); }
void operator delete[](void* memory, std::align_val_t) noexcept { releaseAligned(memory); }
void operator delete(void* memory, std::size_t, std::align_val_t) noexcept { releaseAligned(memory); }
void operator delete[](void* memory, std::size_t, std::align_val_t) noexcept { releaseAligned(memory); }
void operator delete(void* memory, std::align_val_t, const std::nothrow_t&) noexcept { releaseAligned(memory); }
void operator delete[](void* memory, std::align_val_t, const std::nothrow_t&) noexcept { releaseAligned(memory); }

#endif
