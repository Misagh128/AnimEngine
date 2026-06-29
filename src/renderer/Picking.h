#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <vector>
#include <cmath>

struct Ray {
    glm::vec3 origin;
    glm::vec3 direction;
};

inline Ray screenToRay(float mouseX, float mouseY,
                        float vpX,    float vpY,
                        float vpW,    float vpH,
                        const glm::mat4& view,
                        const glm::mat4& projection)
{
    float ndcX = ((mouseX - vpX) / vpW) * 2.0f - 1.0f;
    float ndcY = 1.0f - ((mouseY - vpY) / vpH) * 2.0f;

    glm::vec4 rayClip  = glm::vec4(ndcX, ndcY, -1.0f, 1.0f);
    glm::vec4 rayEye   = glm::inverse(projection) * rayClip;
    rayEye             = glm::vec4(rayEye.x, rayEye.y, -1.0f, 0.0f);
    glm::vec3 rayWorld = glm::normalize(glm::vec3(glm::inverse(view) * rayEye));
    glm::vec3 camPos   = glm::vec3(glm::inverse(view)[3]);

    return { camPos, rayWorld };
}

inline bool rayIntersectsAABB(const Ray& ray,
                               const glm::vec3& center,
                               const glm::vec3& halfSize)
{
    glm::vec3 minB = center - halfSize;
    glm::vec3 maxB = center + halfSize;

    float tmin = -1e30f, tmax = 1e30f;
    for (int i = 0; i < 3; i++) {
        if (std::abs(ray.direction[i]) < 1e-6f) {
            if (ray.origin[i] < minB[i] || ray.origin[i] > maxB[i])
                return false;
        } else {
            float t1 = (minB[i] - ray.origin[i]) / ray.direction[i];
            float t2 = (maxB[i] - ray.origin[i]) / ray.direction[i];
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) return false;
        }
    }
    return tmax > 0.0f;
}

// ─── OBB ray intersection ─────────────────────────────────────────────────────
// Fix #4: The previous AABB test used only obj.scale and ignored rotation,
// so a rotated plane or mesh had an axis-aligned phantom bounding box.
// This OBB test transforms the ray into the object's local space and does
// the AABB test there — correctly handling arbitrary rotations.
inline bool rayIntersectsOBB(const Ray& ray,
                              const glm::vec3& center,
                              const glm::vec3& halfSize,
                              const glm::quat& rotation)
{
    // Build inverse of object-space transform (rotation only — we already
    // pass center separately so no translation needed here)
    glm::mat3 R    = glm::mat3_cast(rotation);
    glm::mat3 Rinv = glm::transpose(R);   // orthonormal → inverse = transpose

    // Transform ray into object-local space
    glm::vec3 localOrigin = Rinv * (ray.origin - center);
    glm::vec3 localDir    = Rinv * ray.direction;   // no normalize needed

    // AABB test in local space (center = 0)
    Ray localRay{ localOrigin, localDir };
    return rayIntersectsAABB(localRay, glm::vec3(0.0f), halfSize);
}

inline bool rayIntersectsSphere(const Ray& ray,
                                 const glm::vec3& center,
                                 float radius)
{
    glm::vec3 oc  = ray.origin - center;
    float     a   = glm::dot(ray.direction, ray.direction);
    float     b   = 2.0f * glm::dot(oc, ray.direction);
    float     c   = glm::dot(oc, oc) - radius * radius;
    float     dis = b * b - 4.0f * a * c;
    if (dis < 0.0f) return false;
    float t = (-b - std::sqrt(dis)) / (2.0f * a);
    return t > 0.0f;
}

template<typename T>
inline int pickObject(const Ray& ray, const std::vector<T>& objects) {
    int   bestIndex = -1;
    float bestDist  = 1e30f;

    for (int i = 0; i < (int)objects.size(); i++) {
        const auto& obj = objects[i];
        if (!obj.visible) continue;
        if (obj.locked)   continue;

        bool  hit  = false;
        float dist = 0.0f;

        if (obj.type == NodeType::PointLight) {
            hit  = rayIntersectsSphere(ray, obj.position, 0.12f);
            dist = glm::length(obj.position - ray.origin);
        } else {
            // Fix #4: use OBB test — correctly handles rotated objects
            glm::vec3 halfSize = obj.scale * obj.internalScale * 0.5f;
            hit  = rayIntersectsOBB(ray, obj.position, halfSize, obj.rotation);
            dist = glm::length(obj.position - ray.origin);
        }

        if (hit && dist < bestDist) {
            bestDist  = dist;
            bestIndex = i;
        }
    }
    return bestIndex;
}
