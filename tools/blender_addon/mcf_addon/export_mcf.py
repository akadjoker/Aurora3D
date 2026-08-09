# ##### BEGIN GPL LICENSE BLOCK #####
#  MCF Mesh Chunk Format — exporter (.mcf + .mcs + .mca)
#  Part of the MCF Blender addon.
#
#  Exports the active mesh object to:
#    name.mcf             geometry + materials (+ SKIN + SKLI if armature)
#    name.mcs             skeleton (bones + bind pose), if armature modifier
#    name_<clip>.mca      one file per animation clip, if armature
# ##### END GPL LICENSE BLOCK #####

import math
import os
import re

import bpy
import mathutils

from . import mcf_format as mcf


# ──────────────────────────────────────────────────────────────────────────
# Z-up (Blender) -> Y-up (OGRE) conversion  (inverse of the importer)
# ──────────────────────────────────────────────────────────────────────────
def conv_pos_out(p):
    # Blender (x, y, z) Z-up -> OGRE (x, y, z) Y-up
    return (p[0], p[2], -p[1])


def conv_quat_out(q):
    # mathutils.Quaternion (w, x, y, z) -> OGRE (x, y, z, w)
    return (q.x, q.z, -q.y, q.w)


def quat_mul(a, b):
    # Grassmann product of two mathutils.Quaternion (w,x,y,z).
    # mathutils' `*` on Quaternions is NOT Grassmann (element-wise), so manual.
    w1, x1, y1, z1 = a
    w2, x2, y2, z2 = b
    return mathutils.Quaternion((
        w1 * w2 - x1 * x2 - y1 * y2 - z1 * z2,
        w1 * x2 + x1 * w2 + y1 * z2 - z1 * y2,
        w1 * y2 - x1 * z2 + y1 * w2 + z1 * x2,
        w1 * z2 + x1 * y2 - y1 * x2 + z1 * w2,
    ))


def conv_normal_out(n):
    return (n[0], n[2], -n[1])


# ──────────────────────────────────────────────────────────────────────────
# Column-major matrix helpers (matching convert_ogre.py / the .mcs format)
# ──────────────────────────────────────────────────────────────────────────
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
    for c in range(3):
        m[c * 4 + 0] = rot[c * 4 + 0] * s[0]
        m[c * 4 + 1] = rot[c * 4 + 1] * s[1]
        m[c * 4 + 2] = rot[c * 4 + 2] * s[2]
        m[c * 4 + 3] = rot[c * 4 + 3]
    m[12], m[13], m[14], m[15] = t[0], t[1], t[2], 1.0
    return m


def mat4_mul(a, b):
    out = [0.0] * 16
    for c in range(4):
        for r in range(4):
            out[c * 4 + r] = (a[0 * 4 + r] * b[c * 4 + 0] +
                              a[1 * 4 + r] * b[c * 4 + 1] +
                              a[2 * 4 + r] * b[c * 4 + 2] +
                              a[3 * 4 + r] * b[c * 4 + 3])
    return out


def mat4_inv(m):
    a = [[m[0], m[4], m[8]],
         [m[1], m[5], m[9]],
         [m[2], m[6], m[10]]]
    det = (a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1])
           - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0])
           + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]))
    if abs(det) < 1e-12:
        return [1.0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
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


# ──────────────────────────────────────────────────────────────────────────
# Mesh (.mcf)
# ──────────────────────────────────────────────────────────────────────────
def _material_props(mat):
    base = (0.65, 0.65, 0.65)
    met, rough = 0.0, 1.0
    if mat is not None and mat.node_tree is not None:
        bsdf = mat.node_tree.nodes.get("Principled BSDF")
        if bsdf is not None:
            base = tuple(bsdf.inputs["Base Color"].default_value[:3])
            met = bsdf.inputs["Metallic"].default_value
            rough = bsdf.inputs["Roughness"].default_value
    return base, met, rough


def _gather_mesh(mesh_obj, arm_obj, bone_idx):
    """Export per-loop vertices so UVs/normals are exact."""
    mesh = mesh_obj.data
    if hasattr(mesh, 'calc_loop_triangles'):
        mesh.calc_loop_triangles()
    if hasattr(mesh, 'calc_normals_split'):
        mesh.calc_normals_split()
    elif hasattr(mesh, 'calc_normals'):
        mesh.calc_normals()

    uv_layer = mesh.uv_layers[0] if mesh.uv_layers else None
    has_uv = uv_layer is not None

    verts, normals, uvs, skin = [], [], [], []
    for loop in mesh.loops:
        vi = loop.vertex_index
        v = mesh.vertices[vi]
        verts.append(conv_pos_out(v.co))
        n = loop.normal
        if n.length_squared < 1e-8:
            n = v.normal
        normals.append(conv_normal_out(n))
        if has_uv:
            uvs.append(tuple(uv_layer.data[loop.index].uv))
        # skin for this loop's source vertex
        if arm_obj is not None:
            j, wv = _vertex_skin(mesh_obj, vi, bone_idx)
            skin.append((j, wv))

    indices = []
    for lt in mesh.loop_triangles:
        indices += [lt.loops[0], lt.loops[1], lt.loops[2]]

    return verts, normals, uvs, indices, skin, has_uv


def _vertex_skin(mesh_obj, vi, bone_idx):
    weights = []
    for g in mesh_obj.vertex_groups:
        if g.name not in bone_idx:
            continue
        try:
            w = g.weight(vi)
        except RuntimeError:
            w = 0.0
        if w > 0.0:
            weights.append((bone_idx[g.name], w))
    weights.sort(key=lambda x: -x[1])
    weights = weights[:4]
    total = sum(w for _, w in weights)
    if total > 0.0:
        weights = [(j, w / total) for j, w in weights]
    j = [0, 0, 0, 0]
    wv = [0.0, 0.0, 0.0, 0.0]
    for k, (jj, ww) in enumerate(weights):
        j[k] = jj
        wv[k] = ww
    return j, wv


def _material_textures(mat):
    """Collect existing textures from the material node tree.
    Returns [(type, uvSet, scale, path)] with at most one per type."""
    texs = []
    if mat is None or mat.node_tree is None:
        return texs
    for node in mat.node_tree.nodes:
        if node.type != 'TEX_IMAGE' or node.image is None:
            continue
        tex_type = None
        for out in node.outputs:
            if out.type != 'RGBA':
                continue
            for link in out.links:
                sn = link.to_socket.name.lower()
                if 'base color' in sn or 'albedo' in sn or sn == 'color':
                    tex_type = 0
                elif 'normal' in sn:
                    tex_type = 1
                elif 'emission' in sn or 'emit' in sn:
                    tex_type = 4
                elif 'detail' in sn:
                    tex_type = 2
        if tex_type is None:
            tex_type = 0
        if any(t == tex_type for (t, _, _, _) in texs):
            continue
        path = node.image.filepath or node.image.name
        texs.append((tex_type, 0, 1.0, path))
    return texs


def write_mcf(filepath, mesh_obj, arm_obj, bone_idx, skli_name):
    verts, normals, uvs, indices, skin, has_uv = _gather_mesh(mesh_obj, arm_obj, bone_idx)

    if len(verts) >= 65536:
        idx_size = 4
    else:
        idx_size = 2

    # VDCL
    vdcl = [(mcf.MCFS_POSITION, mcf.MCFT_FLOAT3, 0, 0, 0),
            (mcf.MCFS_NORMAL, mcf.MCFT_FLOAT3, 0, 0, 12)]
    stride = 24
    if has_uv:
        vdcl.append((mcf.MCFS_TEXCOORD, mcf.MCFT_FLOAT2, 0, 0, 24))
        stride = 32

    w = mcf.Writer()
    w.header(mcf.MCF_MESH_MAGIC)

    # MATS - name-only (v2.00): real color/texture data belongs in the
    # sibling "<mesh>.materials.json" (Aurora::Scene::MaterialSerializer),
    # not in the mesh file. _material_props/_material_textures below are
    # kept only to print a hint for hand-authoring that file.
    mat = mesh_obj.data.materials[0] if mesh_obj.data.materials else None
    mat_name = mat.name if mat else (mesh_obj.name or "Material")
    base, met, rough = _material_props(mat)
    texs = _material_textures(mat)
    if mat is not None:
        tex_hint = ", ".join("type=%d:%s" % (t, path) for (t, _, _, path) in texs) or "no textures"
        print("  material '%s': base=%.2f,%.2f,%.2f metallic=%.2f roughness=%.2f (%s) "
              "- add this to %s.materials.json yourself, MCF no longer carries it"
              % (mat_name, base[0], base[1], base[2], met, rough, tex_hint, "<out>"))
    mw = mcf.Writer()
    mw.u32(1)
    mw.cstr(mat_name)
    w.chunk(mcf.CHUNK_MATS, mw.bytes())

    # VDCL
    vw = mcf.Writer()
    vw.u32(len(vdcl))
    for (sem, typ, buf, idx, off) in vdcl:
        vw.u8(sem); vw.u8(typ); vw.u8(buf); vw.u8(idx); vw.u16(off)
    w.chunk(mcf.CHUNK_VDCL, vw.bytes())

    # SURF
    flags = mcf.MCFSURF_SKINNED if (arm_obj is not None and skin) else 0
    sw = mcf.Writer()
    sw.u32(0)          # material 0
    sw.u32(flags)
    vb = mcf.Writer()
    vb.u8(0); vb.raw(b'\x00\x00\x00')
    vb.u32(len(verts)); vb.u32(stride)
    for i in range(len(verts)):
        vb.f32s(verts[i])
        vb.f32s(normals[i])
        if has_uv:
            vb.f32s(uvs[i])
    sw.chunk(mcf.CHUNK_VBUF, vb.bytes())

    idw = mcf.Writer()
    idw.u8(idx_size); idw.raw(b'\x00\x00\x00')
    idw.u32(len(indices))
    for i in indices:
        if idx_size == 2:
            idw.u16(i)
        else:
            idw.u32(i)
    sw.chunk(mcf.CHUNK_IDXS, idw.bytes())

    if flags & mcf.MCFSURF_SKINNED:
        skw = mcf.Writer()
        skw.u32(len(skin))
        for (j, wv) in skin:
            skw.u8(j[0]); skw.u8(j[1]); skw.u8(j[2]); skw.u8(j[3])
            skw.f32s(wv)
        sw.chunk(mcf.CHUNK_SKIN, skw.bytes())

    w.chunk(mcf.CHUNK_SURF, sw.bytes())

    # SKLI
    if arm_obj is not None:
        w.chunk(mcf.CHUNK_SKLI, skli_name.encode() + b'\x00')

    with open(filepath, 'wb') as f:
        f.write(w.bytes())
    return len(verts), len(indices) // 3, (arm_obj is not None)


# ──────────────────────────────────────────────────────────────────────────
# Skeleton (.mcs)
# ──────────────────────────────────────────────────────────────────────────
def write_mcs(filepath, arm_obj):
    bones = list(arm_obj.data.bones)
    idx = {b.name: i for i, b in enumerate(bones)}

    locals_ogre = []
    parents = []
    for b in bones:
        if b.parent is not None:
            local_bl = b.parent.matrix_local.inverted() @ b.matrix_local
            parents.append(idx[b.parent.name])
        else:
            local_bl = b.matrix_local
            parents.append(-1)
        loc, quat, scale = local_bl.decompose()
        lpos = conv_pos_out(loc)
        lquat = conv_quat_out(quat)
        locals_ogre.append(compose_mat4(lpos, lquat, scale))

    world = [None] * len(bones)

    def wf(i):
        if world[i] is not None:
            return world[i]
        if parents[i] >= 0:
            world[i] = mat4_mul(wf(parents[i]), locals_ogre[i])
        else:
            world[i] = locals_ogre[i]
        return world[i]

    for i in range(len(bones)):
        wf(i)
    inv = [mat4_inv(world[i]) for i in range(len(bones))]

    w = mcf.Writer()
    w.header(mcf.MCF_SKEL_MAGIC)
    bw = mcf.Writer()
    bw.u32(len(bones))
    for i, b in enumerate(bones):
        bw.cstr(b.name)
        bw.s32(parents[i])
        for v in locals_ogre[i]:
            bw.f32(v)
        for v in inv[i]:
            bw.f32(v)
    w.chunk(mcf.CHUNK_BONE, bw.bytes())
    with open(filepath, 'wb') as f:
        f.write(w.bytes())
    return len(bones)


# ──────────────────────────────────────────────────────────────────────────
# Animations (.mca)
# ──────────────────────────────────────────────────────────────────────────
def _action_fcurves(action):
    """Return all FCurves of an action, across the old and the new
    (layered / slotted) Action API used by Blender 4.4+ / 5.x."""
    if hasattr(action, 'fcurves'):
        return list(action.fcurves)
    out = []
    for layer in action.layers:
        for strip in layer.strips:
            for cb in strip.channelbags:
                out.extend(cb.fcurves)
    return out


def _action_channels(action):
    """{bone_name: {prop: {time: [v0,v1,v2,v3]}}} from fcurves."""
    chans = {}
    for fc in _action_fcurves(action):
        m = re.match(r'pose\.bones\["(.+)"\]\.(\w+)', fc.data_path)
        if not m:
            continue
        name, prop = m.group(1), m.group(2)
        d = chans.setdefault(name, {}).setdefault(prop, {})
        idx = fc.array_index
        for kp in fc.keyframe_points:
            d.setdefault(round(kp.co.x, 5), [None, None, None, None])[idx] = kp.co.y
    return chans


def _sample_prop(prop_dict, t, default):
    if not prop_dict:
        return default
    if t in prop_dict:
        vals = prop_dict[t]
    else:
        nearest = min(prop_dict.keys(), key=lambda k: abs(k - t))
        vals = prop_dict[nearest]
    out = list(default)
    for i, v in enumerate(vals):
        if v is not None:
            out[i] = v
    return out


def write_animations(base_dir, prefix, arm_obj, fps):
    actions = []
    ad = arm_obj.animation_data
    if ad is not None:
        for tr in ad.nla_tracks:
            for st in tr.strips:
                if st.action is not None and st.action not in actions:
                    actions.append(st.action)
        if ad.action is not None and ad.action not in actions:
            actions.append(ad.action)
    if not actions:
        return 0

    n = 0
    for action in actions:
        chans = _action_channels(action)
        if not chans:
            continue
        channels = []
        times_all = set()
        for name, props in chans.items():
            for prop, d in props.items():
                times_all.update(d.keys())
        if not times_all:
            continue
        tmin, tmax = min(times_all), max(times_all)
        for name, props in chans.items():
            if name not in arm_obj.pose.bones:
                continue
            # The importer stores DELTA keys (matrix_basis relative to rest).
            # The .mca format stores ABSOLUTE local keys (rest ∘ delta), so
            # convert each key back: absolute = rest_local ∘ delta.
            b = arm_obj.data.bones[name]
            if b.parent is not None:
                rest_local = b.parent.matrix_local.inverted() @ b.matrix_local
            else:
                rest_local = b.matrix_local
            rpos, rquat, rscale = rest_local.decompose()
            own_times = set()
            for d in props.values():
                own_times.update(d.keys())
            keys = []
            for t in sorted(own_times):
                loc = _sample_prop(props.get('location'), t, (0.0, 0.0, 0.0))
                rot = _sample_prop(props.get('rotation_quaternion'), t, (1.0, 0.0, 0.0, 0.0))
                scl = _sample_prop(props.get('scale'), t, (1.0, 1.0, 1.0))
                qA = quat_mul(rquat, mathutils.Quaternion(rot))
                pA = rpos + rquat @ mathutils.Vector(loc)
                sA = (rscale[0] * scl[0], rscale[1] * scl[1], rscale[2] * scl[2])
                keys.append((t / fps, conv_pos_out(pA), conv_quat_out(qA), sA))
            if keys:
                channels.append((name, keys))
        if not channels:
            continue

        w = mcf.Writer()
        w.header(mcf.MCF_ANIM_MAGIC)
        info = mcf.Writer()
        info.cstr(action.name)
        info.f32((tmax - tmin) / fps)
        info.f32(fps)
        info.u32(len(channels))
        w.chunk(mcf.CHUNK_INFO, info.bytes())
        for name, keys in channels:
            cw = mcf.Writer()
            cw.cstr(name)
            cw.u32(len(keys))
            kw = mcf.Writer()
            for (t, pos, quat, scl) in keys:
                kw.f32(t)
                kw.f32s(pos)
                kw.f32s(quat)
                kw.f32s(scl)
            cw.chunk(mcf.CHUNK_KEYS, kw.bytes())
            w.chunk(mcf.CHUNK_CHAN, cw.bytes())
        out = "%s_%s.mca" % (prefix, action.name)
        with open(os.path.join(base_dir, out), 'wb') as f:
            f.write(w.bytes())
        n += 1
    return n


# ──────────────────────────────────────────────────────────────────────────
# Main entry
# ──────────────────────────────────────────────────────────────────────────
def export_mcf(filepath):
    obj = bpy.context.active_object
    if obj is None or obj.type != 'MESH':
        return False

    # find armature modifier
    arm_obj = None
    for mod in obj.modifiers:
        if mod.type == 'ARMATURE' and mod.object is not None:
            arm_obj = mod.object
            break

    bone_idx = {}
    if arm_obj is not None:
        bone_idx = {b.name: i for i, b in enumerate(arm_obj.data.bones)}

    prefix = os.path.splitext(os.path.basename(filepath))[0]
    base_dir = os.path.dirname(filepath) or "."

    skli_name = prefix + ".mcs"
    vcount, tcount, skinned = write_mcf(filepath, obj, arm_obj, bone_idx, skli_name)

    n_bones = n_anims = 0
    if arm_obj is not None:
        n_bones = write_mcs(os.path.join(base_dir, skli_name), arm_obj)
        fps = getattr(bpy.context.scene.render, 'fps', 30) or 30
        n_anims = write_animations(base_dir, prefix, arm_obj, fps)

    print("MCF export: %d verts, %d tris, skinned=%s, bones=%d, anims=%d -> %s" % (
        vcount, tcount, skinned, n_bones, n_anims, filepath))
    return True


# ──────────────────────────────────────────────────────────────────────────
# Blender operator
# ──────────────────────────────────────────────────────────────────────────
from bpy_extras.io_utils import ExportHelper
from bpy.props import StringProperty


class MCF_OT_export(bpy.types.Operator, ExportHelper):
    bl_idname = "export_scene.mcf"
    bl_label = "Export MCF"
    bl_description = "Export active mesh (+ skeleton + animations) to Mesh Chunk Format (.mcf)"
    bl_options = {'REGISTER', 'UNDO'}

    filename_ext = ".mcf"
    filter_glob = StringProperty(default="*.mcf", options={'HIDDEN'})

    def execute(self, context):
        return {'FINISHED'} if export_mcf(self.filepath) else {'CANCELLED'}


def menu_func_export(self, context):
    self.layout.operator(MCF_OT_export.bl_idname, text="MCF (.mcf)")


def register():
    bpy.utils.register_class(MCF_OT_export)
    bpy.types.TOPBAR_MT_file_export.append(menu_func_export)


def unregister():
    bpy.types.TOPBAR_MT_file_export.remove(menu_func_export)
    bpy.utils.unregister_class(MCF_OT_export)
