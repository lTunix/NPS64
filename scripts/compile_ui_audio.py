#!/usr/bin/env python3
"""Decode the supplied UI effect once at build time, without runtime MP3 work."""
import argparse, array, hashlib, json, subprocess, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('output',type=Path);a=p.parse_args()
source=ROOT/'assets/audio/insert-cartridge.mp3'
raw=subprocess.check_output(['ffmpeg','-v','error','-i',str(source),'-vn','-ac','2','-ar','48000','-f','s16le','-'])
samples=array.array('h');samples.frombytes(raw)
if sys.byteorder!='little':samples.byteswap()
active=[i for i in range(len(samples)//2) if max(abs(samples[2*i]),abs(samples[2*i+1]))>64]
if not active:raise SystemExit('UI sound has no audible samples')
start=max(0,active[0]-96);end=min(len(samples)//2,active[-1]+97)
samples=samples[start*2:end*2]
# Sub-millisecond boundary fades avoid a click when trimming encoder silence.
for i in range(min(32,len(samples)//4)):
 for c in range(2):
  samples[2*i+c]=int(samples[2*i+c]*i/32)
  samples[-2*(i+1)+c]=int(samples[-2*(i+1)+c]*i/32)
if sys.byteorder!='little':samples.byteswap()
data=samples.tobytes()
assert 4<=len(data)<=48000*4*3 and len(data)%4==0
a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(data)
print(json.dumps({'asset':str(a.output),'frames':len(data)//4,'seconds':len(data)/192000,'trim_start_s':start/48000,'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest()}))
