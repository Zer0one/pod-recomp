#!/usr/bin/env python3
"""Replay bounded audited MMX geometry through the extracted original Glide code.

The native selftest observes Glide service calls, without a GPU or real texture
uploads. This checks the geometry/ABI boundary, not appearance or gameplay.
Binary-derived samples and packed input remain under ignored work/.
"""
import argparse
import json
from pathlib import Path
import struct
import subprocess
ROOT = Path(__file__).resolve().parents[2]
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('audit',type=Path)
    parser.add_argument('--binary',type=Path,default=ROOT/'build/native/src/portable/pod_glide_original_selftest')
    parser.add_argument('--output',type=Path,default=ROOT/'work/render-unification/scene-replay.bin')
    args=parser.parse_args()
    if not args.output.resolve().is_relative_to((ROOT/'work').resolve()):
        parser.error('binary-derived replay must remain under work/')
    records=[]
    for line in args.audit.read_text().splitlines():
        item=json.loads(line)
        if item.get('decoded') and 'glide_vertices' in item:
            vertices=item['glide_vertices'];count=item['count']
            if not 3<=count<=16 or len(vertices)!=count or any(len(v)!=11 for v in vertices):
                parser.error('invalid captured vertex layout')
            records.append([*item['viewport'],count,item['flags'],item['resource'],
                            *(word for vertex in vertices for word in vertex)])
    if not 1<=len(records)<=120:parser.error('expected 1..120 complete scene samples')
    args.output.parent.mkdir(parents=True,exist_ok=True)
    with args.output.open('wb') as output:
        output.write(struct.pack('<II',0x31534f50,len(records)))
        for record in records:output.write(struct.pack('<'+'I'*len(record),*(v&0xffffffff for v in record)))
    return subprocess.run([str(args.binary.resolve()),str(ROOT/'game/PODX3DFX.EXE'),str(args.output.resolve())],cwd=ROOT).returncode
if __name__=='__main__':raise SystemExit(main())
