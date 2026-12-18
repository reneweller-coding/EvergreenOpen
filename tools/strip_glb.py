"""Strips a glTF binary (.glb) of a clip library down to the rig and the named animations: the meshes, materials and
images go, and every accessor and buffer view nothing kept refers to. The golfers read only the skeleton and two
clips (Idle_Loop, A_TPose) from Quaternius' libraries; the rest cost megabytes in the APK and a second at the start.

    python tools/strip_glb.py IN.glb OUT.glb Idle_Loop [MORE_NAMES ...]
    python tools/strip_glb.py --list IN.glb        the clips in a file

The nodes keep their order (animation channels and the skin point at them by index).
"""
import json
import struct
import sys


def read_glb(path):
    data = open(path, 'rb').read()
    magic, version, length = struct.unpack_from('<III', data, 0)
    if magic != 0x46546C67 or version != 2:
        sys.exit('%s: not a glTF 2 binary' % path)
    pos, gltf, binary = 12, None, b''
    while pos < length:
        size, kind = struct.unpack_from('<II', data, pos)
        chunk = data[pos + 8:pos + 8 + size]
        if kind == 0x4E4F534A:
            gltf = json.loads(chunk)
        elif kind == 0x004E4942:
            binary = chunk
        pos += 8 + size
    return gltf, binary


def write_glb(path, gltf, binary):
    text = json.dumps(gltf, separators=(',', ':')).encode()
    text += b' ' * (-len(text) % 4)
    binary += b'\0' * (-len(binary) % 4)
    out = struct.pack('<III', 0x46546C67, 2, 12 + 8 + len(text) + (8 + len(binary) if binary else 0))
    out += struct.pack('<II', len(text), 0x4E4F534A) + text
    if binary:
        out += struct.pack('<II', len(binary), 0x004E4942) + binary
    open(path, 'wb').write(out)


def strip(gltf, binary, keep_names):
    anims = [a for a in gltf.get('animations', []) if a.get('name') in keep_names]
    missing = set(keep_names) - {a['name'] for a in anims}
    if missing:
        sys.exit('missing clips: %s' % ', '.join(sorted(missing)))
    used = []   # old accessor indices in the order they are first needed

    def use(i):
        if i not in used:
            used.append(i)
        return i

    for skin in gltf.get('skins', []):
        if 'inverseBindMatrices' in skin:
            use(skin['inverseBindMatrices'])
    for a in anims:
        for s in a['samplers']:
            use(s['input'])
            use(s['output'])
    remap = {old: new for new, old in enumerate(used)}
    views, accessors, blob = [], [], bytearray()
    for old in used:
        acc = dict(gltf['accessors'][old])
        view = gltf['bufferViews'][acc['bufferView']]
        start = view.get('byteOffset', 0)
        blob += b'\0' * (-len(blob) % 4)
        new_view = {'buffer': 0, 'byteOffset': len(blob), 'byteLength': view['byteLength']}
        if 'byteStride' in view:
            new_view['byteStride'] = view['byteStride']
        blob += binary[start:start + view['byteLength']]
        acc['bufferView'] = len(views)
        views.append(new_view)
        accessors.append(acc)
    for skin in gltf.get('skins', []):
        if 'inverseBindMatrices' in skin:
            skin['inverseBindMatrices'] = remap[skin['inverseBindMatrices']]
    for a in anims:
        for s in a['samplers']:
            s['input'], s['output'] = remap[s['input']], remap[s['output']]
    for node in gltf.get('nodes', []):
        node.pop('mesh', None)
    for key in ('meshes', 'materials', 'images', 'textures', 'samplers'):
        gltf.pop(key, None)
    gltf['animations'] = anims
    gltf['accessors'] = accessors
    gltf['bufferViews'] = views
    gltf['buffers'] = [{'byteLength': len(blob)}]
    return gltf, bytes(blob)


def main():
    if len(sys.argv) >= 3 and sys.argv[1] == '--list':
        gltf, _ = read_glb(sys.argv[2])
        for a in gltf.get('animations', []):
            print(a.get('name'))
        return
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    gltf, binary = read_glb(sys.argv[1])
    gltf, binary = strip(gltf, binary, sys.argv[3:])
    write_glb(sys.argv[2], gltf, binary)
    print('%s: %d clips, %d bytes of data' % (sys.argv[2], len(gltf['animations']), len(binary)))


if __name__ == '__main__':
    main()
