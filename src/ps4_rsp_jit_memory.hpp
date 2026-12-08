/* Executable RSP code stays near the ELF, in independent PS4 pages.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <sys/mman.h>

namespace Nps64RspJit {
constexpr size_t Page = 0x4000;
constexpr size_t Capacity = 64 * 1024 * 1024;
alignas(Page) static unsigned char arena[Capacity];
static std::atomic<bool> owned{false};

static inline void *reserve(size_t &size) {
    bool expected = false;
    if (!owned.compare_exchange_strong(expected, true)) return nullptr;
    size = Capacity;
    return arena;
}
static inline bool protect(void *pointer, size_t size, int permissions) {
    const uintptr_t start = reinterpret_cast<uintptr_t>(pointer);
    const uintptr_t base = reinterpret_cast<uintptr_t>(arena);
    if (!owned.load() || !size || (start & (Page - 1)) || start < base ||
        start - base >= Capacity || size > Capacity - (start - base)) return false;
    const size_t aligned = (size + Page - 1) & ~(Page - 1);
    if (aligned > Capacity - (start - base)) return false;
    return mprotect(pointer, aligned, permissions) == 0;
}
static inline void release(void *pointer) {
    if (pointer == arena && protect(arena, Capacity, PROT_READ | PROT_WRITE))
        owned.store(false);
}
}
