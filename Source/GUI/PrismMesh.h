#pragma once

#include "Math.h"

#include <algorithm>
#include <cmath>

// A triangular prism generated from radius and height. Three rectangular side
// faces, plus triangular caps. Nothing here is a screen position.
enum class PrismFaceId
{
    precision = 0,
    color = 1,
    spectral = 2,
    command = 3,
    foundation = 4
};

struct PrismFace
{
    PrismFaceId id = PrismFaceId::precision;
    int corners = 4;
    Vec3 local[4] {};
    Vec3 normal {};
    Vec3 center {};
};

struct PrismMesh
{
    PrismFace faces[5] {};

    static PrismMesh make()
    {
        // +Y runs from the foundation cap to the command cap.
        // The rectangular chord is twice the cap-to-cap height, so each EQ
        // face is a landscape panel. Neighboring faces stay on the slanted sides.
        constexpr float radius = 1.15f;
        constexpr float halfHeight = 0.50f;
        Vec3 bottom[3], top[3];
        for (int i = 0; i < 3; ++i)
        {
            const float angle = (float) i * 2.0943951f;
            const float x = radius * std::sin (angle);
            const float z = radius * std::cos (angle);
            bottom[i] = { x, -halfHeight, z };
            top[i] = { x, halfHeight, z };
        }

        PrismMesh mesh;
        for (int i = 0; i < 3; ++i)
        {
            const int next = (i + 1) % 3;
            auto& face = mesh.faces[i];
            face.id = static_cast<PrismFaceId> (i);
            face.corners = 4;
            // Viewed from outside: top-left, top-right, bottom-right, bottom-left.
            face.local[0] = top[i];
            face.local[1] = top[next];
            face.local[2] = bottom[next];
            face.local[3] = bottom[i];
            finish (face);
            face.normal = face.normal * -1.0f;
        }

        auto& cap = mesh.faces[3];
        cap.id = PrismFaceId::command;
        cap.corners = 3;
        cap.local[0] = top[0];
        cap.local[1] = top[1];
        cap.local[2] = top[2];
        finish (cap);

        auto& base = mesh.faces[4];
        base.id = PrismFaceId::foundation;
        base.corners = 3;
        base.local[0] = bottom[0];
        base.local[1] = bottom[2];
        base.local[2] = bottom[1];
        finish (base);
        return mesh;
    }

    // Yaw that turns this face's outward normal toward the camera on +Z.
    float frontYaw (int face) const
    {
        const Vec3 normal = faces[face].normal;
        return std::atan2 (-normal.x, normal.z);
    }

private:
    static void finish (PrismFace& face)
    {
        const Vec3 edgeU = face.local[1] - face.local[0];
        const Vec3 edgeV = face.local[face.corners - 1] - face.local[0];
        face.normal = edgeU.cross (edgeV).normalized();
        face.center = {};
        for (int i = 0; i < face.corners; ++i)
            face.center = face.center + face.local[i];
        face.center = face.center * (1.0f / (float) face.corners);
    }
};

struct ProjectedFace
{
    PrismFaceId id = PrismFaceId::precision;
    int corners = 4;
    Vec3 world[4] {};
    Vec3 normal {};
    Vec3 center {};
    float screenX[4] {};
    float screenY[4] {};
    float depth = 0;
    float light = 1;
    bool visible = false;
};

struct PrismProjection
{
    ProjectedFace faces[5] {};
    Mat4 invViewProj {};
    Vec3 camera {};
    int width = 1;
    int height = 1;
    int order[5] { 0, 1, 2, 3, 4 };
};

inline PrismProjection projectPrism (const PrismMesh& mesh, float yaw, float pitch, int width, int height)
{
    PrismProjection projection;
    projection.width = width;
    projection.height = height;
    const float aspect = height > 0 ? (float) width / (float) height : 1.0f;
    const Mat4 model = Mat4::orientation (pitch, yaw);
    // Close enough that the active EQ face fills the window. Pitch pulls back
    // only when a cap is turned toward the camera, so that triangle still fits.
    const Vec3 camera { 0.0f, 0.05f, 2.42f + 1.15f * std::clamp ((std::abs (pitch) - 0.28f) / 0.75f, 0.0f, 1.0f) };
    const Mat4 view = Mat4::lookAt (camera, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f });
    const Mat4 projectionMatrix = Mat4::perspective (0.62f, aspect, 0.06f, 20.0f);
    const Mat4 cameraProjection = projectionMatrix * view;
    const Mat4 viewProj = cameraProjection * model;
    Mat4 inverse;
    if (cameraProjection.invert (inverse))
        projection.invViewProj = inverse;
    projection.camera = camera;
    const Vec3 light = Vec3 { -0.25f, 0.72f, 0.85f }.normalized();

    for (int i = 0; i < 5; ++i)
    {
        const auto& source = mesh.faces[i];
        auto& face = projection.faces[i];
        face.id = source.id;
        face.corners = source.corners;
        face.center = {};
        for (int corner = 0; corner < source.corners; ++corner)
        {
            const Vec4 transformed = model.transform (source.local[corner]);
            face.world[corner] = { transformed.x, transformed.y, transformed.z };
            face.center = face.center + face.world[corner];
            const Vec4 clip = viewProj.transform (source.local[corner]);
            const float invW = clip.w != 0.0f ? 1.0f / clip.w : 0.0f;
            const float ndcX = clip.x * invW;
            const float ndcY = clip.y * invW;
            face.screenX[corner] = (ndcX * 0.5f + 0.5f) * (float) width;
            face.screenY[corner] = (1.0f - (ndcY * 0.5f + 0.5f)) * (float) height;
            face.depth += clip.z * invW;
        }
        face.center = face.center * (1.0f / (float) source.corners);
        face.depth /= (float) source.corners;
        const Vec4 rotatedNormal = model.transform (source.normal, 0.0f);
        face.normal = Vec3 { rotatedNormal.x, rotatedNormal.y, rotatedNormal.z }.normalized();
        const Vec3 towardCamera = (camera - face.center).normalized();
        face.visible = face.normal.dot (towardCamera) > 0.04f;
        const float lambert = face.normal.dot (light);
        face.light = 0.38f + 0.62f * std::fmax (0.0f, lambert);
        projection.order[i] = i;
    }

    for (int i = 0; i < 5; ++i)
        for (int j = i + 1; j < 5; ++j)
            if (projection.faces[projection.order[j]].depth > projection.faces[projection.order[i]].depth)
                std::swap (projection.order[i], projection.order[j]);
    return projection;
}

// Plane hit in face UV. u/v are returned even when the point falls outside the face
// so a drag can continue to the edge. rayHitFace adds the inside test.
inline bool rayToFace (const PrismProjection& projection, int faceIndex, float screenX, float screenY, float& u, float& v)
{
    const auto& face = projection.faces[faceIndex];
    if (face.corners < 3 || projection.width < 1 || projection.height < 1)
        return false;
    const float ndcX = (screenX / (float) projection.width) * 2.0f - 1.0f;
    const float ndcY = 1.0f - (screenY / (float) projection.height) * 2.0f;
    const Vec4 nearClip = projection.invViewProj.transform ({ ndcX, ndcY, -1.0f }, 1.0f);
    const Vec4 farClip = projection.invViewProj.transform ({ ndcX, ndcY, 1.0f }, 1.0f);
    if (std::abs (nearClip.w) < 1.0e-6f || std::abs (farClip.w) < 1.0e-6f)
        return false;
    const Vec3 origin { nearClip.x / nearClip.w, nearClip.y / nearClip.w, nearClip.z / nearClip.w };
    const Vec3 target { farClip.x / farClip.w, farClip.y / farClip.w, farClip.z / farClip.w };
    const Vec3 direction = target - origin;
    const float denom = face.normal.dot (direction);
    if (std::abs (denom) < 1.0e-6f)
        return false;
    const float t = face.normal.dot (face.world[0] - origin) / denom;
    if (t < 0.0f || t > 1.0f)
        return false;
    const Vec3 point = origin + direction * t;
    const Vec3 edgeU = face.world[1] - face.world[0];
    const Vec3 edgeV = face.world[face.corners - 1] - face.world[0];
    const Vec3 rel = point - face.world[0];
    const float uu = edgeU.dot (edgeU), uv = edgeU.dot (edgeV), vv = edgeV.dot (edgeV);
    const float wu = rel.dot (edgeU), wv = rel.dot (edgeV);
    const float det = uu * vv - uv * uv;
    if (std::abs (det) < 1.0e-8f)
        return false;
    u = (wu * vv - wv * uv) / det;
    v = (wv * uu - wu * uv) / det;
    return true;
}

inline bool rayHitFace (const PrismProjection& projection, int faceIndex, float screenX, float screenY, float& u, float& v)
{
    const auto& face = projection.faces[faceIndex];
    if (! face.visible || ! rayToFace (projection, faceIndex, screenX, screenY, u, v))
        return false;
    if (face.corners == 4)
        return u >= -0.02f && v >= -0.02f && u <= 1.02f && v <= 1.02f;
    return u >= -0.02f && v >= -0.02f && (u + v) <= 1.02f;
}
