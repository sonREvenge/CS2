#pragma once

#include "VisMath.hpp"

#include <cstdint>
#include <string>
#include <vector>

class VisCheck {
public:
    VisCheck() = default;
    explicit VisCheck(const std::string& triFile);

    bool IsReady() const { return !nodes_.empty(); }
    size_t TriangleCount() const { return triangles_.size(); }

    bool IsPointVisible(const VisVec3& from, const VisVec3& to) const;

private:
    struct FlatNode {
        VisAABB bounds;
        uint32_t left_first = 0;
        uint32_t tri_count = 0;
    };

    std::vector<VisTriangle> triangles_;
    std::vector<FlatNode> nodes_;

    void Build(std::vector<VisTriangle>&& tris);
    uint32_t BuildRecursive(uint32_t start, uint32_t count);
    bool AnyHit(const VisVec3& origin, const VisVec3& dir, const VisVec3& invDir, float maxDist) const;
    static bool RayIntersectsTriangle(const VisVec3& origin, const VisVec3& dir, const VisTriangle& tri, float maxDist);
};
