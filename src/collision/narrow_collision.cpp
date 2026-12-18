/**
 * @file narrow_collision.cpp
 * @brief Implementation of narrow-phase collision detection and contact point computation.
 */
#include "collision/narrow_collision.hpp"

#include "mathematics/common.hpp"
#include "mathematics/vector.hpp"

#include <algorithm>
#include <cmath>

// ============================================================================
//  Sphere vs Sphere
// ============================================================================
/**
 * @brief Check narrow collision between two spheres and compute contact properties.
 *
 * Collision occurs if the distance between centers is less than or equal
 * to the sum of their radii.
 *
 * @param s1 Sphere instance.
 * @param s2 Sphere instance.
 * @return true if the spheres intersect, false otherwise.
 */
bool NarrowCollision::computeContact(const Sphere& s1, const Sphere& s2, Contact& contact)
{
    const Vector3D diff  = s2.getCenter() - s1.getCenter();
    const decimal  dist2 = diff.getNormSquare();
    const decimal  rSum  = s1.getRadius() + s2.getRadius();

    if (commonMaths::approxGreaterThan(dist2, rSum * rSum))
    {
        return false;
    }

    const decimal dist = std::sqrt(dist2);

    // Compute normal and penetration
    Vector3D normal = (commonMaths::approxGreaterThan(dist, 0_d)) ? diff / dist : Vector3D(1, 0, 0);

    if ((s1.getPosition() - s2.getPosition()).dotProduct(normal) < 0_d)
        normal = -normal;
    contact.normal      = normal;
    contact.penetration = rSum - dist;

    // Compute contact point
    contact.position = s1.getCenter() + normal * s1.getRadius();

    contact.A = &s1;
    contact.B = &s2;

    return true;
}

// ============================================================================
//  Sphere vs AABB
// ============================================================================
/**
 * @brief Check narrow collision between a sphere and an axis-aligned bounding box (AABB) and compute contact
 * properties.
 *
 * Collision occurs if the closest point on the AABB to the sphere center is smaller than the sphere radius.
 * Test for the two different cases : sphere inside AABB and sphere's center inside AABB. The second needs a
 * special treatment
 *
 * @param sphere Sphere instance.
 * @param aabb AABB instance.
 * @return true if the sphere and AABB intersect, false otherwise.
 */
bool NarrowCollision::computeContact(const Sphere& sphere, const AABB& aabb, Contact& contact)
{
    const Vector3D center = sphere.getCenter();
    const Vector3D min    = aabb.getMin();
    const Vector3D max    = aabb.getMax();
    const decimal  radius = sphere.getRadius();

    // Find the closest point on AABB to sphere center
    Vector3D closestPoint;
    closestPoint[0] = std::max(min[0], std::min(center[0], max[0]));
    closestPoint[1] = std::max(min[1], std::min(center[1], max[1]));
    closestPoint[2] = std::max(min[2], std::min(center[2], max[2]));

    Vector3D delta = center - closestPoint;
    decimal  dist2 = delta.getNormSquare();

    // Standard case : sphere inside AABB
    if (dist2 > 0_d)
    {
        if (commonMaths::approxGreaterThan(dist2, radius * radius))
            return false;

        const decimal dist = std::sqrt(dist2);

        Vector3D normal = (delta / dist);
        if ((sphere.getPosition() - aabb.getPosition()).dotProduct(normal) < 0_d)
            normal = -normal;
        contact.normal      = normal;
        contact.penetration = radius - dist;
        contact.position    = closestPoint;
    }
    // Special case : sphere's center inside AABB
    else
    {
        // Find closest face
        const decimal dxMin = center[0] - min[0];
        const decimal dxMax = max[0] - center[0];
        const decimal dyMin = center[1] - min[1];
        const decimal dyMax = max[1] - center[1];
        const decimal dzMin = center[2] - min[2];
        const decimal dzMax = max[2] - center[2];

        decimal  minDist = dxMin;
        Vector3D normal(-1, 0, 0);

        if (commonMaths::approxSmallerThan(dxMax, minDist))
        {
            minDist = dxMax;
            normal  = Vector3D(1, 0, 0);
        }
        if (commonMaths::approxSmallerThan(dyMin, minDist))
        {
            minDist = dyMin;
            normal  = Vector3D(0, -1, 0);
        }
        if (commonMaths::approxSmallerThan(dyMax, minDist))
        {
            minDist = dyMax;
            normal  = Vector3D(0, 1, 0);
        }
        if (commonMaths::approxSmallerThan(dzMin, minDist))
        {
            minDist = dzMin;
            normal  = Vector3D(0, 0, -1);
        }
        if (commonMaths::approxSmallerThan(dzMax, minDist))
        {
            minDist = dzMax;
            normal  = Vector3D(0, 0, 1);
        }

        // If sphere does not reach the nearest face, there is no collisionE
        if (commonMaths::approxSmallerOrEqualThan(radius, minDist) && !commonMaths::approxEqual(radius, 0_d))
        {
            return false;
        }

        if ((sphere.getPosition() - aabb.getPosition()).dotProduct(normal) < 0_d)
            normal = -normal;
        contact.normal      = normal;
        contact.penetration = radius - minDist;
        contact.position    = center + normal * minDist;
    }

    contact.A = &sphere;
    contact.B = &aabb;

    return true;
}

// ============================================================================
//  Sphere vs Plane
// ============================================================================
/**
 * @brief Check narrow collision between a sphere and a finite plane and compute contact properties.
 *
 * Collision occurs if the sphere's center-to-plane distance is smaller than the sphere radius, and if the
 * projection of the sphere center onto the plane lies within its rectangle bounds.
 *
 * @param sphere Sphere instance.
 * @param plane Plane instance.
 * @return true if the sphere and plane intersect, false otherwise.
 */
bool NarrowCollision::computeContact(const Sphere& sphere, const Plane& plane, Contact& contact)
{
    Vector3D       planeNormal  = plane.getNormal();
    const Vector3D sphereCenter = sphere.getCenter();
    const decimal  sphereRadius = sphere.getRadius();

    // 1) Check distance using plane equation
    const Vector3D planeToSphere = sphereCenter - plane.getPosition();
    const decimal  signedDist    = planeToSphere.dotProduct(planeNormal);

    // Early exit: sphere completely behind or too far in front
    if (commonMaths::approxSmallerThan(signedDist, -sphereRadius) ||
        commonMaths::approxGreaterThan(signedDist, sphereRadius))
    {
        return false;
    }

    // 2) Project onto plane and check bounds with radius padding
    const Vector3D proj  = sphereCenter - signedDist * plane.getNormal();
    const Vector3D local = proj - plane.getPosition();

    const decimal s = local.dotProduct(plane.getU());
    const decimal t = local.dotProduct(plane.getV());

    // Check bounds with radius consideration
    const decimal effectiveHalfWidth  = plane.getHalfWidth() + sphereRadius;
    const decimal effectiveHalfHeight = plane.getHalfHeight() + sphereRadius;

    if (commonMaths::approxGreaterThan(commonMaths::absVal(s), effectiveHalfWidth) ||
        commonMaths::approxGreaterThan(commonMaths::absVal(t), effectiveHalfHeight))
    {
        return false;
    }

    // 3) Exact distance to clamped point
    const decimal clampedS = std::clamp(s, -plane.getHalfWidth(), plane.getHalfWidth());
    const decimal clampedT = std::clamp(t, -plane.getHalfHeight(), plane.getHalfHeight());

    const Vector3D closestPoint = plane.getPosition() + clampedS * plane.getU() + clampedT * plane.getV();
    const Vector3D delta        = closestPoint - sphereCenter;
    const decimal  dist2        = delta.dotProduct(delta);

    // Collision if within radius
    if (commonMaths::approxGreaterThan(dist2, sphere.getRadius() * sphere.getRadius()))
        return false;

    decimal    dist = delta.getNorm();
    const bool insideFace =
        commonMaths::approxSmallerOrEqualThan(commonMaths::absVal(s), plane.getHalfWidth()) &&
        commonMaths::approxSmallerOrEqualThan(commonMaths::absVal(t), plane.getHalfHeight());

    Vector3D normal;
    if (insideFace)
    {
        normal = commonMaths::approxGreaterThan(signedDist, 0_d) ? planeNormal : -planeNormal;
    }
    else
    {
        normal = (delta / dist);
    }

    if ((sphere.getPosition() - plane.getPosition()).dotProduct(normal) < 0_d)
        normal = -normal;
    contact.normal      = normal;
    contact.penetration = sphereRadius - dist;
    contact.position    = closestPoint;
    contact.penetration = sphere.getRadius() - dist;
    contact.A           = &sphere;
    contact.B           = &plane;
    return true;
}

// ============================================================================
//  AABB vs AABB
// ============================================================================
/**
 * @brief Check narrow collision between two aabb.
 *
 * Collision occurs if they overlap on each axis simultaneously and compute contact properties.
 *
 * @param a1 AABB instance.
 * @param a2 AABB instance.
 * @return true if the AABBs intersect, false otherwise.
 */
bool NarrowCollision::computeContact(const AABB& a1, const AABB& a2, Contact& contact)
{
    const Vector3D a1Min = a1.getMin();
    const Vector3D a1Max = a1.getMax();
    const Vector3D a2Min = a2.getMin();
    const Vector3D a2Max = a2.getMax();

    // Check overlap on each axis
    const decimal overlapX = std::min(a1Max[0], a2Max[0]) - std::max(a1Min[0], a2Min[0]);
    if (commonMaths::approxSmallerThan(overlapX, 0_d))
        return false;

    const decimal overlapY = std::min(a1Max[1], a2Max[1]) - std::max(a1Min[1], a2Min[1]);
    if (commonMaths::approxSmallerThan(overlapY, 0_d))
        return false;

    const decimal overlapZ = std::min(a1Max[2], a2Max[2]) - std::max(a1Min[2], a2Min[2]);
    if (commonMaths::approxSmallerThan(overlapZ, 0_d))
        return false;

    // Penetration value and axis
    decimal  penetration = overlapX;
    Vector3D normal(1, 0, 0);

    const Vector3D centerDelta = a2.getPosition() - a1.getPosition();

    if (overlapY < penetration)
    {
        penetration = overlapY;
        normal      = Vector3D(0, 1, 0);
    }
    if (overlapZ < penetration)
    {
        penetration = overlapZ;
        normal      = Vector3D(0, 0, 1);
    }

    // Normal orientation
    if (commonMaths::approxSmallerThan(normal.dotProduct(centerDelta), 0_d))
        normal = -normal;

    // Contact point
    const Vector3D contactMin(std::max(a1Min[0], a2Min[0]), std::max(a1Min[1], a2Min[1]),
                              std::max(a1Min[2], a2Min[2]));

    const Vector3D contactMax(std::min(a1Max[0], a2Max[0]), std::min(a1Max[1], a2Max[1]),
                              std::min(a1Max[2], a2Max[2]));

    contact.position = (contactMin + contactMax) * 0.5_d;
    if ((a1.getPosition() - a2.getPosition()).dotProduct(normal) < 0_d)
        normal = -normal;
    contact.normal      = normal;
    contact.penetration = penetration;

    contact.A = &a1;
    contact.B = &a2;

    return true;
}

// ============================================================================
//  AABB vs Plane
// ============================================================================
/**
 * @brief Check narrow collision between an aabb and a finite plane and compute contact properties.
 *
 * Collision occurs if no separating axis exists between the AABB and the finite rectangle (separating axis
 * theorem). Candidates: plane normal, rectangle axes, AABB face normals and the cross products of their edges.
 *
 * @param aabb AABB instance.
 * @param plane Plane instance.
 * @return true if the AABB and the Plane intersect, false otherwise.
 */
bool NarrowCollision::computeContact(const AABB& aabb, const Plane& plane, Contact& contact)
{
    const Vector3D aabbPosition = aabb.getPosition();
    const Vector3D aabbExtents  = aabb.getHalfExtents();

    const Vector3D planeNormal = plane.getNormal().getNormalised();
    const Vector3D planeAxisU  = plane.getU().getNormalised();
    const Vector3D planeAxisV  = plane.getV().getNormalised();

    // AABB vs infinite plane
    const decimal r = aabbExtents.dotProduct(planeNormal.getAbsolute());

    const decimal dist = (aabbPosition - plane.getPosition()).dotProduct(planeNormal);

    if (commonMaths::approxGreaterThan(commonMaths::absVal(dist), r))
        return false;

    // Finite rectangle: look for a separating axis among the remaining candidates
    const Vector3D d = aabbPosition - plane.getPosition();

    const auto isSeparatedAlong = [&](const Vector3D& axis)
    {
        const decimal aabbProj = aabbExtents.dotProduct(axis.getAbsolute());
        const decimal rectProj = plane.getHalfWidth() * commonMaths::absVal(planeAxisU.dotProduct(axis)) +
                                 plane.getHalfHeight() * commonMaths::absVal(planeAxisV.dotProduct(axis));
        return commonMaths::approxGreaterThan(commonMaths::absVal(d.dotProduct(axis)), aabbProj + rectProj);
    };

    if (isSeparatedAlong(planeAxisU) || isSeparatedAlong(planeAxisV))
        return false;

    for (const Vector3D& aabbAxis :
         { Vector3D(1_d, 0_d, 0_d), Vector3D(0_d, 1_d, 0_d), Vector3D(0_d, 0_d, 1_d) })
    {
        if (isSeparatedAlong(aabbAxis) || isSeparatedAlong(aabbAxis.crossProduct(planeAxisU)) ||
            isSeparatedAlong(aabbAxis.crossProduct(planeAxisV)))
            return false;
    }

    // Contact
    Vector3D normal = (dist < 0_d) ? planeNormal : -planeNormal;
    if ((aabb.getPosition() - plane.getPosition()).dotProduct(normal) < 0_d)
        normal = -normal;
    contact.normal      = normal;
    contact.penetration = r - commonMaths::absVal(dist);
    contact.position    = aabbPosition - dist * planeNormal;
    contact.A           = &aabb;
    contact.B           = &plane;

    return true;
}

// ============================================================================
//  Plane vs Plane
// ============================================================================
/**
 * @brief Check narrow collision between two finite planes and compute contact properties.
 *
 * Collision occurs if the associated infinite planes intersects (they are not parallel), and if the
 * intersection line passes through both rectangles' bounds.
 *
 * @param p1 Plane instance.
 * @param p2 Plane instance.
 * @return true if the planes intersect, false otherwise.
 */
bool NarrowCollision::computeContact(const Plane& p1, const Plane& p2, Contact& contact)
{
    const Vector3D planeNormal1 = p1.getNormal().getNormalised();
    const Vector3D planeNormal2 = p2.getNormal().getNormalised();

    const Vector3D dir  = planeNormal1.crossProduct(planeNormal2);
    const decimal  dir2 = dir.getNormSquare();

    // Parallel / coplanar
    if (commonMaths::approxEqual(dir2, 0_d))
    {
        const decimal d = planeNormal1.dotProduct(p2.getPosition() - p1.getPosition());
        if (!commonMaths::approxEqual(d, 0_d))
            return false;

        // Coplanar rectangles
        auto corner = [](const Plane& P, decimal su, decimal sv)
        {
            return P.getPosition() + P.getU() * (su * P.getHalfWidth()) + P.getV() * (sv * P.getHalfHeight());
        };

        std::array<Vector3D, 4> A = { corner(p1, -1_d, -1_d), corner(p1, 1_d, -1_d), corner(p1, 1_d, 1_d),
                                      corner(p1, -1_d, 1_d) };

        std::array<Vector3D, 4> B = { corner(p2, -1_d, -1_d), corner(p2, 1_d, -1_d), corner(p2, 1_d, 1_d),
                                      corner(p2, -1_d, 1_d) };

        std::array<Vector3D, 4> axes = { p1.getU().getNormalised(), p1.getV().getNormalised(),
                                         p2.getU().getNormalised(), p2.getV().getNormalised() };

        auto project = [](const Vector3D& axis, const auto& verts)
        {
            decimal min = axis.dotProduct(verts[0]);
            decimal max = min;
            for (std::size_t i = 1; i < 4; ++i)
            {
                decimal v = axis.dotProduct(verts[i]);
                min       = std::min(min, v);
                max       = std::max(max, v);
            }
            return std::pair { min, max };
        };

        for (const Vector3D& axis : axes)
        {
            auto IA = project(axis, A);
            auto IB = project(axis, B);

            if (commonMaths::approxSmallerThan(IA.second, IB.first) ||
                commonMaths::approxSmallerThan(IB.second, IA.first))
                return false;
        }

        // overlap confirmed
        contact.position = (p1.getPosition() + p2.getPosition()) * 0.5_d;
        Vector3D normal  = p1.getNormal().getNormalised();
        if ((p1.getPosition() - p2.getPosition()).dotProduct(normal) < 0_d)
            normal = -normal;
        contact.normal      = normal;
        contact.penetration = 0_d;
        contact.A           = &p1;
        contact.B           = &p2;
        return true;
    }

    // Intersection line
    const decimal d1 = planeNormal1.dotProduct(p1.getPosition());
    const decimal d2 = planeNormal2.dotProduct(p2.getPosition());

    const Vector3D P0 = ((planeNormal2 * d1 - planeNormal1 * d2).crossProduct(dir)) / dir2;

    auto interval = [&](const Plane& P) -> std::optional<std::pair<decimal, decimal>>
    {
        const Vector3D C = P.getPosition();
        const Vector3D u = P.getU().getNormalised();
        const Vector3D v = P.getV().getNormalised();

        auto axis = [&](decimal s0, decimal s1, decimal h) -> std::optional<std::pair<decimal, decimal>>
        {
            if (commonMaths::approxEqual(s1, 0_d))
                return commonMaths::absVal(s0) <= h ? std::optional { std::make_pair(-INFINITY, INFINITY) }
                                                    : std::nullopt;

            decimal a = (-h - s0) / s1;
            decimal b = (h - s0) / s1;
            if (a > b)
                std::swap(a, b);
            return std::make_pair(a, b);
        };

        auto Iu = axis((P0 - C).dotProduct(u), dir.dotProduct(u), P.getHalfWidth());
        auto Iv = axis((P0 - C).dotProduct(v), dir.dotProduct(v), P.getHalfHeight());
        if (!Iu || !Iv)
            return std::nullopt;

        return std::make_pair(std::max(Iu->first, Iv->first), std::min(Iu->second, Iv->second));
    };

    auto I1 = interval(p1);
    auto I2 = interval(p2);
    if (!I1 || !I2)
        return false;

    const decimal t0 = std::max(I1->first, I2->first);
    const decimal t1 = std::min(I1->second, I2->second);
    if (commonMaths::approxGreaterThan(t0, t1))
        return false;

    Vector3D normal = planeNormal2;
    if ((p1.getPosition() - p2.getPosition()).dotProduct(normal) < 0_d)
        normal = -normal;
    contact.position    = P0 + dir * ((t0 + t1) * 0.5_d);
    contact.normal      = normal;
    contact.penetration = 0_d;
    contact.A           = &p1;
    contact.B           = &p2;
    return true;
}
