#include "VisCheck.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>

namespace {
    constexpr uint32_t kLeafThreshold = 4;

    bool LoadTriFile(const std::string& path, std::vector<VisTriangle>& out) {
        std::ifstream in(path, std::ios::binary);
        if (!in)
            return false;

        in.seekg(0, std::ios::end);
        const auto size = in.tellg();
        in.seekg(0, std::ios::beg);
        if (size <= 0 || static_cast<long long>(size) % sizeof(VisTriangle) != 0)
            return false;

        const auto count = static_cast<size_t>(size) / sizeof(VisTriangle);
        out.resize(count);
        in.read(reinterpret_cast<char*>(out.data()), size);
        return in.good();
    }

    inline float SafeInv(float v) {
        return std::fabs(v) > 1e-7f ? (1.0f / v) : (v < 0.0f ? -1e7f : 1e7f);
    }
}

VisCheck::VisCheck(const std::string& triFile) {
    std::vector<VisTriangle> tris;
    if (LoadTriFile(triFile, tris))
        Build(std::move(tris));
}

void VisCheck::Build(std::vector<VisTriangle>&& tris) {
    if (tris.empty())
        return;

    triangles_ = std::move(tris);
    nodes_.clear();
    nodes_.reserve(triangles_.size() * 2);
    BuildRecursive(0, static_cast<uint32_t>(triangles_.size()));
}

uint32_t VisCheck::BuildRecursive(uint32_t start, uint32_t count) {
    const uint32_t nodeIdx = static_cast<uint32_t>(nodes_.size());
    nodes_.push_back({});

    VisAABB bounds = triangles_[start].ComputeAABB();
    for (uint32_t i = 1; i < count; ++i) {
        const auto a = triangles_[start + i].ComputeAABB();
        bounds.min.x = std::min(bounds.min.x, a.min.x);
        bounds.min.y = std::min(bounds.min.y, a.min.y);
        bounds.min.z = std::min(bounds.min.z, a.min.z);
        bounds.max.x = std::max(bounds.max.x, a.max.x);
        bounds.max.y = std::max(bounds.max.y, a.max.y);
        bounds.max.z = std::max(bounds.max.z, a.max.z);
    }
    nodes_[nodeIdx].bounds = bounds;

    if (count <= kLeafThreshold) {
        nodes_[nodeIdx].left_first = start;
        nodes_[nodeIdx].tri_count = count;
        return nodeIdx;
    }

    const VisVec3 diff = bounds.max - bounds.min;
    const int axis = (diff.x > diff.y && diff.x > diff.z) ? 0 : (diff.y > diff.z ? 1 : 2);
    const uint32_t mid = count / 2;

    std::nth_element(
        triangles_.begin() + start,
        triangles_.begin() + start + mid,
        triangles_.begin() + start + count,
        [axis](const VisTriangle& a, const VisTriangle& b) {
            if (axis == 0)
                return (a.v0.x + a.v1.x + a.v2.x) < (b.v0.x + b.v1.x + b.v2.x);
            if (axis == 1)
                return (a.v0.y + a.v1.y + a.v2.y) < (b.v0.y + b.v1.y + b.v2.y);
            return (a.v0.z + a.v1.z + a.v2.z) < (b.v0.z + b.v1.z + b.v2.z);
        }
    );

    const uint32_t leftIdx = BuildRecursive(start, mid);
    const uint32_t rightIdx = BuildRecursive(start + mid, count - mid);
    (void)leftIdx;
    nodes_[nodeIdx].left_first = rightIdx;
    nodes_[nodeIdx].tri_count = 0;
    return nodeIdx;
}

bool VisCheck::AnyHit(const VisVec3& origin, const VisVec3& dir, const VisVec3& invDir, float maxDist) const {
    if (nodes_.empty())
        return false;

    uint32_t stack[64];
    int sp = 0;
    stack[sp++] = 0;

    while (sp > 0) {
        const uint32_t idx = stack[--sp];
        const FlatNode& node = nodes_[idx];

        if (!node.bounds.RayIntersects(origin, invDir, maxDist))
            continue;

        if (node.tri_count > 0) {
            for (uint32_t i = 0; i < node.tri_count; ++i) {
                if (RayIntersectsTriangle(origin, dir, triangles_[node.left_first + i], maxDist))
                    return true;
            }
            continue;
        }

        if (sp + 2 <= 64) {
            stack[sp++] = node.left_first;
            stack[sp++] = idx + 1;
        }
    }

    return false;
}

bool VisCheck::IsPointVisible(const VisVec3& from, const VisVec3& to) const {
    if (!IsReady())
        return false;

    const VisVec3 delta = to - from;
    const float distance = delta.length();
    if (distance < 1e-4f)
        return true;

    constexpr float kOriginPadding = 16.0f;
    if (distance <= kOriginPadding + 1.0f)
        return true;

    const VisVec3 dir = delta / distance;
    const VisVec3 invDir{ SafeInv(dir.x), SafeInv(dir.y), SafeInv(dir.z) };
    const VisVec3 rayOrigin = from + dir * kOriginPadding;
    const float maxTraceDist = distance - kOriginPadding - 1.0f;

    return !AnyHit(rayOrigin, dir, invDir, maxTraceDist);
}

bool VisCheck::RayIntersectsTriangle(const VisVec3& origin, const VisVec3& dir, const VisTriangle& tri, float maxDist) {
    constexpr float kEps = 1e-7f;
    const VisVec3 e1 = tri.v1 - tri.v0;
    const VisVec3 e2 = tri.v2 - tri.v0;
    const VisVec3 h = dir.cross(e2);
    const float a = e1.dot(h);
    if (a > -kEps && a < kEps)
        return false;

    const float f = 1.0f / a;
    const VisVec3 s = origin - tri.v0;
    const float u = f * s.dot(h);
    if (u < 0.0f || u > 1.0f)
        return false;

    const VisVec3 q = s.cross(e1);
    const float v = f * dir.dot(q);
    if (v < 0.0f || u + v > 1.0f)
        return false;

    const float t = f * e2.dot(q);
    return t > kEps && t < maxDist;
}
