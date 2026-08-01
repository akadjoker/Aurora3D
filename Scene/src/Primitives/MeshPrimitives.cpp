#include "MeshPrimitives.h"
#include "Aurora/Mesh.h"
#include "Aurora/HardwareBuffer.h"
#include <cmath>
#include <cstring>
#include <cstdint>
#include <vector>

namespace Aurora
{
namespace Scene
{
namespace primitives
{

namespace
{
using u32 = uint32_t;
constexpr float kPi = 3.14159265358979f;

struct PVertex
{
    float x, y, z;
    float nx, ny, nz;
    float u, v;
};

// Builds a single SubMesh (position+normal+uv, 16 or 32-bit indices
// depending on vertex count) from the generated arrays.
void finish(Mesh& out, const std::vector<PVertex>& verts, const std::vector<u32>& indices)
{
    SubMesh* sm = out.createSubMesh();

    VertexDeclaration* decl = sm->vertexData->vertexDeclaration;
    decl->addElement(0, 0, VET_FLOAT3, VES_POSITION);
    decl->addElement(0, sizeof(float) * 3, VET_FLOAT3, VES_NORMAL);
    decl->addElement(0, sizeof(float) * 6, VET_FLOAT2, VES_TEXTURE_COORDINATES, 0);
    const size_t vertexSize = sizeof(float) * 8;

    sm->vertexData->vertexCount = verts.size();
    HardwareVertexBuffer* vb = new HardwareVertexBuffer(vertexSize, verts.size(), HBU_STATIC);
    vb->lock();
    std::memcpy(vb->getDataPtr(), verts.data(), verts.size() * vertexSize);
    vb->unlock();
    sm->vertexData->vertexBufferBinding->setBinding(0, vb);

    bool need32 = indices.size() > 0xFFFF;
    HardwareIndexBuffer::IndexType idxType = need32 ? HardwareIndexBuffer::IT_32BIT : HardwareIndexBuffer::IT_16BIT;
    HardwareIndexBuffer* ib = new HardwareIndexBuffer(idxType, indices.size(), HBU_STATIC);
    ib->lock();
    if (need32)
    {
        std::memcpy(ib->getDataPtr(), indices.data(), indices.size() * sizeof(u32));
    }
    else
    {
        uint16_t* dst = static_cast<uint16_t*>(ib->getDataPtr());
        for (size_t i = 0; i < indices.size(); ++i) dst[i] = (uint16_t)indices[i];
    }
    ib->unlock();
    sm->indexData->indexCount = indices.size();
    sm->indexData->indexBuffer = ib;
}
}

void cube(Mesh& out, float sx, float sy, float sz)
{
    const float x = sx * 0.5f, y = sy * 0.5f, z = sz * 0.5f;
    const float n[6][3] = {{0, 0, 1}, {0, 0, -1}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
    const float p[6][4][3] = {
        {{-x, -y, z}, {x, -y, z}, {x, y, z}, {-x, y, z}},     // +Z
        {{x, -y, -z}, {-x, -y, -z}, {-x, y, -z}, {x, y, -z}}, // -Z
        {{x, -y, z}, {x, -y, -z}, {x, y, -z}, {x, y, z}},     // +X
        {{-x, -y, -z}, {-x, -y, z}, {-x, y, z}, {-x, y, -z}}, // -X
        {{-x, y, z}, {x, y, z}, {x, y, -z}, {-x, y, -z}},     // +Y
        {{-x, -y, -z}, {x, -y, -z}, {x, -y, z}, {-x, -y, z}}, // -Y
    };

    std::vector<PVertex> verts(24);
    std::vector<u32> idx;
    idx.reserve(36);
    for (int f = 0; f < 6; ++f)
    {
        for (int v = 0; v < 4; ++v)
        {
            PVertex& mv = verts[(size_t)f * 4 + v];
            mv.x = p[f][v][0]; mv.y = p[f][v][1]; mv.z = p[f][v][2];
            mv.nx = n[f][0]; mv.ny = n[f][1]; mv.nz = n[f][2];
            mv.u = (float)(v == 1 || v == 2);
            mv.v = (float)(v >= 2);
        }
        const u32 b = (u32)(f * 4);
        const u32 quad[6] = {b, b + 1, b + 2, b, b + 2, b + 3};
        idx.insert(idx.end(), quad, quad + 6);
    }
    finish(out, verts, idx);
}

void plane(Mesh& out, float width, float depth, float uvTiles, int segX, int segZ)
{
    segX = segX < 1 ? 1 : segX;
    segZ = segZ < 1 ? 1 : segZ;
    const int nx = segX + 1, nz = segZ + 1;
    const float x0 = -width * 0.5f, z0 = -depth * 0.5f;
    const float dx = width / (float)segX, dz = depth / (float)segZ;

    std::vector<PVertex> verts((size_t)nx * nz);
    for (int j = 0; j < nz; ++j)
    {
        for (int i = 0; i < nx; ++i)
        {
            PVertex& v = verts[(size_t)j * nx + i];
            v.x = x0 + (float)i * dx; v.y = 0.0f; v.z = z0 + (float)j * dz;
            v.nx = 0.0f; v.ny = 1.0f; v.nz = 0.0f;
            v.u = (float)i / (float)segX * uvTiles;
            v.v = (float)j / (float)segZ * uvTiles;
        }
    }
    std::vector<u32> idx;
    idx.reserve((size_t)segX * segZ * 6);
    for (int j = 0; j < segZ; ++j)
        for (int i = 0; i < segX; ++i)
        {
            const u32 a = (u32)(j * nx + i), b = a + 1;
            const u32 c = a + nx, d = c + 1;
            const u32 quad[6] = {a, c, b, b, c, d};
            idx.insert(idx.end(), quad, quad + 6);
        }
    finish(out, verts, idx);
}

void hills_plane(Mesh& out, float width, float depth, int segX, int segZ,
                  float (*heightFn)(float x, float z), float uvTiles)
{
    segX = segX < 1 ? 1 : segX;
    segZ = segZ < 1 ? 1 : segZ;
    const int nx = segX + 1, nz = segZ + 1;
    const float x0 = -width * 0.5f, z0 = -depth * 0.5f;
    const float dx = width / (float)segX, dz = depth / (float)segZ;

    std::vector<PVertex> verts((size_t)nx * nz);
    for (int j = 0; j < nz; ++j)
    {
        for (int i = 0; i < nx; ++i)
        {
            PVertex& v = verts[(size_t)j * nx + i];
            const float wx = x0 + (float)i * dx, wz = z0 + (float)j * dz;
            v.x = wx; v.y = heightFn(wx, wz); v.z = wz;
            v.u = (float)i / (float)segX * uvTiles;
            v.v = (float)j / (float)segZ * uvTiles;
        }
    }
    // central-difference normals - cheap here since segX/segZ is small
    // (decorative ground, not open-world terrain)
    for (int j = 0; j < nz; ++j)
    {
        for (int i = 0; i < nx; ++i)
        {
            PVertex& v = verts[(size_t)j * nx + i];
            const float hl = heightFn(v.x - dx, v.z);
            const float hr = heightFn(v.x + dx, v.z);
            const float hd = heightFn(v.x, v.z - dz);
            const float hu = heightFn(v.x, v.z + dz);
            const float nx_ = hl - hr, ny_ = 2.0f * ((dx + dz) * 0.5f), nz_ = hd - hu;
            const float len = sqrtf(nx_ * nx_ + ny_ * ny_ + nz_ * nz_);
            v.nx = nx_ / len; v.ny = ny_ / len; v.nz = nz_ / len;
        }
    }
    std::vector<u32> idx;
    idx.reserve((size_t)segX * segZ * 6);
    for (int j = 0; j < segZ; ++j)
        for (int i = 0; i < segX; ++i)
        {
            const u32 a = (u32)(j * nx + i), b = a + 1;
            const u32 c = a + nx, d = c + 1;
            const u32 quad[6] = {a, c, b, b, c, d};
            idx.insert(idx.end(), quad, quad + 6);
        }
    finish(out, verts, idx);
}

void heightfield(Mesh& out, const float* heights, int w, int h, float cellSize, float uvTiles)
{
    std::vector<PVertex> verts((size_t)w * h);
    for (int j = 0; j < h; ++j)
    {
        for (int i = 0; i < w; ++i)
        {
            PVertex& v = verts[(size_t)j * w + i];
            v.x = (float)i * cellSize; v.y = heights[(size_t)j * w + i]; v.z = (float)j * cellSize;
            v.u = (float)i / (float)(w - 1) * uvTiles;
            v.v = (float)j / (float)(h - 1) * uvTiles;
            const float hl = heights[(size_t)j * w + (i > 0 ? i - 1 : i)];
            const float hr = heights[(size_t)j * w + (i < w - 1 ? i + 1 : i)];
            const float hd = heights[(size_t)(j > 0 ? j - 1 : j) * w + i];
            const float hu = heights[(size_t)(j < h - 1 ? j + 1 : j) * w + i];
            const float nx = hl - hr, ny = 2.0f * cellSize, nz = hd - hu;
            const float len = sqrtf(nx * nx + ny * ny + nz * nz);
            v.nx = nx / len; v.ny = ny / len; v.nz = nz / len;
        }
    }
    std::vector<u32> idx;
    idx.reserve((size_t)(w - 1) * (h - 1) * 6);
    for (int j = 0; j < h - 1; ++j)
        for (int i = 0; i < w - 1; ++i)
        {
            const u32 a = (u32)(j * w + i), b = a + 1;
            const u32 c = a + w, d = c + 1;
            const u32 quad[6] = {a, c, b, b, c, d};
            idx.insert(idx.end(), quad, quad + 6);
        }
    finish(out, verts, idx);
}

void sphere(Mesh& out, float radius, int rings, int slices)
{
    std::vector<PVertex> verts;
    std::vector<u32> idx;
    verts.reserve((size_t)(rings + 1) * (slices + 1));
    for (int r = 0; r <= rings; ++r)
    {
        const float v = (float)r / (float)rings;
        const float phi = v * kPi; // 0 = top pole
        for (int s = 0; s <= slices; ++s)
        {
            const float u = (float)s / (float)slices;
            const float theta = u * 2.0f * kPi;
            const float nx = sinf(phi) * cosf(theta), ny = cosf(phi), nz = sinf(phi) * sinf(theta);
            PVertex mv;
            mv.x = nx * radius; mv.y = ny * radius; mv.z = nz * radius;
            mv.nx = nx; mv.ny = ny; mv.nz = nz;
            mv.u = u; mv.v = v;
            verts.push_back(mv);
        }
    }
    for (int r = 0; r < rings; ++r)
    {
        for (int s = 0; s < slices; ++s)
        {
            const u32 a = (u32)(r * (slices + 1) + s);
            const u32 b = a + slices + 1;
            const u32 quad[6] = {a, a + 1, b, a + 1, b + 1, b};
            idx.insert(idx.end(), quad, quad + 6);
        }
    }
    finish(out, verts, idx);
}

// shared side+caps builder: topScale=1 cylinder, 0 cone (apex ring)
static void tube(Mesh& out, float radius, float height, int slices, float topScale)
{
    std::vector<PVertex> verts;
    std::vector<u32> idx;
    // side normals lean outward for cones: slope = radius shrink over height
    const float slope = (radius - radius * topScale) / height;
    for (int cap = 0; cap <= 1; ++cap) // 0 = bottom ring, 1 = top ring
    {
        const float y = cap ? height : 0.0f;
        const float r = cap ? radius * topScale : radius;
        for (int s = 0; s <= slices; ++s)
        {
            const float u = (float)s / (float)slices;
            const float theta = u * 2.0f * kPi;
            const float cx = cosf(theta), cz = sinf(theta);
            const float len = sqrtf(cx * cx + slope * slope + cz * cz);
            PVertex mv;
            mv.x = cx * r; mv.y = y; mv.z = cz * r;
            mv.nx = cx / len; mv.ny = slope / len; mv.nz = cz / len;
            mv.u = u; mv.v = (float)cap;
            verts.push_back(mv);
        }
    }
    for (int s = 0; s < slices; ++s)
    {
        const u32 a = (u32)s, b = (u32)(s + slices + 1);
        const u32 quad[6] = {a, b, a + 1, a + 1, b, b + 1};
        idx.insert(idx.end(), quad, quad + 6);
    }
    // caps: center fans (bottom always; top only when it has area)
    for (int cap = 0; cap <= 1; ++cap)
    {
        const float r = cap ? radius * topScale : radius;
        if (r < 1e-5f) continue;
        const float y = cap ? height : 0.0f;
        const float ny = cap ? 1.0f : -1.0f;
        const u32 center = (u32)verts.size();
        PVertex c;
        c.x = 0.0f; c.y = y; c.z = 0.0f;
        c.nx = 0.0f; c.ny = ny; c.nz = 0.0f;
        c.u = 0.5f; c.v = 0.5f;
        verts.push_back(c);
        for (int s = 0; s <= slices; ++s)
        {
            const float theta = (float)s / (float)slices * 2.0f * kPi;
            PVertex mv;
            mv.x = cosf(theta) * r; mv.y = y; mv.z = sinf(theta) * r;
            mv.nx = 0.0f; mv.ny = ny; mv.nz = 0.0f;
            mv.u = cosf(theta) * 0.5f + 0.5f; mv.v = sinf(theta) * 0.5f + 0.5f;
            verts.push_back(mv);
        }
        for (int s = 0; s < slices; ++s)
        {
            const u32 a = center + 1 + s, b = a + 1;
            if (cap) { idx.push_back(center); idx.push_back(b); idx.push_back(a); }
            else     { idx.push_back(center); idx.push_back(a); idx.push_back(b); }
        }
    }
    finish(out, verts, idx);
}

void cylinder(Mesh& out, float radius, float height, int slices)
{
    tube(out, radius, height, slices, 1.0f);
}

void cone(Mesh& out, float radius, float height, int slices)
{
    tube(out, radius, height, slices, 0.0f);
}

// bottom hemisphere (pole..equator) + an explicit second equator ring at
// y=height (the straight cylindrical body between the two) + top hemisphere
// (equator..pole). UV v runs 0 (bottom pole) to 1 (top pole).
void capsule(Mesh& out, float radius, float height, int rings, int slices)
{
    std::vector<PVertex> verts;
    std::vector<u32> idx;

    const int halfRings = rings;
    const int totalRings = halfRings * 2 + 2; // + the explicit top-equator row
    const float vScale = 1.0f / (float)(totalRings - 1);

    int row = 0;
    auto addRing = [&](float y, float ringRadius, float ny, float nRingScale)
    {
        const float v = (float)row * vScale;
        for (int s = 0; s <= slices; ++s)
        {
            const float u = (float)s / (float)slices;
            const float theta = u * 2.0f * kPi;
            const float cx = cosf(theta), cz = sinf(theta);
            const float rnx = cx * nRingScale, rny = ny, rnz = cz * nRingScale;
            const float len = sqrtf(rnx * rnx + rny * rny + rnz * rnz);
            PVertex mv;
            mv.x = cx * ringRadius; mv.y = y; mv.z = cz * ringRadius;
            mv.nx = rnx / len; mv.ny = rny / len; mv.nz = rnz / len;
            mv.u = u; mv.v = v;
            verts.push_back(mv);
        }
        ++row;
    };

    // bottom hemisphere: pole (phi=pi, y=0) down to the equator (phi=pi/2, y=radius).
    // Bottom hemisphere center sits at y=radius, not y=0, so the actual
    // lowest point (the pole) lands exactly on y=0 as documented.
    for (int r = 0; r <= halfRings; ++r)
    {
        const float phi = kPi * (1.0f - 0.5f * (float)r / (float)halfRings);
        addRing(radius + radius * cosf(phi), radius * sinf(phi), cosf(phi), sinf(phi));
    }
    // straight body: the same equator, lifted to y=radius+height (radial normal)
    addRing(radius + height, radius, 0.0f, 1.0f);
    // top hemisphere: equator (phi=pi/2) up to the pole (phi=0, y=radius+height+radius)
    for (int r = 1; r <= halfRings; ++r)
    {
        const float phi = kPi * 0.5f * (1.0f - (float)r / (float)halfRings);
        addRing(radius + height + radius * cosf(phi), radius * sinf(phi), cosf(phi), sinf(phi));
    }

    for (int r = 0; r < totalRings - 1; ++r)
    {
        for (int s = 0; s < slices; ++s)
        {
            const u32 a = (u32)(r * (slices + 1) + s);
            const u32 b = a + slices + 1;
            const u32 quad[6] = {a, a + 1, b, a + 1, b + 1, b};
            idx.insert(idx.end(), quad, quad + 6);
        }
    }
    finish(out, verts, idx);
}

// ring in the XY plane, hole along Z: major angle theta sweeps the big
// circle around Z, minor angle phi sweeps the tube cross-section around the
// tangent at theta (spanned by the radial XY direction and Z itself).
void torus(Mesh& out, float majorRadius, float minorRadius, int majorSegments, int minorSegments)
{
    std::vector<PVertex> verts;
    std::vector<u32> idx;
    verts.reserve((size_t)(majorSegments + 1) * (minorSegments + 1));

    for (int i = 0; i <= majorSegments; ++i)
    {
        const float u = (float)i / (float)majorSegments;
        const float theta = u * 2.0f * kPi;
        const float rx = cosf(theta), ry = sinf(theta);
        const float cx = rx * majorRadius, cy = ry * majorRadius;
        for (int j = 0; j <= minorSegments; ++j)
        {
            const float v = (float)j / (float)minorSegments;
            const float phi = v * 2.0f * kPi;
            const float nx = rx * cosf(phi), ny = ry * cosf(phi), nz = sinf(phi);
            PVertex mv;
            mv.x = cx + nx * minorRadius; mv.y = cy + ny * minorRadius; mv.z = nz * minorRadius;
            mv.nx = nx; mv.ny = ny; mv.nz = nz;
            mv.u = u; mv.v = v;
            verts.push_back(mv);
        }
    }
    for (int i = 0; i < majorSegments; ++i)
    {
        for (int j = 0; j < minorSegments; ++j)
        {
            const u32 a = (u32)(i * (minorSegments + 1) + j);
            const u32 b = a + minorSegments + 1;
            const u32 quad[6] = {a, b, a + 1, a + 1, b, b + 1};
            idx.insert(idx.end(), quad, quad + 6);
        }
    }
    finish(out, verts, idx);
}

} // namespace primitives
} // namespace Scene
} // namespace Aurora
