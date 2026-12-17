#pragma once

#include <algorithm>
#include <cmath>

struct VisVec3 {
    float x{}, y{}, z{};

    VisVec3() = default;
    VisVec3(float x, float y, float z) : x(x), y(y), z(z) {}

    VisVec3 operator+(const VisVec3& o) const { return { x + o.x, y + o.y, z + o.z }; }
    VisVec3 operator-(const VisVec3& o) const { return { x - o.x, y - o.y, z - o.z }; }
    VisVec3 operator*(float f) const { return { x * f, y * f, z * f }; }
    VisVec3 operator/(float f) const { return { x / f, y / f, z / f }; }

    float dot(const VisVec3& o) const { return x * o.x + y * o.y + z * o.z; }
    VisVec3 cross(const VisVec3& o) const {
        return {
            y * o.z - z * o.y,
            z * o.x - x * o.z,
            x * o.y - y * o.x
        };
    }

    float length() const { return std::sqrt(x * x + y * y + z * z); }
};

struct VisAABB {
    VisVec3 min, max;

    bool RayIntersects(const VisVec3& origin, const VisVec3& invDir, float maxDist) const {
        const float tx1 = (min.x - origin.x) * invDir.x;
        const float tx2 = (max.x - origin.x) * invDir.x;
        float tmin = std::min(tx1, tx2);
        float tmax = std::max(tx1, tx2);

        const float ty1 = (min.y - origin.y) * invDir.y;
        const float ty2 = (max.y - origin.y) * invDir.y;
        tmin = std::max(tmin, std::min(ty1, ty2));
        tmax = std::min(tmax, std::max(ty1, ty2));

        const float tz1 = (min.z - origin.z) * invDir.z;
        const float tz2 = (max.z - origin.z) * invDir.z;
        tmin = std::max(tmin, std::min(tz1, tz2));
        tmax = std::min(tmax, std::max(tz1, tz2));

        return tmax >= 0.0f && tmin <= tmax && tmin <= maxDist;
    }
};

struct VisTriangle {
    VisVec3 v0, v1, v2;

    VisAABB ComputeAABB() const {
        return {
            { std::min({ v0.x, v1.x, v2.x }), std::min({ v0.y, v1.y, v2.y }), std::min({ v0.z, v1.z, v2.z }) },
            { std::max({ v0.x, v1.x, v2.x }), std::max({ v0.y, v1.y, v2.y }), std::max({ v0.z, v1.z, v2.z }) }
        };
    }
};
