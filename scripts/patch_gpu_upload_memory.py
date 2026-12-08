#!/usr/bin/env python3
"""Prefer cached/coherent memory only for CPU-upload buffer domains."""
from pathlib import Path
import re,sys

def patch(root,enabled=True):
    project=Path(__file__).resolve().parents[1];root=Path(root).resolve()
    if root==project/'vendor/parallel-n64':raise SystemExit('Use a build copy')
    d=root/'mupen64plus-video-paraLLEl/parallel-rdp/vulkan';p=d/'device.cpp';s=p.read_text()
    marker='// NPS64 cached CPU uploads begin'
    if marker in s:s=re.sub(r'\n[ \t]*// NPS64 cached CPU uploads begin.*?// NPS64 cached CPU uploads end\n','',s,flags=re.S)
    if enabled:
        include='#include "nps64_gpu_upload_memory.h"\n'
        s=s.replace(include,'')
        if '#include <atomic>' not in s:s='#include <atomic>\n'+s
        anchor_include='#include "device.hpp"\n'
        if s.count(anchor_include)!=1:raise SystemExit('Unexpected device include')
        s=s.replace(anchor_include,anchor_include+include)
        anchor='uint32_t Device::find_memory_type(BufferDomain domain, uint32_t mask) const\n{'
        if s.count(anchor)!=1:raise SystemExit('Unexpected allocator signature')
        s=s.replace(anchor,anchor+'''
    // NPS64 cached CPU uploads begin
    static const bool cached_uploads=getenv("NPS64_UPLOAD_REFERENCE")==nullptr;
    if(cached_uploads && (domain==BufferDomain::Host || domain==BufferDomain::LinkedDeviceHostPreferDevice))
    {
        const unsigned type=nps64_cached_upload_memory_type(&mem_props,mask);
        if(type!=UINT32_MAX)
        {
            static std::atomic<unsigned> logged{0};
            const unsigned bit=domain==BufferDomain::Host?1u:2u;
            if(!(logged.fetch_or(bit,std::memory_order_relaxed)&bit))
                LOGI("[gpu-upload-memory] domain=%s type=%u flags=0x%x cached=1 coherent=1\\n",domain==BufferDomain::Host?"host":"linked-upload",type,mem_props.memoryTypes[type].propertyFlags);
            return type;
        }
    }
    // NPS64 cached CPU uploads end
''')
        header=d/'nps64_gpu_upload_memory.h';data=(project/'src/gpu_upload_memory.h').read_bytes()
        if not header.exists()or header.read_bytes()!=data:header.write_bytes(data)
    if s!=p.read_text():p.write_text(s)
    print('Cached/coherent CPU uploads', 'enabled' if enabled else 'disabled','; device-only buffers and synchronization preserved')

if __name__=='__main__':patch(sys.argv[1],len(sys.argv)<3 or sys.argv[2]=='1')
