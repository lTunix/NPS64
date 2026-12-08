#!/usr/bin/env python3
"""Port Next's RSP executable allocation to bounded, independent PS4 pages."""
from pathlib import Path
import sys


def patch(root):
    root = Path(root).resolve()
    project = Path(__file__).resolve().parents[1]
    if (root / '.git').exists() or root in (project / 'vendor/mupen64plus-next', project / 'vendor/parallel-n64'):
        raise SystemExit('Use a build copy')
    directory = root / 'mupen64plus-rsp-paraLLEl'
    header = directory / 'nps64_rsp_jit_memory.hpp'
    data = (project / 'src/ps4_rsp_jit_memory.hpp').read_bytes()
    if not header.exists() or header.read_bytes() != data:
        header.write_bytes(data)
        (directory / 'jit_allocator.o').unlink(missing_ok=True)
    path = directory / 'jit_allocator.cpp'
    text = path.read_text()
    marker = '/* NPS64 RSP: 16 KiB independent executable arena pages. */'
    if marker in text:
        return
    text = marker + '''
#if defined(__ORBIS__) || defined(NPS64_RSP_JIT_TEST)
#include "nps64_rsp_jit_memory.hpp"
#ifdef __ORBIS__
extern "C" void nps64_boot_trace(const char *);
#endif
#endif
''' + text
    edits = [
        ('#ifdef _WIN32\n\tfor (auto &block : blocks)',
         '#if defined(__ORBIS__) || defined(NPS64_RSP_JIT_TEST)\n\tfor (auto &block : blocks) Nps64RspJit::release(block.code);\n#elif defined(_WIN32)\n\tfor (auto &block : blocks)'),
        ('#if defined(__APPLE__) && defined(__aarch64__)\n\tsize_t pagesize',
         '#if defined(__ORBIS__) || defined(NPS64_RSP_JIT_TEST)\n\tsize_t pagesize = Nps64RspJit::Page - 1;\n#elif defined(__APPLE__) && defined(__aarch64__)\n\tsize_t pagesize'),
        ('#ifdef _WIN32\n\treturn VirtualAlloc(ptr, size, MEM_COMMIT, PAGE_READWRITE) == ptr;',
         '#if defined(__ORBIS__) || defined(NPS64_RSP_JIT_TEST)\n\treturn Nps64RspJit::protect(ptr, size, PROT_READ | PROT_WRITE);\n#elif defined(_WIN32)\n\treturn VirtualAlloc(ptr, size, MEM_COMMIT, PAGE_READWRITE) == ptr;'),
        ('#ifdef _WIN32\n\tDWORD old_protect;',
         '#if defined(__ORBIS__) || defined(NPS64_RSP_JIT_TEST)\n\treturn Nps64RspJit::protect(ptr, size, PROT_READ | PROT_EXEC);\n#elif defined(_WIN32)\n\tDWORD old_protect;'),
        ('void *Allocator::allocate_code(size_t size)\n{',
         'void *Allocator::allocate_code(size_t size)\n{\n#if defined(__ORBIS__) || defined(NPS64_RSP_JIT_TEST)\n\tif (!size || size > Nps64RspJit::Capacity) return nullptr;\n#endif'),
        ('\t\tif (huge_va)\n\t\t\tabort();',
         '\t\tif (huge_va)\n#if defined(__ORBIS__) || defined(NPS64_RSP_JIT_TEST)\n\t\t\treturn nullptr;\n#else\n\t\t\tabort();\n#endif'),
        ('\tBlock block;\n#ifdef _WIN32',
         '''\tBlock block;
#if defined(__ORBIS__) || defined(NPS64_RSP_JIT_TEST)
    (void)size;
    block.code = static_cast<uint8_t *>(Nps64RspJit::reserve(block.size));
#ifdef __ORBIS__
    nps64_boot_trace(block.code ? "Next RSP JIT: 64MiB near-ELF arena reserved; 16KiB pages" : "Next RSP JIT: arena already owned");
#endif
    return block;
#elif defined(_WIN32)''')]
    for old, new in edits:
        assert text.count(old) == 1, 'Review RSP allocator anchor: ' + old
        text = text.replace(old, new)
    # MAP_FAILED must never pass the allocator's existing nullptr guard,
    # including in native comparison builds.
    old = '\tblock.size = size;\n\treturn block;\n#endif'
    assert text.count(old) == 1
    text = text.replace(old, '\tif (block.code == MAP_FAILED) block.code = nullptr;\n' + old)
    path.write_text(text)


if __name__ == '__main__':
    patch(Path(sys.argv[1]))
