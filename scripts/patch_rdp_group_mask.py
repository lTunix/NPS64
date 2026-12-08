#!/usr/bin/env python3
"""Keep the complete depth/blend mask at the 32-group batch boundary."""
from pathlib import Path
import sys

def patch(root):
    project=Path(__file__).resolve().parents[1]
    root=Path(root).resolve()
    if root==project/'vendor/parallel-n64':raise SystemExit('Use a build copy')
    d=root/'mupen64plus-video-paraLLEl/parallel-rdp/parallel-rdp'
    p=d/'rdp_renderer.cpp';s=p.read_text()
    old='push.group_mask = (1u << num_primitives_32) - 1;'
    new='push.group_mask = nps64_rdp_group_mask(num_primitives_32);'
    if new not in s:
        if s.count(old)!=1:raise SystemExit('Unexpected group mask expression')
        s=s.replace(old,new)
    include='#include "nps64_rdp_group_mask.h"\n'
    if include not in s:s=include+s
    if s!=p.read_text():p.write_text(s)
    target=d/'nps64_rdp_group_mask.h';data=(project/'src/rdp_group_mask.h').read_bytes()
    if not target.exists() or target.read_bytes()!=data:target.write_bytes(data)
    print('Prepared defined 0..32 group masks; rendering order and synchronization unchanged')

if __name__=='__main__':patch(sys.argv[1])
