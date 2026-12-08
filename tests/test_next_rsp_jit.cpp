/* Exercise the actual patched allocator with PS4-sized page protection. */
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cassert>
#include <cstdio>
#include <limits>
#include <sys/mman.h>
#include "jit_allocator.hpp"
extern "C" int __real_mprotect(void *, size_t, int);
static unsigned changes;
extern "C" int __wrap_mprotect(void *pointer, size_t size, int permissions) {
    assert(!(reinterpret_cast<uintptr_t>(pointer) & 0x3fff));
    assert(size && !(size & 0x3fff));
    assert(permissions == (PROT_READ | PROT_WRITE) || permissions == (PROT_READ | PROT_EXEC));
    ++changes;
    return __real_mprotect(pointer, size, permissions);
}
static void emit(void *pointer, uint32_t result) {
    unsigned char code[] = {0xb8, 0, 0, 0, 0, 0xc3};
    std::memcpy(code + 1, &result, 4); std::memcpy(pointer, code, sizeof(code));
    assert(RSP::JIT::Allocator::commit_code(pointer, sizeof(code)));
}
int main() {
    using RSP::JIT::Allocator;
    assert(!Allocator::commit_code(nullptr, 1));
    {
        Allocator a;
        assert(!a.allocate_code(0));
        assert(!a.allocate_code(std::numeric_limits<size_t>::max()));
        void *first = a.allocate_code(6); assert(first); emit(first, 42);
        assert(reinterpret_cast<unsigned (*)()>(first)() == 42);
        void *second = a.allocate_code(6); assert(second);
        assert(reinterpret_cast<uintptr_t>(second) - reinterpret_cast<uintptr_t>(first) == 0x4000);
        emit(second, 73);
        assert(reinterpret_cast<unsigned (*)()>(first)() == 42);
        assert(reinterpret_cast<unsigned (*)()>(second)() == 73);
        assert(!Allocator::commit_code(static_cast<unsigned char *>(first) + 1, 1));
        assert(!Allocator::commit_code(first, std::numeric_limits<size_t>::max()));
        { Allocator other; assert(!other.allocate_code(6)); }
        void *last = a.allocate_code(64 * 1024 * 1024 - 2 * 0x4000); assert(last);
        assert(!a.allocate_code(1));
    }
    { Allocator a; void *again = a.allocate_code(6); assert(again); emit(again, 91);
      assert(reinterpret_cast<unsigned (*)()>(again)() == 91); }
    assert(changes >= 9);
    puts("PASS: RSP code executes; 16KiB pages stay independent; bounds, owner and reuse checked");
}
