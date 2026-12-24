#!/usr/bin/env python3
"""Inventory original renderer state producers without modifying either lift.

Absolute/indexed image references and literal pointers are review evidence,
not a structure layout or proof of ownership. Indirect pointer writes remain
explicitly unresolved. Reports contain addresses/metadata, never asset bytes.
"""
import argparse
import collections
import hashlib
import json
from pathlib import Path
import re
import capstone
from capstone.x86_const import X86_OP_IMM, X86_OP_MEM
from compare_renderers import Image

ROOT = Path(__file__).resolve().parents[2]
PINS = {'mmx': '12df8a370caadfa3fa4bad0bcc70feb253dde787ad240c68f4af0153241ea022',
        'glide': 'c3c2243d919f4ca1508031699f4c47914c573d360aa99de133954458b339c08f'}


def catalogue(directory):
    functions = {}
    for file in sorted(directory.glob('recomp_*.c')):
        for m in re.finditer(r'void (sub_[0-9A-F]{8})\(void\) \{(.*?)(?=\nvoid |\Z)', file.read_text(), re.S):
            functions[m[1]] = m[2]
    return functions


def inventory(image, functions):
    sites, owners = {}, collections.defaultdict(set)
    for name, body in functions.items():
        for address in set(int(x, 16) for x in re.findall(r'/\* (0x[0-9A-F]{8}):', body)):
            if not image.base <= address < image.end or image.role(address)[0] != 'code':
                continue
            owners[address].add(name)
            if address not in sites:
                sites[address] = next(image.md.disasm(image.bytes(address, 15), address), None)
    references = collections.defaultdict(list)
    for address, ins in sites.items():
        if ins is None:
            continue
        for op in ins.operands:
            va = op.mem.disp if op.type == X86_OP_MEM else op.imm if op.type == X86_OP_IMM else None
            if va is None or not image.base <= va < image.end:
                continue
            role, section = image.role(va)
            if role != 'data' or section not in ('DGROUP', '.bss'):
                continue
            if op.type == X86_OP_MEM:
                mode = ''.join(c for bit, c in ((capstone.CS_AC_READ, 'r'), (capstone.CS_AC_WRITE, 'w')) if op.access & bit)
                mode = mode or 'unknown'
                indexed = bool(op.mem.base or op.mem.index)
            else:
                mode, indexed = 'address_taken', False
            references[va].append(dict(site=address, functions=sorted(owners[address]),
                mode=mode, indexed=indexed, size=op.size, instruction=ins.mnemonic+' '+ins.op_str))
    return references


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT/'work/render-unification/frame-boundary-audit.json')
    args = parser.parse_args()
    if not args.output.resolve().is_relative_to((ROOT/'work').resolve()):
        parser.error('reports must stay under project work/')
    images, functions = {}, {}
    for variant, exe, cat, directory in (
        ('mmx', 'PODMMX.EXE', 'work/functions.json', 'src/recomp/gen'),
        ('glide', 'PODX3DFX.EXE', 'work/renderers/glide/functions.json', 'work/renderers/glide/gen')):
        path = ROOT/'game'/exe
        if hashlib.sha256(path.read_bytes()).hexdigest() != PINS[variant]:
            parser.error('unsupported '+variant+' image')
        images[variant] = Image(path, ROOT/cat, 1000000)
        functions[variant] = catalogue(ROOT/directory)
    selected = set(json.loads((ROOT/'work/render-unification/glide-object-block/manifest.json').read_text())['functions'])
    refs = inventory(images['glide'], functions['glide'])
    pairs = json.loads((ROOT/'work/render-unification/common-map.json').read_text())['data_addresses']
    candidates = {x['glide']: x['mmx'] for x in pairs}
    state = []
    for va, entries in sorted(refs.items()):
        inside = [e for e in entries if selected.intersection(e['functions'])]
        if not inside:
            continue
        outside = [e for e in entries if not selected.intersection(e['functions']) and
                   ('w' in e['mode'] or e['mode'] == 'address_taken')]
        state.append(dict(glide=va, section=images['glide'].role(va)[1],
            mmx_candidate=candidates.get(va), block_references=inside,
            external_writes_or_pointer_uses=outside,
            ownership='unreviewed; indexed and indirect writes require source review'))
    fences = {}
    for va in (0x490720, 0x498328, 0x49847c):
        name = 'sub_%08X' % va
        fences[hex(va)] = sorted(n for n, body in functions['mmx'].items() if 'RECOMP_CALL('+name+')' in body)
    report = dict(scope='Static boundary candidates; not a complete dependency proof or verified ABI.',
        pins=PINS, block_functions=len(selected), state=state, mmx_frame_fence_callers=fences,
        unresolved=['indirect memory ownership and extents', 'indirect calls outside observed direct-call paths',
                    'catalogue internal-entry/overlapping-body semantics', 'frame ordering requires a live trace'])
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(dict(state_references=len(state), externally_produced=sum(bool(s['external_writes_or_pointer_uses']) for s in state), output=str(args.output)), indent=2))


if __name__ == '__main__':
    main()
