#!/usr/bin/env python3
"""Locate/replay observed original Glide resource entry points read-only.

The trace contains input metadata and fingerprints, never asset payloads.
Decoded content stays in memory; only unambiguous offsets are replayed. The
native fixture uses mocked Glide uploads, not Metal or a unified game engine.
"""
import argparse
import json
import os
from pathlib import Path
import struct
import subprocess

from inspect_scene_resources import decode, fingerprint

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('audit', type=Path)
    parser.add_argument('--game', type=Path, default=ROOT/'game')
    parser.add_argument('--binary', type=Path,
                        default=ROOT/'build/native/src/portable/pod_glide_resource_selftest')
    parser.add_argument('--output', type=Path,
                        default=ROOT/'work/render-unification/resources-replay')
    parser.add_argument('--run', action='store_true')
    args = parser.parse_args()
    if not args.output.resolve().is_relative_to((ROOT/'work').resolve()):
        parser.error('diagnostic outputs must remain under project work/')
    inventory = {}
    for path in args.game.rglob('*'):
        if path.is_file():
            inventory.setdefault(path.name.lower(), []).append(path)
    entries = [entry for line in args.audit.read_text().splitlines()
               if 'resource_entry' in (entry := json.loads(line))]
    cache, located = {}, []
    for entry in entries:
        name = entry['file'].lower()
        if name not in cache:
            paths = inventory.get(name, [])
            cache[name] = (paths[0], decode(paths[0])[0]) if len(paths) == 1 else None
        item = cache[name]
        result = dict(entry, decoded_offsets=[])
        if item:
            path, data = item
            result['path'] = str(path.resolve())
            needle = struct.pack('<I', entry['next_word'])
            start = 0
            while (start := data.find(needle, start)) >= 0:
                if fingerprint(data[start:start+entry['peek_bytes']]) == entry['peek_fnv']:
                    result['decoded_offsets'].append(start)
                start += 1
        located.append(result)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.with_suffix('.offsets.json').write_text(json.dumps(located, indent=2)+'\n')
    results, textures, seen = [], {}, set()
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    if args.run:
        with args.output.with_suffix('.log').open('w') as log:
            for model in located:
                key = (model['file'].lower(), model['name'].lower())
                if model['resource_entry'] == 0x4a0410:
                    textures[key] = model
                    continue
                texture = textures.get(key)
                if not texture or len(texture['decoded_offsets']) != 1 or len(model['decoded_offsets']) != 1:
                    continue
                identity = (key, model['decoded_offsets'][0], model['flags'], model.get('face_attributes'))
                if identity in seen:
                    continue
                seen.add(identity)
                if 'face_attributes' not in model:
                    parser.error('trace lacks the original face-attribute format input; acquire a current trace')
                command = [str(args.binary), str(args.game/'PODX3DFX.EXE'), model['path'],
                           str(texture['decoded_offsets'][0]), str(texture['group']),
                           str(model['decoded_offsets'][0]), str(model['group']),
                           str(model['flags'] & 255), str(model['face_attributes']), model['name']]
                run = subprocess.run(command, env=env, stdout=subprocess.PIPE,
                                     stderr=subprocess.STDOUT, text=True, timeout=15)
                log.write('CASE '+json.dumps(model)+'\n'+run.stdout)
                results.append(dict(file=model['file'], offset=model['decoded_offsets'][0],
                                    exit=run.returncode, command=command))
        args.output.with_suffix('.results.json').write_text(json.dumps(results, indent=2)+'\n')
    print(json.dumps(dict(observed=len(entries), uniquely_located=sum(
        len(entry['decoded_offsets']) == 1 for entry in located), replayed=len(results),
        passed=sum(entry['exit'] == 0 for entry in results),
        scope='Original resource/parser boundary with mocked GPU uploads; not gameplay or visual validation.'), indent=2))
    return int(any(entry['exit'] for entry in results))


if __name__ == '__main__':
    raise SystemExit(main())
