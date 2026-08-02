# ##### BEGIN GPL LICENSE BLOCK #####
#  MCF Mesh Chunk Format — importer (.mcf + .mcs + .mca)
#  Part of the MCF Blender addon.
# ##### END GPL LICENSE BLOCK #####

import bpy
import mathutils
import os
import glob

from . import mcf_format as mcf


# ──────────────────────────────────────────────────────────────────────────
# Y-up (OGRE) -> Z-up (Blender) conversion
# ──────────────────────────────────────────────────────────────────────────
def conv_pos(p):
    return (p[0], -p[2], p[1])


def conv_quat(q):
    # (qx, qy, qz, qw) -> Blender Quaternion((w, x, y, z))
    return mathutils.Quaternion((q[3], q[0], -q[2], q[1]))


def quat_mul(a, b):
    # Grassmann product of two mathutils.Quaternion (w,x,y,z).
    # NOTE: mathutils' `*` operator on Quaternions is NOT the Grassmann
    # product (it behaves element-wise), so do it manually.
    w1, x1, y1, z1 = a
    w2, x2, y2, z2 = b
    return mathutils.Quaternion((
        w1 * w2 - x1 * x2 - y1 * y2 - z1 * z2,
        w1 * x2 + x1 * w2 + y1 * z2 - z1 * y2,
        w1 * y2 - x1 * z2 + y1 * w2 + z1 * x2,
        w1 * z2 + x1 * y2 - y1 * x2 + z1 * w2,
    ))


def compose_local(pos, quat):
    m = mathutils.Matrix.Translation(pos) @ quat.to_matrix().to_4x4()
    m[0][3] = pos[0]; m[1][3] = pos[1]; m[2][3] = pos[2]
    return m


def mat16_to_blender(m16):
    return mathutils.Matrix((
        (m16[0], m16[4], m16[8], m16[12]),
        (m16[1], m16[5], m16[9], m16[13]),
        (m16[2], m16[6], m16[10], m16[14]),
        (0.0, 0.0, 0.0, 1.0),
    ))


def mat16_trs(m16):
    """Extract (pos, quat) from an OGRE column-major matrix.
    Returns pos as (x,y,z) and quat as OGRE (x,y,z,w) — same space as the
    .mca keyframes, so it can be used to build a rest keyframe."""
    pos = (m16[12], m16[13], m16[14])
    m = mathutils.Matrix((
        (m16[0], m16[4], m16[8]),
        (m16[1], m16[5], m16[9]),
        (m16[2], m16[6], m16[10]),
    )).to_4x4()
    q = m.to_quaternion()  # (w, x, y, z)
    return pos, (q.x, q.y, q.z, q.w)


def set_bone_rest(eb, mat, length):
    """Set an EditBone's rest matrix via head/tail/roll.
    Blender 5.x: eb.matrix assignment yields zero-length bones, so we set
    head + tail explicitly and compute the roll to match `mat`'s rotation."""
    import math
    eb.head = mat.to_translation()
    y = (mat @ mathutils.Vector((0, 1, 0)) - eb.head).normalized()
    eb.tail = eb.head + y * length
    # reference Z axis at roll=0 (world Z projected perpendicular to Y)
    z_axis = mathutils.Vector((0, 0, 1))
    z_ref = z_axis - z_axis.dot(y) * y
    if z_ref.length < 1e-8:
        z_ref = mathutils.Vector((1, 0, 0))
    z_ref.normalize()
    z = (mat @ mathutils.Vector((0, 0, 1)) - eb.head).normalized()
    eb.roll = math.atan2(y.cross(z_ref).dot(z), z_ref.dot(z))


# ──────────────────────────────────────────────────────────────────────────
# Parsers
# ──────────────────────────────────────────────────────────────────────────
def _read_mats(payload):
    p = mcf.Reader(payload)
    n = p.u32()
    mats = []
    for _ in range(n):
        m = dict(name=p.cstr(), kind=p.u8(), baseColor=p.f32s(3),
                 metallic=p.f32(), roughness=p.f32(), specular=p.f32(),
                 shininess=p.f32(), textures=[], uvSets=[], uvScales=[])
        tc = p.u8()
        for _ in range(tc):
            t = p.u8(); uv = p.u8(); sc = p.f32(); path = p.cstr()
            m['textures'].append((t, path))
            m['uvSets'].append(uv)
            m['uvScales'].append(sc)
        mats.append(m)
    return mats


def _read_vdcl(payload):
    p = mcf.Reader(payload)
    n = p.u32()
    els = []
    for _ in range(n):
        els.append((p.u8(), p.u8(), p.u8(), p.u8(), p.u16()))
    stride = max((e[4] + mcf.TYPE_SIZE.get(e[1], 0) for e in els), default=0)
    return els, stride


def _read_surface(payload):
    p = mcf.Reader(payload)
    surf = dict(mat_index=p.u32(), flags=p.u32(), vbuf=None,
                indices=[], joints=[], weights=[])
    for cid, sp in p.chunks():
        r = mcf.Reader(sp)
        if cid == mcf.CHUNK_VBUF:
            r.u8(); r.p += 3
            r.u32(); stride = r.u32()
            surf['vbuf'] = r.d[r.p:r.p + len(sp)]
        elif cid == mcf.CHUNK_IDXS:
            sz = r.u8(); r.p += 3
            ic = r.u32()
            fmt = '<%dH' % ic if sz == 2 else '<%dI' % ic
            surf['indices'] = list(__import__('struct').unpack_from(fmt, r.d, r.p))
        elif cid == mcf.CHUNK_SKIN:
            vc = r.u32()
            for _ in range(vc):
                surf['joints'].append((r.u8(), r.u8(), r.u8(), r.u8()))
                surf['weights'].append(r.f32s(4))
    return surf


def _vertex_count(surf, stride):
    if surf['joints']:
        return len(surf['joints'])
    if surf['indices']:
        return max(surf['indices']) + 1
    if surf['vbuf']:
        return len(surf['vbuf']) // stride
    return 0


def _decode_vertices(vbuf, stride, vcount, vdcl):
    import struct
    pos = []
    norm = []
    uvs = {}
    for i in range(vcount):
        row = struct.unpack_from('<%df' % (stride // 4), vbuf, i * stride)
        ppos = [0.0, 0.0, 0.0]
        pn = [0.0, 0.0, 0.0]
        for (sem, typ, buf, idx, off) in vdcl:
            comps = mcf.TYPE_SIZE.get(typ, 4) // 4
            vals = row[off // 4: off // 4 + comps]
            if sem == mcf.MCFS_POSITION:
                ppos = list(vals[:3])
            elif sem == mcf.MCFS_NORMAL:
                pn = list(vals[:3])
            elif sem == mcf.MCFS_TEXCOORD:
                uvs.setdefault(idx, []).append((vals[0], vals[1]))
        pos.append(ppos)
        norm.append(pn)
    return pos, norm, uvs


def build_material(mat):
    m = bpy.data.materials.new(mat['name'] or "Material")
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    if bsdf:
        bc = mat['baseColor']
        bsdf.inputs["Base Color"].default_value = (bc[0], bc[1], bc[2], 1.0)
        bsdf.inputs["Metallic"].default_value = mat['metallic']
        bsdf.inputs["Roughness"].default_value = mat['roughness']
    return m


# ──────────────────────────────────────────────────────────────────────────
# Import
# ──────────────────────────────────────────────────────────────────────────
def _import_mesh(name, mats, vdcl, stride, surfaces):
    mesh = bpy.data.meshes.new(name)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)

    blend_mats = [build_material(m) for m in mats]
    for m in blend_mats:
        mesh.materials.append(m)

    verts = []
    faces = []
    all_uvs = {}
    base = 0
    for si, surf in enumerate(surfaces):
        vcount = _vertex_count(surf, stride)
        pos, norm, uvs = _decode_vertices(surf['vbuf'], stride, vcount, vdcl)
        for p in pos:
            verts.append(conv_pos(p))
        for t in range(0, len(surf['indices']), 3):
            i0, i1, i2 = surf['indices'][t:t + 3]
            faces.append((base + i0, base + i1, base + i2))
        for uv_idx, uvlist in uvs.items():
            all_uvs.setdefault(uv_idx, {})[si] = (base, uvlist)
        surf['_base'] = base
        surf['_vcount'] = vcount
        surf['_mat_slot'] = surf['mat_index'] if surf['mat_index'] < len(blend_mats) else 0
        base += vcount

    mesh.from_pydata(verts, [], faces)
    mesh.update()

    for uv_idx, surfmap in all_uvs.items():
        layer = mesh.uv_layers.new(name="UVMap" if uv_idx == 0 else "UVMap.%03d" % uv_idx)
        per_vertex = {}
        for si, (b, uvlist) in surfmap.items():
            for k, uv in enumerate(uvlist):
                per_vertex[b + k] = uv
        for loop in mesh.loops:
            uv = per_vertex.get(loop.vertex_index)
            if uv is not None:
                layer.data[loop.index].uv = (uv[0], uv[1])

    poly_i = 0
    for surf in surfaces:
        for _ in range(len(surf['indices']) // 3):
            if poly_i < len(mesh.polygons):
                mesh.polygons[poly_i].material_index = surf['_mat_slot']
                poly_i += 1

    return obj


def _import_armature(mcs_path, mesh_obj, surfaces):
    data = open(mcs_path, 'rb').read()
    r = mcf.Reader(data)
    magic, ver, flags = r.read_header()
    if magic != mcf.MCF_SKEL_MAGIC:
        return None

    bones = []
    for cid, payload in r.chunks():
        if cid != mcf.CHUNK_BONE:
            continue
        p = mcf.Reader(payload)
        n = p.u32()
        for _ in range(n):
            bones.append((p.cstr(), p.s32(), p.f32s(16), p.f32s(16)))

    # per-bone rest LOCAL transform (pos, quat) in OGRE space, used to build
    # a rest keyframe at the start of each clip.
    rest_locals = {bones[i][0]: mat16_trs(bones[i][2]) for i in range(len(bones))}

    arm_data = bpy.data.armatures.new(os.path.splitext(os.path.basename(mcs_path))[0])
    arm_obj = bpy.data.objects.new(arm_data.name, arm_data)
    bpy.context.collection.objects.link(arm_obj)

    world = {}

    def world_mat(i):
        if i in world:
            return world[i]
        local = mat16_to_blender(bones[i][2])
        if bones[i][1] >= 0:
            m = world_mat(bones[i][1]) @ local
        else:
            m = local
        world[i] = m
        return m

    bpy.context.view_layer.update()
    arm_obj.select_set(True)
    bpy.context.view_layer.objects.active = arm_obj
    bpy.ops.object.mode_set(mode='EDIT')

    # bone lengths: distance to nearest child head (in OGRE space), else 1.0
    # NOTE: using a fixed length of 1.0 avoids non-unit scale in matrix_local
    # (a bone length L embeds a Y-scale of L, which distorts skinning at rest).
    lengths = {i: 1.0 for i in range(len(bones))}

    edit_bones = {}
    for i, (name, parent, bl, bi) in enumerate(bones):
        wm = world_mat(i)
        loc = wm.to_translation()
        rot = wm.to_quaternion()
        loc2 = mathutils.Vector((loc.x, -loc.z, loc.y))
        rot2 = mathutils.Quaternion((rot.w, rot.x, -rot.z, rot.y))
        rest = mathutils.Matrix.Translation(loc2) @ rot2.to_matrix().to_4x4()
        eb = arm_data.edit_bones.new(name)
        set_bone_rest(eb, rest, lengths[i])
        if parent >= 0 and bones[parent][0] in edit_bones:
            eb.parent = edit_bones[bones[parent][0]]
        edit_bones[name] = eb
    bpy.ops.object.mode_set(mode='OBJECT')

    if mesh_obj is not None:
        base = 0
        for surf in surfaces:
            vc = _vertex_count(surf, 0)
            for vi in range(min(vc, len(surf['joints']))):
                j = surf['joints'][vi]
                w = surf['weights'][vi]
                vtx = base + vi
                for k in range(4):
                    if w[k] > 0.0 and j[k] < len(bones):
                        bname = bones[j[k]][0]
                        if bname not in mesh_obj.vertex_groups:
                            mesh_obj.vertex_groups.new(name=bname)
                        mesh_obj.vertex_groups[bname].add([vtx], w[k], 'REPLACE')
            base += vc
        mod = mesh_obj.modifiers.new(name="Armature", type='ARMATURE')
        mod.object = arm_obj

    return arm_obj, rest_locals


def _import_animations(arm_obj, mcf_path, rest_locals):
    base_dir = os.path.dirname(mcf_path)
    prefix = os.path.splitext(os.path.basename(mcf_path))[0]
    arm_obj.animation_data_create()
    arm_obj.rotation_mode = 'QUATERNION'
    imported = []
    for mca in sorted(glob.glob(os.path.join(base_dir, prefix + "_*.mca"))):
        data = open(mca, 'rb').read()
        r = mcf.Reader(data)
        magic, ver, flags = r.read_header()
        if magic != mcf.MCF_ANIM_MAGIC:
            continue
        info = None
        channels = []
        for cid, payload in r.chunks():
            p = mcf.Reader(payload)
            if cid == mcf.CHUNK_INFO:
                info = dict(name=p.cstr(), duration=p.f32(), ticks=p.f32(),
                            channel_count=p.u32())
            elif cid == mcf.CHUNK_CHAN:
                bone = p.cstr()
                kc = p.u32()
                keys = []
                for scid, sp in p.chunks():
                    if scid == mcf.CHUNK_KEYS:
                        s = mcf.Reader(sp)
                        for _ in range(kc):
                            t = s.f32()
                            keys.append((t, s.f32s(3), s.f32s(4), s.f32s(3)))
                channels.append((bone, keys))
        if not info:
            continue
        action = bpy.data.actions.new(info['name'])
        action.use_fake_user = True
        arm_obj.animation_data.action = action  # bind the slot first
        # MCF keyframe times are in SECONDS. Blender fcurve times are in
        # FRAMES, so scale by the scene fps so the clip plays in real time
        # and re-exports back to the same seconds (the exporter divides by
        # the same scene fps).
        fps = bpy.context.scene.render.fps or 30.0
        if fps <= 0:
            fps = 30.0
        for bone, keys in channels:
            if bone not in arm_obj.pose.bones:
                continue
            # Blender's pose_bone.matrix_basis is applied ON TOP of the bone's
            # rest local transform, so fcurve values must be DELTAS relative
            # to rest (absolute_local = rest_local ∘ delta). The .mca stores
            # ABSOLUTE local keys (rest ∘ delta); convert each to a delta:
            #   delta = rest^-1 ∘ absolute
            b = arm_obj.data.bones[bone]
            if b.parent is not None:
                rest_local = b.parent.matrix_local.inverted() @ b.matrix_local
            else:
                rest_local = b.matrix_local
            rpos, rquat, rscale = rest_local.decompose()
            qR_inv = rquat.conjugated()
            converted = []
            for (t, pos, q, scl) in keys:
                pA = mathutils.Vector(conv_pos(pos))
                qA = conv_quat(q)
                qD = quat_mul(qR_inv, qA).normalized()
                pD = qR_inv @ (pA - rpos)
                sD = (scl[0] / rscale[0], scl[1] / rscale[1], scl[2] / rscale[2])
                converted.append((t, (pD.x, pD.y, pD.z),
                                  (qD.w, qD.x, qD.y, qD.z), sD))
            # Ensure frame 0 == rest: identity delta at t=0, so the mesh is at
            # the bind pose at frame 0 even with playable (unmuted) tracks.
            converted = sorted(converted, key=lambda k: k[0])
            if converted[0][0] > 1e-4:
                converted.insert(0, (0.0, (0.0, 0.0, 0.0),
                                     (1.0, 0.0, 0.0, 0.0), (1.0, 1.0, 1.0)))
            else:
                converted[0] = (0.0, (0.0, 0.0, 0.0),
                                (1.0, 0.0, 0.0, 0.0), (1.0, 1.0, 1.0))
            for prop, indices in (("location", (0, 1, 2)),
                                  ("rotation_quaternion", (0, 1, 2, 3)),
                                  ("scale", (0, 1, 2))):
                fcurves = []
                for k in indices:
                    fcurves.append(action.fcurve_ensure_for_datablock(
                        arm_obj, 'pose.bones["%s"].%s' % (bone, prop), index=k))
                for (t, pos, q, scl) in converted:
                    if prop == "location":
                        vals = (pos[0], pos[1], pos[2])
                    elif prop == "rotation_quaternion":
                        vals = (q[0], q[1], q[2], q[3])
                    else:
                        vals = (scl[0], scl[1], scl[2])
                    for fc, val in zip(fcurves, vals):
                        fc.keyframe_points.insert(t * fps, val)
        imported.append((info['name'], action))

    arm_obj.animation_data.action = None
    for name, action in imported:
        track = arm_obj.animation_data.nla_tracks.new()
        track.name = name
        # tracks are left UNMUTED so the animation is immediately visible:
        # click a track in the NLA editor and scrub/play. Every clip starts
        # with a rest key, so frame 0 is the bind pose regardless of which
        # track is active.
        track.strips.new(name, 0, action)

    # Safety: force the armature back to rest so the file opens with the mesh
    # matching the bind pose (frame 0 of every clip is rest anyway).
    bpy.context.scene.frame_set(0)
    for pb in arm_obj.pose.bones:
        pb.matrix_basis = mathutils.Matrix.Identity(4)
    bpy.context.view_layer.update()


def import_mcf(filepath):
    data = open(filepath, 'rb').read()
    r = mcf.Reader(data)
    magic, ver, flags = r.read_header()
    if magic != mcf.MCF_MESH_MAGIC:
        return False

    mats, vdcl, stride, surfaces, skli = [], [], 0, [], None
    for cid, payload in r.chunks():
        if cid == mcf.CHUNK_MATS:
            mats = _read_mats(payload)
        elif cid == mcf.CHUNK_VDCL:
            vdcl, stride = _read_vdcl(payload)
        elif cid == mcf.CHUNK_SURF:
            surfaces.append(_read_surface(payload))
        elif cid == mcf.CHUNK_SKLI:
            skli = mcf.Reader(payload).cstr()

    if not surfaces:
        return False

    name = os.path.splitext(os.path.basename(filepath))[0]
    mesh_obj = _import_mesh(name, mats, vdcl, stride, surfaces)

    if skli:
        mcs_path = os.path.join(os.path.dirname(filepath), skli)
        if os.path.exists(mcs_path):
            arm_obj, rest_locals = _import_armature(mcs_path, mesh_obj, surfaces)
            if arm_obj:
                _import_animations(arm_obj, filepath, rest_locals)
    return True


# ──────────────────────────────────────────────────────────────────────────
# Blender operator
# ──────────────────────────────────────────────────────────────────────────
from bpy_extras.io_utils import ImportHelper
from bpy.props import StringProperty


class MCF_OT_import(bpy.types.Operator, ImportHelper):
    bl_idname = "import_scene.mcf"
    bl_label = "Import MCF"
    bl_description = "Import a Mesh Chunk Format file (.mcf)"
    bl_options = {'REGISTER', 'UNDO'}

    filename_ext = ".mcf"
    filter_glob = StringProperty(default="*.mcf", options={'HIDDEN'})

    def execute(self, context):
        return {'FINISHED'} if import_mcf(self.filepath) else {'CANCELLED'}


def menu_func_import(self, context):
    self.layout.operator(MCF_OT_import.bl_idname, text="MCF (.mcf)")


def register():
    bpy.utils.register_class(MCF_OT_import)
    bpy.types.TOPBAR_MT_file_import.append(menu_func_import)


def unregister():
    bpy.types.TOPBAR_MT_file_import.remove(menu_func_import)
    bpy.utils.unregister_class(MCF_OT_import)
