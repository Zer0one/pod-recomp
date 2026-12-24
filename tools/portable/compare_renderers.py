#!/usr/bin/env python3
"""Compare original MMX/Glide catalogues without changing images or lifts.

Fingerprints and matching references produce review candidates, never automatic
substitution rules. Outputs are binary-derived evidence and belong under work/.
"""
import argparse
import collections
import hashlib
import json
from pathlib import Path
import re

import capstone
import pefile
from capstone.x86_const import X86_OP_IMM, X86_OP_MEM

ROOT = Path(__file__).resolve().parents[2]


class Image:
    def __init__(self, executable, catalog, minimum):
        self.path = executable
        self.pe = pefile.PE(str(executable))
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.end = self.base + self.pe.OPTIONAL_HEADER.SizeOfImage
        self.imports = {}
        for library in self.pe.DIRECTORY_ENTRY_IMPORT:
            for item in library.imports:
                self.imports[item.address] = library.dll.decode() + ':' + (
                    item.name.decode() if item.name else '#' + str(item.ordinal))
        self.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        self.md.detail = True
        self.thunks = {}
        self.catalog = json.loads(catalog.read_text())['functions']
        self.records = {}
        for f in self.catalog:
            ins = next(self.md.disasm(self.bytes(f['address'], 8), f['address']), None)
            if ins and ins.mnemonic == 'jmp' and ins.operands[0].type == X86_OP_MEM:
                name = self.imports.get(ins.operands[0].mem.disp)
                if name:
                    self.thunks[f['address']] = name
        for f in self.catalog:
            if f['entry_kind'] == 'start' and f['num_instructions'] >= minimum:
                self.records[f['address']] = self.record(f)

    def bytes(self, va, size):
        return self.pe.get_data(va - self.base, size)

    def role(self, address):
        if address in self.imports:
            return 'api', self.imports[address]
        if address in self.thunks:
            return 'api', self.thunks[address]
        rva = address - self.base
        section = self.pe.get_section_by_rva(rva)
        if section is None:
            # These original images have zero VirtualSize, including raw-less
            # BSS. Use the next section boundary, as the mapped image does.
            ordered = sorted(self.pe.sections, key=lambda s: s.VirtualAddress)
            for index, candidate in enumerate(ordered):
                limit = ordered[index+1].VirtualAddress if index+1<len(ordered) else self.pe.OPTIONAL_HEADER.SizeOfImage
                if candidate.Misc_VirtualSize == 0 and candidate.VirtualAddress <= rva < limit:
                    section = candidate
                    break
        if section is None:
            return 'image', 'unmapped'
        name = section.Name.rstrip(b'\0').decode(errors='replace')
        return ('code' if section.Characteristics & 0x20000000 else 'data'), name

    def record(self, f):
        va, end = f['address'], f['end']
        raw = self.bytes(va, f['size'])
        normalized, references = [], []
        decoded, indirect = 0, 0
        for index, ins in enumerate(self.md.disasm(raw, va)):
            decoded += ins.size
            if ins.mnemonic in ('call', 'jmp') and ins.operands[0].type != X86_OP_IMM:
                indirect += 1
            def replacement(match):
                address = int(match.group(), 16)
                if not self.base <= address < self.end:
                    return match.group()
                if ins.mnemonic.startswith('j') and va <= address < end:
                    return '<local:%x>' % (address - va)
                role, label = self.role(address)
                return '<%s:%s>' % (role, label)
            normalized.append(ins.mnemonic + ' ' + re.sub(r'0x[0-9a-f]+', replacement, ins.op_str))
            for operand_index, operand in enumerate(ins.operands):
                address = None
                if operand.type == X86_OP_IMM:
                    address = operand.imm
                elif operand.type == X86_OP_MEM and not operand.mem.base:
                    address = operand.mem.disp
                if address is None or not self.base <= address < self.end:
                    continue
                if ins.mnemonic.startswith('j') and va <= address < end:
                    continue
                role, label = self.role(address)
                references.append(dict(instruction=index, operand=operand_index,
                    role=role, label=label, address=address))
        return dict(address=va, size=f['size'], instructions=f['num_instructions'],
            decoded_bytes=decoded, complete_linear_decode=decoded == len(raw),
            raw=hashlib.sha256(raw).hexdigest(),
            normalized=hashlib.sha256('\n'.join(normalized).encode()).hexdigest(),
            references=references, indirect_transfers=indirect)


def unique_pairs(a, b, field):
    aa, bb = collections.defaultdict(list), collections.defaultdict(list)
    for r in a.records.values():
        aa[r[field]].append(r['address'])
    for r in b.records.values():
        bb[r[field]].append(r['address'])
    return {left[0]: bb[key][0] for key, left in aa.items()
            if len(left) == 1 and len(bb[key]) == 1}


def compare(a, b):
    exact = unique_pairs(a, b, 'raw')
    normalized = unique_pairs(a, b, 'normalized')
    constraints, reverse = collections.defaultdict(set), collections.defaultdict(set)
    aligned = {}
    for left, right in normalized.items():
        aa, bb = a.records[left], b.records[right]
        refs = list(zip(aa['references'], bb['references']))
        layout = len(aa['references']) == len(bb['references']) and all(
            (x['instruction'], x['operand'], x['role']) ==
            (y['instruction'], y['operand'], y['role']) for x, y in refs)
        aligned[left] = refs if layout else None
        if layout:
            for x, y in refs:
                if x['role'] == 'data':
                    constraints[x['address']].add(y['address'])
                    reverse[y['address']].add(x['address'])
    data_map = {left: next(iter(right)) for left, right in constraints.items()
                if len(right) == 1 and len(reverse[next(iter(right))]) == 1}
    pairs = []
    for left, right in normalized.items():
        aa, bb = a.records[left], b.records[right]
        counts = collections.Counter()
        for x, y in aligned[left] or []:
            if x['role'] == 'api':
                status = 'api_agrees' if x['label'] == y['label'] else 'api_conflict'
            elif x['role'] == 'code':
                target = normalized.get(x['address'])
                status = 'code_agrees' if target == y['address'] else (
                    'code_unresolved' if target is None else 'code_conflict')
            else:
                status = 'data_agrees' if data_map.get(x['address']) == y['address'] else 'data_unresolved'
            counts[status] += 1
        pairs.append(dict(mmx=left, glide=right, instructions=aa['instructions'],
            identical_bytes=exact.get(left) == right,
            aligned_reference_layout=aligned[left] is not None,
            complete_linear_decode=aa['complete_linear_decode'] and bb['complete_linear_decode'],
            reference_checks=dict(counts), indirect_transfers=[aa['indirect_transfers'], bb['indirect_transfers']]))
    return dict(scope='Review candidates only; includes runtime/library code. Reference consistency does not prove structure layout, indirect targets, calling ABI or equivalent behavior.',
        eligible=dict(mmx=len(a.records), glide=len(b.records)),
        counts=dict(identical_bytes=len(exact), normalized_candidates=len(normalized),
                    consistent_data_addresses=len(data_map), conflicting_data_addresses=sum(len(v)>1 for v in constraints.values()),
                    reverse_data_collisions=sum(len(v)>1 for v in reverse.values())),
        pairs=sorted(pairs, key=lambda p: p['mmx']),
        data_addresses=[dict(mmx=k,glide=v) for k,v in sorted(data_map.items())],
        data_conflicts=[dict(mmx=k,glide=sorted(v)) for k,v in sorted(constraints.items()) if len(v)>1])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT/'work/render-unification/common-map.json')
    parser.add_argument('--min-instructions', type=int, default=20)
    args = parser.parse_args()
    output = args.output.resolve()
    if not output.is_relative_to((ROOT/'work').resolve()):
        parser.error('binary-derived reports must stay under this project work directory')
    a = Image(ROOT/'game/PODMMX.EXE', ROOT/'work/functions.json', args.min_instructions)
    b = Image(ROOT/'game/PODX3DFX.EXE', ROOT/'work/renderers/glide/functions.json', args.min_instructions)
    result = compare(a, b)
    result['inputs'] = [dict(image=str(i.path.relative_to(ROOT)), sha256=hashlib.sha256(i.path.read_bytes()).hexdigest()) for i in (a,b)]
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(result, indent=2)+'\n')
    print(json.dumps(dict(eligible=result['eligible'], counts=result['counts'], output=str(output)), indent=2))


if __name__ == '__main__':
    main()
