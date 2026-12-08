#!/usr/bin/env python3
"""Select a tested RDP primitive capacity; preserve every synchronization hazard."""
from pathlib import Path
import re,sys
root=Path(sys.argv[1]).resolve();capacity=int(sys.argv[2]) if len(sys.argv)>2 else 256
if capacity not in (256,512):raise SystemExit('Only 256/512 primitive batches have validation coverage')
if root==Path(__file__).resolve().parents[1]/'vendor/parallel-n64':raise SystemExit('Use a build copy')
d=root/'mupen64plus-video-paraLLEl/parallel-rdp/parallel-rdp'
p=d/'rdp_data_structures.hpp';s=p.read_text();new,n=re.subn(r'constexpr unsigned MaxPrimitives = (?:256|512);',f'constexpr unsigned MaxPrimitives = {capacity};',s)
if n!=1:raise SystemExit('Unexpected primitive capacity definition')
if new!=s:p.write_text(new)
p=d/'rdp_renderer.cpp';s=p.read_text()
if 'unsigned nps64_parallel_primitive_capacity(void)' not in s:
 s+='\nextern "C" unsigned nps64_parallel_primitive_capacity(void)\n{ return RDP::Limits::MaxPrimitives; }\n';p.write_text(s)
print(f'RDP primitive capacity {capacity}; hazard, FullSync, shading and span limits unchanged')
