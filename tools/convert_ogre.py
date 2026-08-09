#!/usr/bin/env python3
"""
convert_ogre.py — OGRE XML -> Mesh Chunk Format (MCF)
=====================================================
Pipeline:  .mesh/.skeleton (binary, OGRE 1.x or 14.x)
               -> OgreXMLConverter -> .mesh.xml/.skeleton.xml
               -> this script      -> .mcf / .mcs / .mca

The OGRE XML schema is identical for old (1.10) and new (14.x) OGRE, so one
parser handles both. Skeleton keyframes are stored as the FINAL local pose
(rest ∘ delta), exactly like OGRE's runtime applyToNode.

Usage:
    python3 convert_ogre.py mesh.xml <out_base> [--skeleton skeleton.xml] [--no-detail-uv]
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mcf
from mcf import (Writer, MCF_MESH_MAGIC, MCF_SKEL_MAGIC, MCF_ANIM_MAGIC,
                 CHUNK_MATS, CHUNK_VDCL, CHUNK_VBUF, CHUNK_SURF, CHUNK_IDXS,
                 CHUNK_SKIN, CHUNK_SKLI, CHUNK_BONE, CHUNK_INFO, CHUNK_CHAN,
                 CHUNK_KEYS,
                 MCFS_POSITION, MCFS_NORMAL, MCFS_TEXCOORD,
                 MCFT_FLOAT2, MCFT_FLOAT3, MCFT_UBYTE4, MCFT_FLOAT4,
                 MCFSURF_SKINNED, TYPE_SIZE)
import glob
import re

# ──────────────────────────────────────────────────────────────────────────
# OGRE XML parser (schema-compatible with OGRE 1.10 .. 14.x)
# ──────────────────────────────────────────────────────────────────────────
import math
import xml.etree.ElementTree as ET


def parse_mesh(path):
    submeshes = []
    shared = {'positions': [], 'normals': [], 'uvs': [], 'assign': []}
    cur = None
    container = None
    inside_submesh = False
    for event, elem in ET.iterparse(path, events=('start', 'end')):
        tag = elem.tag
        if event == 'start':
            if tag == 'submesh':
                cur = {
                    'indices': [],
                    'positions': [], 'normals': [], 'uvs': [], 'assign': [],
                    'material': elem.get('material') or '',
                    'useshared': elem.get('usesharedvertices') == 'true',
                    'use32bit': elem.get('use32bitindexes') == 'true',
                }
                submeshes.append(cur)
                container = cur
                inside_submesh = True
            elif tag == 'sharedgeometry':
                container = shared
                inside_submesh = False
            continue

        if tag == 'face' and cur is not None:
            cur['indices'].append((int(elem.get('v1')), int(elem.get('v2')), int(elem.get('v3'))))
        elif tag == 'position' and container is not None:
            container['positions'].append(
                (float(elem.get('x')), float(elem.get('y')), float(elem.get('z'))))
        elif tag == 'normal' and container is not None:
            container['normals'].append(
                (float(elem.get('x')), float(elem.get('y')), float(elem.get('z'))))
        elif tag == 'texcoord' and container is not None:
            container['uvs'].append(
                (float(elem.get('u')), float(elem.get('v'))))
        elif tag == 'vertexboneassignment':
            target = cur if inside_submesh else shared
            if target is not None:
                target['assign'].append(
                    (int(elem.get('vertexindex')), int(elem.get('boneindex')),
                     float(elem.get('weight'))))
        if tag in ('face', 'vertex', 'vertexbuffer', 'boneassignments',
                   'submesh', 'sharedgeometry', 'geometry'):
            elem.clear()
    return submeshes, shared


# ──────────────────────────────────────────────────────────────────────────
# OGRE .material script parser (minimal - just enough to resolve a
# submesh's material name to its diffuse texture filename)
# ──────────────────────────────────────────────────────────────────────────
def parse_ogre_materials(paths):
    """Returns {materialName: diffuseTextureFilename}. Scans each .material
    file's top-level `material NAME { ... }` blocks and takes the first
    `texture <file>` line found inside (Sinbad's own materials, and most
    simple OGRE assets, only ever have the one diffuseMap texture_unit -
    good enough for CHUNK_MATS's basic albedo slot; normal/specular maps
    aren't captured by this pass)."""
    materials = {}
    name_re = re.compile(r'^\s*material\s+(\S+)')
    texture_re = re.compile(r'^\s*texture\s+(\S+)')
    for path in paths:
        try:
            with open(path, 'r', encoding='utf-8', errors='replace') as f:
                text = f.read()
        except OSError:
            continue
        cur_name = None
        cur_texture = None
        depth = 0
        entered = False
        for line in text.splitlines():
            stripped = line.strip()
            if stripped.startswith('//'):
                continue
            m = name_re.match(line)
            if m and depth == 0 and cur_name is None:
                cur_name = m.group(1)
                cur_texture = None
                entered = False
            if cur_name is not None and cur_texture is None:
                tm = texture_re.match(line)
                if tm:
                    cur_texture = tm.group(1)
            depth += stripped.count('{') - stripped.count('}')
            if depth > 0:
                entered = True
            if entered and depth <= 0 and cur_name is not None:
                materials[cur_name] = cur_texture or ''
                cur_name = None
    return materials


def find_material_files(mesh_path):
    return sorted(glob.glob(os.path.join(os.path.dirname(os.path.abspath(mesh_path)) or '.', '*.material')))


def quat_from_angle_axis(angle, axis):
    x, y, z = axis
    n = math.sqrt(x * x + y * y + z * z)
    if n < 1e-12:
        return (0.0, 0.0, 0.0, 1.0)
    x, y, z = x / n, y / n, z / n
    half = angle * 0.5
    s = math.sin(half)
    return (x * s, y * s, z * s, math.cos(half))


def quat_mul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (
        aw * bx + ax * bw + ay * bz - az * by,
        aw * by - ax * bz + ay * bw + az * bx,
        aw * bz + ax * by - ay * bx + az * bw,
        aw * bw - ax * bx - ay * by - az * bz,
    )


def mat4_inv(m):
    a = [[m[0], m[4], m[8]],
         [m[1], m[5], m[9]],
         [m[2], m[6], m[10]]]
    det = (a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1])
           - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0])
           + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]))
    if abs(det) < 1e-12:
        return None
    inv = 1.0 / det
    lin = [
        (a[1][1] * a[2][2] - a[1][2] * a[2][1]) * inv,
        (a[0][2] * a[2][1] - a[0][1] * a[2][2]) * inv,
        (a[0][1] * a[1][2] - a[0][2] * a[1][1]) * inv,
        (a[1][2] * a[2][0] - a[1][0] * a[2][2]) * inv,
        (a[0][0] * a[2][2] - a[0][2] * a[2][0]) * inv,
        (a[0][2] * a[1][0] - a[0][0] * a[1][2]) * inv,
        (a[1][0] * a[2][1] - a[1][1] * a[2][0]) * inv,
        (a[0][1] * a[2][0] - a[0][0] * a[2][1]) * inv,
        (a[0][0] * a[1][1] - a[0][1] * a[1][0]) * inv,
    ]
    t = (m[12], m[13], m[14])
    nt = (-(lin[0] * t[0] + lin[1] * t[1] + lin[2] * t[2]),
          -(lin[3] * t[0] + lin[4] * t[1] + lin[5] * t[2]),
          -(lin[6] * t[0] + lin[7] * t[1] + lin[8] * t[2]))
    return [
        lin[0], lin[3], lin[6], 0,
        lin[1], lin[4], lin[7], 0,
        lin[2], lin[5], lin[8], 0,
        nt[0], nt[1], nt[2], 1,
    ]


def compose_mat4(t, q, s):
    x, y, z, w = q
    xx, yy, zz = x * x, y * y, z * z
    xy, xz, yz = x * y, x * z, y * z
    wx, wy, wz = w * x, w * y, w * z
    rot = [
        1 - 2 * (yy + zz), 2 * (xy + wz), 2 * (xz - wy), 0,
        2 * (xy - wz), 1 - 2 * (xx + zz), 2 * (yz + wx), 0,
        2 * (xz + wy), 2 * (yz - wx), 1 - 2 * (xx + yy), 0,
        0, 0, 0, 1,
    ]
    m = [0.0] * 16
    for col in range(3):
        m[col * 4 + 0] = rot[col * 4 + 0] * s[0]
        m[col * 4 + 1] = rot[col * 4 + 1] * s[1]
        m[col * 4 + 2] = rot[col * 4 + 2] * s[2]
        m[col * 4 + 3] = rot[col * 4 + 3]
    m[12], m[13], m[14], m[15] = t[0], t[1], t[2], 1.0
    return m


def mat4_mul(a, b):
    out = [0.0] * 16
    for c in range(4):
        for r in range(4):
            out[c * 4 + r] = (
                a[0 * 4 + r] * b[c * 4 + 0] +
                a[1 * 4 + r] * b[c * 4 + 1] +
                a[2 * 4 + r] * b[c * 4 + 2] +
                a[3 * 4 + r] * b[c * 4 + 3])
    return out


def parse_skeleton(path):
    bones = []
    bones_by_id = {}
    hierarchy = []
    animations = []
    cur_anim = None
    cur_track = None
    cur_key = None
    cur_bone = None
    ctx = None
    for event, elem in ET.iterparse(path, events=('start', 'end')):
        tag = elem.tag
        if event == 'start':
            if tag == 'bone':
                ctx = 'bone'
                # OGRE 1.10 writes id="N"; OGRE 14.x omits id (index = doc order)
                bid = elem.get('id')
                cur_bone = {
                    'id': int(bid) if bid is not None else len(bones),
                    'name': elem.get('name'),
                    'position': (0.0, 0.0, 0.0),
                    'rotation': (0.0, (1.0, 0.0, 0.0)),
                    'scale': (1.0, 1.0, 1.0),
                }
                bones_by_id[cur_bone['id']] = cur_bone
                bones.append(cur_bone)
            elif tag == 'boneparent':
                hierarchy.append((elem.get('bone'), elem.get('parent')))
            elif tag == 'animation':
                cur_anim = {'name': elem.get('name'),
                            'length': float(elem.get('length')), 'tracks': []}
                animations.append(cur_anim)
            elif tag == 'track':
                cur_track = {'bone': elem.get('bone'), 'keyframes': []}
                if cur_anim is not None:
                    cur_anim['tracks'].append(cur_track)
            elif tag == 'keyframe':
                ctx = 'keyframe'
                cur_key = {'time': float(elem.get('time')),
                           'translate': None, 'rotate': None, 'scale': None}
                if cur_track is not None:
                    cur_track['keyframes'].append(cur_key)
        else:
            if tag == 'bone':
                ctx = None
            elif tag == 'keyframe':
                ctx = None
            elif tag == 'position' and cur_bone is not None and ctx == 'bone':
                cur_bone['position'] = (
                    float(elem.get('x')), float(elem.get('y')), float(elem.get('z')))
            elif tag in ('rotation', 'rotate'):
                angle = float(elem.get('angle'))
                axis = elem.find('axis')
                a = (1.0, 0.0, 0.0) if axis is None else (
                    float(axis.get('x')), float(axis.get('y')), float(axis.get('z')))
                if ctx == 'bone' and cur_bone is not None:
                    cur_bone['rotation'] = (angle, a)
                elif ctx == 'keyframe' and cur_key is not None:
                    cur_key['rotate'] = (angle, a)
            elif tag == 'scale':
                v = (float(elem.get('x')), float(elem.get('y')), float(elem.get('z')))
                if ctx == 'bone' and cur_bone is not None:
                    cur_bone['scale'] = v
                elif ctx == 'keyframe' and cur_key is not None:
                    cur_key['scale'] = v
            elif tag == 'translate' and ctx == 'keyframe' and cur_key is not None:
                cur_key['translate'] = (
                    float(elem.get('x')), float(elem.get('y')), float(elem.get('z')))
            if tag in ('bone', 'keyframe', 'track', 'animation', 'bones',
                       'bonehierarchy', 'animations', 'tracks'):
                elem.clear()
    return bones, hierarchy, animations


# ──────────────────────────────────────────────────────────────────────────
# MCF building
# ──────────────────────────────────────────────────────────────────────────
def combine_bone_weights(assign, vcount):
    joints = [[0, 0, 0, 0] for _ in range(vcount)]
    weights = [[0.0, 0.0, 0.0, 0.0] for _ in range(vcount)]
    for (v, b, w) in assign:
        if 0 <= v < vcount:
            row = weights[v]
            mi = min(range(4), key=lambda i: row[i])
            if w > row[mi]:
                row[mi] = w
                joints[v][mi] = b
    for i in range(vcount):
        s = sum(weights[i])
        if s > 0:
            weights[i] = [x / s for x in weights[i]]
    return joints, weights


def build_mats(names):
    """names: list of material names (one per submesh, index = mat_index).
    v2.00: name-only slot table - real color/texture data belongs in the
    sibling "<out_base>.materials.json" (Aurora::Scene::MaterialSerializer),
    not in the .mcf itself."""
    w = Writer()
    w.u32(len(names))
    for i, name in enumerate(names):
        w.cstr(name or ("material%d" % i))
    return w.bytes()


def build_vdcl(detail_uv):
    elements = []
    off = 0

    def add(sem, typ, idx):
        nonlocal off
        elements.append((sem, typ, 0, idx, off))
        off += TYPE_SIZE[typ]

    add(MCFS_POSITION, MCFT_FLOAT3, 0)
    add(MCFS_NORMAL, MCFT_FLOAT3, 0)
    add(MCFS_TEXCOORD, MCFT_FLOAT2, 0)
    if detail_uv:
        add(MCFS_TEXCOORD, MCFT_FLOAT2, 1)
    w = Writer()
    w.u32(len(elements))
    for (sem, typ, buf, idx, offs) in elements:
        w.u8(sem); w.u8(typ); w.u8(buf); w.u8(idx); w.u16(offs)
    return w.bytes(), off


def build_surf(sm, shared, mat_index, stride, detail_uv, has_skeleton):
    src = shared if sm['useshared'] else sm
    vcount = len(src['positions'])
    skinned = has_skeleton and len(src['assign']) > 0

    w = Writer()
    w.u32(mat_index)
    w.u32(MCFSURF_SKINNED if skinned else 0)

    # VBUF (nested)
    vb = Writer()
    vb.u8(0); vb.raw(b'\x00\x00\x00')
    vb.u32(vcount); vb.u32(stride)
    for i in range(vcount):
        p = src['positions'][i]
        vb.f32(p[0]); vb.f32(p[1]); vb.f32(p[2])
        n = src['normals'][i]
        vb.f32(n[0]); vb.f32(n[1]); vb.f32(n[2])
        uv = src['uvs'][i] if src['uvs'] else (0.0, 0.0)
        vb.f32(uv[0]); vb.f32(uv[1])
        if detail_uv:
            vb.f32(0.0); vb.f32(0.0)
    w.raw(mcf.chunk_bytes(CHUNK_VBUF, vb.bytes()))

    # IDXS
    flat = []
    for (a, b, c) in sm['indices']:
        flat += [a, b, c]
    if vcount < 65536:
        idx_data = b''.join(struct_pack_u16(x) for x in flat)
        idx_size = 2
    else:
        idx_data = b''.join(struct_pack_u32(x) for x in flat)
        idx_size = 4
    idw = Writer()
    idw.u8(idx_size); idw.raw(b'\x00\x00\x00')
    idw.u32(len(flat)); idw.raw(idx_data)
    w.raw(mcf.chunk_bytes(CHUNK_IDXS, idw.bytes()))

    # SKIN (only if this surface actually has bone assignments - a static
    # mesh converted with no skeleton shouldn't carry an all-zero skin chunk
    # or claim MCFSURF_SKINNED)
    if skinned:
        joints, weights = combine_bone_weights(src['assign'], vcount)
        sk = Writer()
        sk.u32(vcount)
        for i in range(vcount):
            sk.u8(joints[i][0]); sk.u8(joints[i][1]); sk.u8(joints[i][2]); sk.u8(joints[i][3])
            sk.f32(weights[i][0]); sk.f32(weights[i][1])
            sk.f32(weights[i][2]); sk.f32(weights[i][3])
        w.raw(mcf.chunk_bytes(CHUNK_SKIN, sk.bytes()))

    return w.bytes()


def struct_pack_u16(v): return __import__('struct').pack('<H', v & 0xFFFF)
def struct_pack_u32(v): return __import__('struct').pack('<I', v & 0xFFFFFFFF)


def write_mcf(mesh_path, out_base, detail_uv, has_skeleton):
    print(f"Parsing mesh: {mesh_path}")
    submeshes, shared = parse_mesh(mesh_path)

    # Resolve each submesh's material name (already captured by parse_mesh
    # from <submesh material="...">) against every *.material script sitting
    # next to the mesh - CHUNK_MATS only ships the names (v2.00), so this is
    # now purely a printed hint for hand-authoring the sibling
    # "<out_base>.materials.json" (Aurora::Scene::MaterialSerializer), not
    # something embedded in the .mcf itself.
    material_files = find_material_files(mesh_path)
    resolved = parse_ogre_materials(material_files)
    mat_names = [sm['material'] for sm in submeshes]
    if material_files:
        resolved_count = sum(1 for name in mat_names if resolved.get(name))
        print(f"  materials: {len(material_files)} script(s) found, "
              f"{resolved_count} / {len(mat_names)} submesh material(s) resolved to a texture "
              f"(add these to {out_base}.materials.json yourself - MCF no longer carries them)")
        for name in sorted(set(mat_names)):
            tex = resolved.get(name)
            if tex:
                print(f"    '{name}' -> {tex}")

    w = Writer()
    w.header(MCF_MESH_MAGIC)
    w.chunk(CHUNK_MATS, build_mats(mat_names))
    vdcl, stride = build_vdcl(detail_uv)
    w.chunk(CHUNK_VDCL, vdcl)

    for i, sm in enumerate(submeshes):
        src = shared if sm['useshared'] else sm
        print(f"  surface {i}: {len(src['positions'])} verts, "
              f"{len(sm['indices'])} tris, {len(src['assign'])} bone assigns")
        w.chunk(CHUNK_SURF, build_surf(sm, shared, i, stride, detail_uv, has_skeleton))

    if has_skeleton:
        w.chunk(CHUNK_SKLI, (os.path.basename(out_base) + '.mcs').encode() + b'\x00')

    out = out_base + '.mcf'
    with open(out, 'wb') as f:
        f.write(w.bytes())
    print(f"Wrote {out} ({len(w.bytes())} bytes, {len(submeshes)} surfaces, stride={stride})")


def write_mcs(skeleton_path, out_base):
    print(f"Parsing skeleton: {skeleton_path}")
    bones, hierarchy, _ = parse_skeleton(skeleton_path)

    parent_map = {c: p for (c, p) in hierarchy}
    name_to_idx = {b['name']: i for i, b in enumerate(bones)}
    children = {i: [] for i in range(len(bones))}
    for c, p in hierarchy:
        if c in name_to_idx and p in name_to_idx:
            children[name_to_idx[p]].append(name_to_idx[c])

    root = 0
    for i, b in enumerate(bones):
        if b['name'] not in parent_map:
            root = i
            break

    world = {}

    def comp(i, pw):
        b = bones[i]
        q = quat_from_angle_axis(b['rotation'][0], b['rotation'][1])
        loc = compose_mat4(b['position'], q, b['scale'])
        wm = mat4_mul(pw, loc) if pw is not None else loc
        world[i] = wm
        for c in children[i]:
            comp(c, wm)

    comp(root, None)

    bw = Writer()
    bw.u32(len(bones))
    for i, b in enumerate(bones):
        bw.cstr(b['name'])
        bw.s32(name_to_idx[parent_map[b['name']]] if b['name'] in parent_map else -1)
        q = quat_from_angle_axis(b['rotation'][0], b['rotation'][1])
        local = compose_mat4(b['position'], q, b['scale'])
        for v in local:
            bw.f32(v)
        inv = mat4_inv(world[i])
        if inv is None:
            inv = [1.0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
        for v in inv:
            bw.f32(v)

    w = Writer()
    w.header(MCF_SKEL_MAGIC)
    w.chunk(CHUNK_BONE, bw.bytes())

    out = out_base + '.mcs'
    with open(out, 'wb') as f:
        f.write(w.bytes())
    print(f"Wrote {out} ({len(w.bytes())} bytes, {len(bones)} bones, root={bones[root]['name']})")


def write_mca(skeleton_path, out_base):
    print(f"Parsing animations: {skeleton_path}")
    bones, _, anims = parse_skeleton(skeleton_path)

    rest_pos = {b['name']: b['position'] for b in bones}
    rest_quat = {b['name']: quat_from_angle_axis(b['rotation'][0], b['rotation'][1]) for b in bones}
    rest_scale = {b['name']: b['scale'] for b in bones}

    n = 0
    for a in anims:
        channels = [tr for tr in a['tracks'] if tr['keyframes']]
        w = Writer()
        w.header(MCF_ANIM_MAGIC)
        info = Writer()
        info.cstr(a['name'])
        info.f32(a['length']); info.f32(30.0); info.u32(len(channels))
        w.chunk(CHUNK_INFO, info.bytes())
        for tr in channels:
            bone = tr['bone']
            cw = Writer()
            cw.cstr(bone)
            cw.u32(len(tr['keyframes']))
            kw = Writer()
            for k in tr['keyframes']:
                kw.f32(k['time'])
                if k['translate'] is not None:
                    d = k['translate']
                    p = (rest_pos[bone][0] + d[0], rest_pos[bone][1] + d[1], rest_pos[bone][2] + d[2])
                else:
                    p = rest_pos[bone]
                kw.f32(p[0]); kw.f32(p[1]); kw.f32(p[2])
                if k['rotate'] is not None:
                    ang, ax = k['rotate']
                    q = quat_mul(rest_quat[bone], quat_from_angle_axis(ang, ax))
                else:
                    q = rest_quat[bone]
                kw.f32(q[0]); kw.f32(q[1]); kw.f32(q[2]); kw.f32(q[3])
                if k['scale'] is not None:
                    d = k['scale']
                    s = (rest_scale[bone][0] * d[0], rest_scale[bone][1] * d[1], rest_scale[bone][2] * d[2])
                else:
                    s = rest_scale[bone]
                kw.f32(s[0]); kw.f32(s[1]); kw.f32(s[2])
            cw.chunk(CHUNK_KEYS, kw.bytes())
            w.chunk(CHUNK_CHAN, cw.bytes())
        fname = "%s_%s.mca" % (out_base, a['name'])
        with open(fname, 'wb') as f:
            f.write(w.bytes())
        n += 1
    print(f"Wrote {n} .mca files to {out_base}_*.mca")


def main():
    ap = argparse.ArgumentParser(description='OGRE XML -> MCF')
    ap.add_argument('mesh', help='input .mesh.xml')
    ap.add_argument('out_base', help='output base path (no extension)')
    ap.add_argument('--skeleton', default=None,
                    help='input .skeleton.xml (omit for a static, non-skinned mesh)')
    ap.add_argument('--no-detail-uv', action='store_true',
                    help='omit the extra detail UV1 channel')
    args = ap.parse_args()

    detail_uv = not args.no_detail_uv
    has_skeleton = bool(args.skeleton)
    write_mcf(args.mesh, args.out_base, detail_uv, has_skeleton)
    if has_skeleton:
        write_mcs(args.skeleton, args.out_base)
        write_mca(args.skeleton, args.out_base)


if __name__ == '__main__':
    main()
