#!/usr/bin/env python3
"""
mcf.py — Mesh Chunk Format reference implementation (Python).
Constants, binary Writer and Reader for .mcf / .mcs / .mca.
Mirrors include/MCFMeshFormat.hpp byte-for-byte.
"""
import struct

# ── magics / version ──
MCF_MESH_MAGIC = 0x4D46434D   # "MCFM"
MCF_SKEL_MAGIC = 0x5346434D   # "MCFS"
MCF_ANIM_MAGIC = 0x4146434D   # "MCFA"
MCF_VERSION = 200   # v2.00 - CHUNK_MATS is name-only; real material data
                    # (color/textures/techniques) lives in the sibling
                    # "<mesh>.materials.json" (Aurora::Scene::MaterialSerializer).

# ── chunk ids ──
CHUNK_MATS = 0x4D415453
CHUNK_VDCL = 0x4C434456
CHUNK_VBUF = 0x46554256
CHUNK_SURF = 0x46525553
CHUNK_IDXS = 0x53445849
CHUNK_SKIN = 0x4E494B53
CHUNK_SKLI = 0x494C4B53
CHUNK_LMPK = 0x4B504D4C
CHUNK_BONE = 0x454E4F42
CHUNK_INFO = 0x4F464E49
CHUNK_CHAN = 0x4E414843
CHUNK_KEYS = 0x5359454B

# ── semantics / types / kinds / flags ──
MCFS_POSITION = 1
MCFS_NORMAL = 2
MCFS_TANGENT = 3
MCFS_COLOR = 4
MCFS_TEXCOORD = 5
MCFS_JOINT_INDEX = 8
MCFS_JOINT_WEIGHT = 9

MCFT_FLOAT1 = 1
MCFT_FLOAT2 = 2
MCFT_FLOAT3 = 3
MCFT_FLOAT4 = 4
MCFT_UBYTE4 = 9
MCFT_USHORT4 = 10

MCFSURF_SKINNED = 1 << 0
MCFSURF_TWO_SIDED = 1 << 1

TYPE_SIZE = {MCFT_FLOAT1: 4, MCFT_FLOAT2: 8, MCFT_FLOAT3: 12,
             MCFT_FLOAT4: 16, MCFT_UBYTE4: 4, MCFT_USHORT4: 8}

SEM_NAME = {MCFS_POSITION: 'POSITION', MCFS_NORMAL: 'NORMAL',
            MCFS_TANGENT: 'TANGENT', MCFS_COLOR: 'COLOR',
            MCFS_TEXCOORD: 'TEXCOORD', MCFS_JOINT_INDEX: 'JOINT_INDEX',
            MCFS_JOINT_WEIGHT: 'JOINT_WEIGHT'}
TYPE_NAME = {MCFT_FLOAT1: 'FLOAT1', MCFT_FLOAT2: 'FLOAT2', MCFT_FLOAT3: 'FLOAT3',
             MCFT_FLOAT4: 'FLOAT4', MCFT_UBYTE4: 'UBYTE4', MCFT_USHORT4: 'USHORT4'}


# ──────────────────────────────────────────────────────────────────────────
# Writer
# ──────────────────────────────────────────────────────────────────────────
class Writer:
    def __init__(self):
        self.buf = bytearray()

    # -- low-level primitives (little-endian) --
    def u8(self, v): self.buf += struct.pack('<B', v & 0xFF)
    def u16(self, v): self.buf += struct.pack('<H', v & 0xFFFF)
    def u32(self, v): self.buf += struct.pack('<I', v & 0xFFFFFFFF)
    def s32(self, v): self.buf += struct.pack('<i', v)
    def f32(self, v): self.buf += struct.pack('<f', v)
    def cstr(self, s): self.buf += s.encode('utf-8') + b'\x00'
    def raw(self, b): self.buf += b

    def chunk(self, cid, payload):
        self.u32(cid)
        self.u32(len(payload))
        self.raw(payload)

    def header(self, magic):
        self.u32(magic)
        self.u32(MCF_VERSION)
        self.u32(0)

    def bytes(self):
        return bytes(self.buf)


def chunk_bytes(cid, payload):
    w = Writer()
    w.chunk(cid, payload)
    return w.bytes()


# ──────────────────────────────────────────────────────────────────────────
# Reader
# ──────────────────────────────────────────────────────────────────────────
class Reader:
    def __init__(self, data):
        self.d = data
        self.p = 0

    def u8(self):
        v = self.d[self.p]; self.p += 1; return v
    def u16(self):
        v, = struct.unpack_from('<H', self.d, self.p); self.p += 2; return v
    def u32(self):
        v, = struct.unpack_from('<I', self.d, self.p); self.p += 4; return v
    def s32(self):
        v, = struct.unpack_from('<i', self.d, self.p); self.p += 4; return v
    def f32(self):
        v, = struct.unpack_from('<f', self.d, self.p); self.p += 4; return v
    def cstr(self):
        e = self.d.index(0, self.p)
        s = self.d[self.p:e].decode('utf-8')
        self.p = e + 1
        return s

    def chunks(self):
        while self.p + 8 <= len(self.d):
            cid = self.u32()
            length = self.u32()
            end = self.p + length
            yield cid, self.d[self.p:end]
            self.p = end

    def read_header(self):
        magic = self.u32(); ver = self.u32(); flags = self.u32()
        return magic, ver, flags
