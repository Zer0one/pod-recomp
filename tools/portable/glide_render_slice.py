#!/usr/bin/env python3
"""Extract an original Glide drawing path, not a second game engine.

Input lifts are read-only. Binary-derived C and manifests are generated only
under work/. Namespacing, explicit import adapters and defined C memory/IDIV
representations retain the original algorithms and guest calling convention.
The resulting library is not a complete unified standalone renderer.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[2]
EXPECTED = 'c3c2243d919f4ca1508031699f4c47914c573d360aa99de133954458b339c08f'
# Original object drawing includes projection and lighting, not only polygons.
# Callback targets come from the original light constructors at 427C43..427D7D.
LIGHT_CALLBACKS = [0x4DCC76, 0x4DC7C8, 0x4DC8D6, 0x4DCA0A, 0x4DCB2F,
                   0x4DCB7C, 0x4DCC09, 0x4DCCFB, 0x4DCDBE]
LOCAL_TABLES = {'sub_004882B4': (0x488288, 11),
                'sub_004AEE84': (0x4AEE74, 4),
                'sub_004A0DEC': (0x4A0DD4, 6),
                'sub_004A0410': (0x4A03E4, 11),
                'sub_004A0C94': (0x4A0C74, 8),
                'sub_0048D014': (0x48D004, 4)}


def defined_x86_memory(body):
    """Preserve x86 behavior without C alignment/signed-shift UB.

    This changes only the generated C representation, never the original draw
    algorithm. Unaligned constants and a negative IDIV high word were observed
    by UBSan when replaying real MMX geometry through the original Glide clipper.
    """
    for kind, suffix in [('float', 'f32'), ('double', 'f64')]:
        operand = r'((?:[^()]|\([^()]*\))*)'
        target = r'\*\(' + kind + r'\*\)ADDR\(' + operand + r'\)'
        body = re.sub(target + r' = ([^;]+);',
                      lambda m: 'pod_glide_original_store_'+suffix+'('+m[1]+', '+m[2]+');', body)
        body = re.sub(target,
                      lambda m: 'pod_glide_original_load_'+suffix+'('+m[1]+')', body)
        alias = r'\*\(' + kind + r'\*\)&MEM' + ('32' if kind == 'float' else '64') + r'\(' + operand + r'\)'
        body = re.sub(alias + r' = ([^;]+);',
                      lambda m: 'pod_glide_original_store_'+suffix+'('+m[1]+', '+m[2]+');', body)
        body = re.sub(alias, lambda m: 'pod_glide_original_load_'+suffix+'('+m[1]+')', body)
    body = body.replace('((int64_t)(int32_t)edx << 32) | eax',
                        '(int64_t)(((uint64_t)edx << 32) | eax)')
    return body


def extract(roots, destination, profile='primitives'):
    if not destination.resolve().is_relative_to((ROOT/'work').resolve()):
        raise ValueError('generated original code must remain under project work/')
    executable = ROOT/'game/PODX3DFX.EXE'
    if hashlib.sha256(executable.read_bytes()).hexdigest() != EXPECTED:
        raise ValueError('unsupported original Glide image')
    functions = {}
    for path in sorted((ROOT/'work/renderers/glide/gen').glob('recomp_*.c')):
        for match in re.finditer(r'void (sub_[0-9A-F]{8})\(void\) \{.*?(?=\nvoid |\Z)', path.read_text(), re.S):
            functions[match[1]] = match[0].rstrip()+'\n'
    image = json.loads((ROOT/'work/renderers/glide/image.json').read_text())
    if image['sha256'] != EXPECTED:
        raise ValueError('Glide audit and image do not match')
    # Import thunks may tail-dispatch through their IAT slot. Other unresolved
    # indirect transfers are rejected rather than pulling in a second engine.
    import pefile
    pe = pefile.PE(str(executable))
    imports = {i.address: (i.name.decode() if i.name else '#'+str(i.ordinal))
               for library in pe.DIRECTORY_ENTRY_IMPORT for i in library.imports}
    selected, api, tables = set(), {}, []
    # Standard CRT power is an x87 ABI service, not a second copy of Watcom's
    # CRT/FDIV exception machinery. Renderer initialization calls it for exact
    # powers of two; verify those results against the original MMX initializer.
    bindings = {'sub_00490E78':'failure', 'sub_004D0DDA':'pow',
                'sub_00468B78':'allocate', 'sub_0045F7C8':'read',
                'sub_0045F77C':'skip'} if profile == 'objects' else {}
    boundaries=set(bindings)
    pending = ['sub_%08X' % address for address in roots]
    while pending:
        name = pending.pop()
        if name in selected:
            continue
        if name not in functions:
            raise ValueError('missing lifted function '+name)
        selected.add(name)
        if len(selected)>160:
            raise ValueError('closure exceeds a renderer-sized slice; review boundary')
        if name in boundaries:
            continue
        body = functions[name]
        calls = re.findall(r'RECOMP_CALL\((sub_[0-9A-F]+)\)', body)
        tails = ['sub_'+va for va in re.findall(r'RECOMP_ITAIL\(0x([0-9A-F]+)u\)', body)]
        pointer = re.search(r'_itail_tgt = \(uint32_t\)\(MEM32\(0x([0-9A-F]+)\)\)', body)
        imported = pointer and int(pointer[1],16) in imports
        if imported:
            api[name] = dict(iat=int(pointer[1],16), name=imports[int(pointer[1],16)])
        light_dispatch = profile == 'objects' and name == 'sub_004DC780'
        board_dispatch = profile == 'objects' and name == 'sub_004A0410'
        if board_dispatch:
            if body.count('RECOMP_ICALL(MEM32(0x6DAE84))') != 4:
                raise ValueError('texture board-selector dispatch changed')
            pending += ['sub_004A5F54']
        if light_dispatch:
            if body.count('RECOMP_ICALL(MEM32(esi + 0x3C))') != 1:
                raise ValueError('light callback dispatcher changed')
            # Check the constructor evidence as well as the whole-image hash.
            all_code = '\n'.join(functions.values())
            for va in LIGHT_CALLBACKS:
                if not re.search(r'MEM32\(edx \+ 0x3C\) = 0x%08Xu' % va, all_code):
                    raise ValueError('missing original light constructor binding')
            pending += ['sub_%08X' % va for va in LIGHT_CALLBACKS]
        local_table = next(((address,count) for address,count in LOCAL_TABLES.values()
            if re.search(r'_itail_tgt = .*MEM32\([^\n]*0x%X\)' % address,body)),None)
        local_dispatch = profile == 'objects' and local_table is not None
        if local_dispatch:
            address, count = local_table
            raw = pe.get_data(address-pe.OPTIONAL_HEADER.ImageBase, count*4)
            targets = struct.unpack('<'+'I'*count, raw)
            cases = {int(v,16) for v in re.findall(r'case 0x([0-9A-F]+)u:', body)}
            # Watcom shared tails can live beyond the catalogue body's end.
            # Keep them inside the same renderer block's private dispatch.
            foreign = set(targets)-cases
            if any('sub_%08X' % target not in functions for target in foreign):
                raise ValueError('missing original jump-table tail in '+name)
            pending += ['sub_%08X' % target for target in foreign]
            if not any(t['address']==address for t in tables):
                tables.append(dict(address=address, offset=pe.get_offset_from_rva(
                    address-pe.OPTIONAL_HEADER.ImageBase), size=count*4,
                    shared_tails=sorted(foreign)))
        if ('RECOMP_ICALL(' in body and not light_dispatch and not board_dispatch) or (
                'RECOMP_ITAIL(_itail_tgt)' in body and not imported and not local_dispatch):
            raise ValueError('unresolved indirect dispatch in '+name)
        pending += calls+tails
    ordered = sorted(selected)
    # Original self-modifying immediates are already lifted as memory reads by
    # run_lift.py. Preserve their initial bytes in the private renderer too.
    # Executable sections otherwise remain unmapped/unexecuted here.
    for name in ordered:
        if name in api or name in boundaries:
            continue
        for width, literal in re.findall(r'MEM(8|16|32|64)\(0x([0-9A-Fa-f]+)u?\)',functions[name]):
            address,size=int(literal,16),int(width)//8
            section=pe.get_section_by_rva(address-pe.OPTIONAL_HEADER.ImageBase)
            if section is not None and section.Characteristics & 0x20000000:
                if not any(t['address']<=address and address+size<=t['address']+t['size'] for t in tables):
                    tables.append(dict(address=address, offset=pe.get_offset_from_rva(
                        address-pe.OPTIONAL_HEADER.ImageBase), size=size, self_modified_data=True))
    source = ('/* Generated renderer-only slice. Do not redistribute lifted game code. */\n'
              '#define RECOMP_GENERATED_CODE\n#include "recomp_types.h"\n')
    source += ''.join('#define %s pod3dfx_%s\n' % (name,name) for name in ordered)
    source += ''.join('void %s(void);\n' % name for name in ordered)
    source += '\n#include "glide_original_memory.h"\n'
    # Imported thunks form the explicit boundary to the existing Glide service.
    # Original game drawing/clipping statements above that boundary stay intact.
    pointer_masks = {'_grDrawTriangle@12': 7, '_grTexSource@16': 8,
                     '_grAlphaBlendFunction@16': 0, '_grTexCombine@28': 0,
                     '_grConstantColorValue@4': 0, '_guColorCombineFunction@4': 0,
                     '_grChromakeyMode@4': 0, '_grChromakeyValue@4': 0, '_grColorCombine@20': 0,
                     '_grTexDownloadMipMap@16': 8, '_grTexCalcMemRequired@16': 0,
                     '_grTexFilterMode@12': 0, '_grTexMinAddress@4': 0,
                     '_grTexDownloadTable@12': 4, '_grTexClampMode@12': 0,
                     '_grTexMipMapMode@12': 0,
                     '_grSstScreenWidth@0': 0, '_grSstScreenHeight@0': 0}
    for name in ordered:
        if name in boundaries:
            if bindings[name]=='pow':
                source += 'void %s(void) { pod_glide_original_pow(); }\n' % name
            elif bindings[name] in ('allocate','read','skip'):
                source += 'void %s(void) { pod_glide_original_%s(); }\n' % (name,bindings[name])
            else:
                source += 'void %s(void) { pod_glide_original_failure(0x%s); }\n' % (name,name[4:])
        elif name in api:
            symbol = api[name]['name']
            match = re.fullmatch(r'_[A-Za-z0-9]+@(\d+)', symbol)
            if not match or symbol not in pointer_masks:
                raise ValueError('unreviewed import ABI '+symbol)
            count = int(match[1]) // 4
            source += ('void %s(void) { pod_glide_original_import("%s", %u, %u); }\n'
                       % (name, symbol, count, pointer_masks.get(symbol, 0)))
        else:
            body=defined_x86_memory(functions[name])
            if profile=='objects' and name=='sub_00460C84':
                # Observe completed original model loads at the asset boundary.
                # Keep the original parser body unchanged and preserve its ABI.
                body=body.replace('void sub_00460C84(void)',
                                  'static void pod_glide_model_parse(void)',1)
                body += ('\nvoid sub_00460C84(void) { uint32_t name=g_edx; '
                         'pod_glide_model_parse(); '
                         'pod_glide_original_model_record(g_eax,name); }\n')
            source += body+'\n'
    source += '\nrecomp_func_t pod_glide_original_lookup(uint32_t va) {\n switch(va) {\n'
    source += ''.join(' case 0x%s: return %s;\n' % (name[4:],name) for name in ordered)
    source += ' default: return NULL;\n }\n}\n'
    checksum = 14695981039346656037
    for byte in executable.read_bytes():
        checksum = ((checksum ^ byte) * 1099511628211) & ((1 << 64)-1)
    metadata = ('/* Generated identity only, no original game data. */\n'
                '#define POD_GLIDE_IMAGE_BASE 0x%Xu\n'
                '#define POD_GLIDE_IMAGE_SPAN 0x%Xu\n'
                '#define POD_GLIDE_IMAGE_SIZE %uu\n'
                '#define POD_GLIDE_IMAGE_FNV UINT64_C(0x%016X)\n'
                % (pe.OPTIONAL_HEADER.ImageBase, pe.OPTIONAL_HEADER.SizeOfImage,
                   executable.stat().st_size, checksum))
    metadata += '#define POD_GLIDE_DATA_RANGES %uu\n' % len(tables)
    metadata += ('static const struct { unsigned address,offset,size; } '
                 'pod_glide_data_ranges[] = {\n')
    metadata += ''.join(' {0x%Xu,0x%Xu,%uu},\n' % (
        t['address'], t['offset'], t['size']) for t in tables) or ' {0,0,0},\n'
    metadata += '};\n'
    destination.mkdir(parents=True,exist_ok=True)
    (destination/'glide_renderer_identity.h').write_text(metadata)
    output = destination/'glide_renderer_slice.c'
    if not output.exists() or output.read_text()!=source:
        output.write_text(source)
    manifest = dict(image_sha256=EXPECTED, profile=profile, roots=roots, functions=ordered,
        service_boundaries=sorted(boundaries & selected), code_data_ranges=tables,
        service_binding_kinds={name:kind for name,kind in bindings.items() if name in selected},
        light_callbacks=LIGHT_CALLBACKS if profile=='objects' else [],
        asset_observer='completed model loads at 00460C84' if profile=='objects' else None,
        imports=api, function_count=len(selected),
        c_representation_fixes=['unaligned float/double loads and stores via memcpy', 'IDIV high-word assembly via unsigned shift'], source_sha256=hashlib.sha256(source.encode()).hexdigest(),
        status='Renderer-only slice with isolated data/import adapters. Standalone scene/resource/lifecycle integration remains pending.')
    (destination/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    return manifest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root',action='append',type=lambda x:int(x,0))
    parser.add_argument('--profile', choices=('primitives','objects'), default='primitives')
    parser.add_argument('--output',type=Path)
    args = parser.parse_args()
    try:
        roots = ([0x4267F0,0x4268F8,0x4274D4,0x499560,0x499718,0x457048,0x456F2C,
                  0x460C84,0x4A0E48,0x49FDF4,0x4A0410,0x464E4C,0x464BD0,
                  0x463F60,0x45E93C,0x48D014,0x48E32C,0x497E60,
                  0x49845C,0x4CCD78,0x4A1354,0x4A14A8,
                  0x4A25AC] if args.profile=='objects'
                 else [0x486544,0x499560])
        destination = args.output or ROOT/'work/render-unification'/(
            'glide-object-block' if args.profile=='objects' else 'glide-slice')
        result = extract(args.root or roots,destination,args.profile)
    except ValueError as error:
        parser.error(str(error))
    print(json.dumps(dict(functions=result['function_count'],imports=[v['name'] for v in result['imports'].values()],status=result['status']),indent=2))


if __name__ == '__main__':
    main()
