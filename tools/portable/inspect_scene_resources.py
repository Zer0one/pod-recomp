#!/usr/bin/env python3
"""Read-only POD resource inspection for original-renderer binding.

Reproduces the observed 45F5E0 block read policy (0x4000-byte blocks, per-file XOR key, additive checksum). Decoded content stays in memory. Results are metadata and
optional exact texture-fingerprint matches, never copied asset payloads.
This is a diagnostic for the observed resources, not a general POD file loader.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
ROOT=Path(__file__).resolve().parents[2]
BLOCK=0x4000

def decode(path):
    raw=path.read_bytes()
    if not raw or len(raw)%BLOCK or len(raw)>64*1024*1024:
        raise ValueError('unsupported block extent')
    key=struct.unpack_from('<I',raw)[0]^len(raw)
    output=bytearray()
    for offset in range(0,len(raw),BLOCK):
        words=struct.unpack_from('<4096I',raw,offset)
        plain=[word^key for word in words[:-1]]
        if sum(plain)&0xffffffff!=words[-1]:
            raise ValueError('checksum mismatch at physical offset %#x'%offset)
        output.extend(struct.pack('<4095I',*plain))
    declared,sections=struct.unpack_from('<II',output)
    if declared!=len(raw) or not 1<=sections<=256 or 8+sections*4>len(output):
        raise ValueError('unsupported stream header')
    offsets=struct.unpack_from('<'+'I'*sections,output,8)
    if any(o<8+sections*4 or o>=len(output) for o in offsets):
        raise ValueError('invalid section offsets')
    return bytes(output),dict(file_bytes=len(raw),blocks=len(raw)//BLOCK,
        sections=sections,section_offsets=list(offsets),xor_key=key,sha256=hashlib.sha256(raw).hexdigest())

def fingerprint(data):
    value=14695981039346656037
    for byte in data:value=((value^byte)*1099511628211)&0xffffffffffffffff
    return '%016x'%value

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('paths',type=Path,nargs='+')
    parser.add_argument('--audit',type=Path)
    parser.add_argument('--output',type=Path,default=ROOT/'work/render-unification/resource-inspection.json')
    args=parser.parse_args()
    if not args.output.resolve().is_relative_to((ROOT/'work').resolve()):
        parser.error('binary-derived metadata must remain under work/')
    textures={}
    if args.audit:
        for line in args.audit.read_text().splitlines():
            item=json.loads(line)
            if 'texture_rgb565_prefix' not in item:continue
            info=item['texture_info']
            if info[1:]!=[0,3,10]:continue # observed 256x256 RGB565 base level
            textures[item['texture_rgb565_fnv']]=dict(
                prefix=struct.pack('<8H',*item['texture_rgb565_prefix']),resource=item['resource'])
    results=[]
    for path in args.paths:
        try:data,meta=decode(path)
        except ValueError as error:
            results.append(dict(path=str(path),unsupported=str(error)));continue
        meta['path']=str(path)
        meta['texture_labels']=sorted({m.decode('ascii') for m in re.findall(rb'[a-zA-Z0-9_]+\.[Tt][Gg][Aa]',data)})
        meta['exact_rgb565_matches']=[]
        for digest,texture in textures.items():
            prefix=texture['prefix']
            # A uniform/zero prefix is too weak for a bounded diagnostic scan.
            # Obtain spatially separated samples instead of hashing arbitrary
            # background offsets across a resource.
            if len(set(prefix))<3:
                meta.setdefault('weak_prefix_skipped',[]).append(digest);continue
            start=0
            while (at:=data.find(prefix,start))>=0:
                start=at+1
                if at+131072<=len(data) and fingerprint(memoryview(data)[at:at+131072])==digest:
                    meta['exact_rgb565_matches'].append(dict(resource=texture['resource'],decoded_offset=at,checksum=digest))
        results.append(meta)
    args.output.parent.mkdir(parents=True,exist_ok=True)
    args.output.write_text(json.dumps(results,indent=2)+'\n')
    print(json.dumps(dict(files=len(results),verified=sum('blocks' in r for r in results),
        exact_matches=sum(len(r.get('exact_rgb565_matches',[])) for r in results),output=str(args.output)),indent=2))
if __name__=='__main__':main()
