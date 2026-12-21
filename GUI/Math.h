#pragma once

#define GLM_FORCE_RADIANS
#define GLM_FORCE_CXX17
#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cmath>

// GLM (column-major, OpenGL clip space) is the math for the prism.
// Vec3 / Mat4 stay the types PrismMesh already calls.
struct Vec3
{
    float x = 0, y = 0, z = 0;
    Vec3() = default;
    constexpr Vec3 (float xIn, float yIn, float zIn) : x (xIn), y (yIn), z (zIn) {}
    explicit Vec3 (glm::vec3 value) : x (value.x), y (value.y), z (value.z) {}
    glm::vec3 toGlm() const { return { x, y, z }; }
    Vec3 operator+ (Vec3 other) const { return Vec3 (toGlm() + other.toGlm()); }
    Vec3 operator- (Vec3 other) const { return Vec3 (toGlm() - other.toGlm()); }
    Vec3 operator* (float scale) const { return Vec3 (toGlm() * scale); }
    float dot (Vec3 other) const { return glm::dot (toGlm(), other.toGlm()); }
    Vec3 cross (Vec3 other) const { return Vec3 (glm::cross (toGlm(), other.toGlm())); }
    float length() const { return glm::length (toGlm()); }
    Vec3 normalized() const
    {
        const float n = length();
        return n > 1.0e-6f ? (*this) * (1.0f / n) : Vec3 {};
    }
};

struct Vec4
{
    float x = 0, y = 0, z = 0, w = 1;
};

struct Mat4
{
    glm::mat4 m { 1.0f };

    static Mat4 identity() { return {}; }

    static Mat4 rotationX (float radians)
    {
        Mat4 result;
        result.m = glm::rotate (glm::mat4 (1.0f), radians, glm::vec3 (1.0f, 0.0f, 0.0f));
        return result;
    }

    static Mat4 rotationY (float radians)
    {
        Mat4 result;
        result.m = glm::rotate (glm::mat4 (1.0f), radians, glm::vec3 (0.0f, 1.0f, 0.0f));
        return result;
    }

    // Pitch then yaw, matching rotationX(pitch) * rotationY(yaw). The quaternion
    // applies yaw first, then pitch, which is the model the camera already used.
    static Mat4 orientation (float pitch, float yaw)
    {
        const glm::quat rotation = glm::angleAxis (pitch, glm::vec3 (1.0f, 0.0f, 0.0f))
                                  * glm::angleAxis (yaw, glm::vec3 (0.0f, 1.0f, 0.0f));
        Mat4 result;
        result.m = glm::mat4_cast (rotation);
        return result;
    }

    static Mat4 lookAt (Vec3 eye, Vec3 target, Vec3 up)
    {
        Mat4 result;
        result.m = glm::lookAt (eye.toGlm(), target.toGlm(), up.toGlm());
        return result;
    }

    // Camera looks down -Z. NDC x/y are -1..1, NDC z is -1 at the near plane.
    static Mat4 perspective (float fovYRadians, float aspect, float nearZ, float farZ)
    {
        Mat4 result;
        result.m = glm::perspective (fovYRadians, aspect, nearZ, farZ);
        return result;
    }

    Mat4 operator* (const Mat4& other) const
    {
        Mat4 result;
        result.m = m * other.m;
        return result;
    }

    Vec4 transform (Vec3 point, float w = 1.0f) const
    {
        const glm::vec4 transformed = m * glm::vec4 (point.x, point.y, point.z, w);
        return { transformed.x, transformed.y, transformed.z, transformed.w };
    }

    bool invert (Mat4& out) const
    {
        if (std::abs (glm::determinant (m)) < 1.0e-8f)
            return false;
        out.m = glm::inverse (m);
        return true;
    }
};

inline float easeQuintic (float t)
{
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

inline float wrapPi (float radians)
{
    const float turn = 6.2831853f;
    while (radians > 3.14159265f)
        radians -= turn;
    while (radians < -3.14159265f)
        radians += turn;
    return radians;
}
