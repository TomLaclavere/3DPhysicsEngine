#include "collision/collision_response.hpp"
#include "mathematics/common.hpp"
#include "mathematics/vector.hpp"
#include "objects/aabb.hpp"
#include "objects/object.hpp"
#include "objects/plane.hpp"
#include "objects/sphere.hpp"
#include "test_functions.hpp"

#include <gtest/gtest.h>

TEST(CollisionResponseTest, ReturnCases)
{
    // Using spheres to test return cases for simplicity
    Sphere  A;
    Sphere  B;
    Contact contact;

    A.setMass(1_d);
    B.setMass(1_d);

    EXPECT_TRUE(A.computeCollision(B, contact));

    Vector3D posA = A.getPosition();
    Vector3D posB = B.getPosition();

    // penetration < slop
    decimal slop    = contact.penetration; // exactly equal → early return
    decimal percent = 0.8_d;

    positionCorrection(A, B, contact, percent, slop);

    EXPECT_VECTOR_EQ(posA, A.getPosition());
    EXPECT_VECTOR_EQ(posB, B.getPosition());

    // Sum of inverse masses <= 0
    A.setMass(0_d);
    B.setMass(-1_d);

    positionCorrection(A, B, contact, percent, slop);

    EXPECT_VECTOR_EQ(posA, A.getPosition());
    EXPECT_VECTOR_EQ(posB, B.getPosition());

    // Objects separating
    A.setPosition(Vector3D(1_d, 0_d, 0_d));
    A.setSize(Vector3D(2_d));
    B.setPosition(Vector3D(-1_d, 0_d, 0_d));
    B.setSize(Vector3D(2_d));

    Vector3D velA = Vector3D(1_d, 0_d, 0_d);
    Vector3D velB = Vector3D(-1_d, 0_d, 0_d);
    A.setVelocity(velA);
    B.setVelocity(velB);

    // Define restitution
    Material mat;
    mat.setRestitution(1_d);
    A.setMaterial(mat);
    B.setMaterial(mat);

    reboundCollision(A, B, contact);

    EXPECT_VECTOR_EQ(velA, A.getVelocity());
    EXPECT_VECTOR_EQ(velB, B.getVelocity());
}

// ----------------------- X vs X Collisions -----------------------

// Sphere vs Sphere

TEST(CollisionResponseTest, SphereSpherePenetrationResponse)
{
    Sphere A(Vector3D(-0.5_d, 0_d, 0_d), 1_d);
    Sphere B(Vector3D(0.5_d, 0_d, 0_d), 2_d);

    A.setMass(1_d);
    B.setMass(1_d);

    Contact contactBefore;
    EXPECT_TRUE(A.computeCollision(B, contactBefore));

    decimal initialPenetration = contactBefore.penetration;

    EXPECT_TRUE(commonMaths::approxGreaterThan(initialPenetration, 0_d));

    positionCorrection(A, B, contactBefore, 1_d, 0_d);

    // Recompute contact after correction
    Contact contactAfter;
    EXPECT_TRUE(A.computeCollision(B, contactAfter));

    EXPECT_DECIMAL_EQ(contactAfter.penetration, 0_d);
}

TEST(CollisionResponseTest, SphereSphereElasticCollision)
{
    // Along X axis
    Sphere A(Vector3D(-1_d, 0_d, 0_d), 2_d);
    Sphere B(Vector3D(1_d, 0_d, 0_d), 2_d);

    A.setRestitutionCst(1_d);
    B.setRestitutionCst(1_d);

    A.setMass(1_d);
    B.setMass(1_d);

    A.setVelocity(Vector3D(1_d, 0_d, 0_d));
    B.setVelocity(Vector3D(-1_d, 0_d, 0_d));

    Contact contactAB;
    EXPECT_TRUE(A.computeCollision(B, contactAB));

    reboundCollision(A, B, contactAB); // restitution = 1

    EXPECT_DECIMAL_EQ(A.getVelocity().getX(), -1_d);
    EXPECT_DECIMAL_EQ(B.getVelocity().getX(), 1_d);

    // Different masses
    Sphere sphereC(Vector3D(0_d, 2_d, 0_d), 2_d, Vector3D(0_d, 4_d, 0_d), 3_d);
    Sphere sphereD(Vector3D(0_d, 4_d, 0_d), 2_d, Vector3D(0_d, -4_d, 0_d), 1_d);

    Contact contactCD;
    EXPECT_TRUE(sphereC.computeCollision(sphereD, contactCD));

    sphereC.setRestitutionCst(1_d);
    sphereD.setRestitutionCst(1_d);

    reboundCollision(sphereC, sphereD, contactCD);

    EXPECT_DECIMAL_EQ(0_d, sphereC.getVelocity().getY());
    EXPECT_DECIMAL_EQ(8_d, sphereD.getVelocity().getY());

    // 3D collision
    Sphere sphere1(Vector3D(2_d, 2_d, 1_d), 2_d, Vector3D(-1_d), 10_d);
    Sphere sphere2(Vector3D(2_d, 2_d, -1_d), 2_d, Vector3D(1_d), 10_d);

    Contact contact12;
    EXPECT_TRUE(sphere1.computeCollision(sphere2, contact12));

    sphere1.setRestitutionCst(1_d);
    sphere2.setRestitutionCst(1_d);

    reboundCollision(sphere1, sphere2, contact12);

    EXPECT_VECTOR_EQ(Vector3D(-1_d, -1_d, 1_d), sphere1.getVelocity());
    EXPECT_VECTOR_EQ(Vector3D(1_d, 1_d, -1_d), sphere2.getVelocity());
}

TEST(CollisionResponseTest, SphereSphereInelasticCollision)
{
    // Along X axis
    Sphere A(Vector3D(-1_d, 0_d, 0_d), 2_d);
    Sphere B(Vector3D(1_d, 0_d, 0_d), 2_d);

    A.setRestitutionCst(0.5_d);
    B.setRestitutionCst(0.5_d);

    A.setMass(1_d);
    B.setMass(1_d);

    A.setVelocity(Vector3D(1_d, 0_d, 0_d));
    B.setVelocity(Vector3D(-1_d, 0_d, 0_d));

    Contact contactAB;
    EXPECT_TRUE(A.computeCollision(B, contactAB));

    reboundCollision(A, B, contactAB); // restitution = 0.5

    EXPECT_DECIMAL_EQ(A.getVelocity().getX(), -0.5);
    EXPECT_DECIMAL_EQ(B.getVelocity().getX(), 0.5);
}

TEST(CollisionResponseTest, SphereSphereSymmetry)
{
    // Collision AB
    Sphere A(Vector3D(-1_d, 0_d, 0_d), 2_d);
    Sphere B(Vector3D(1_d, 0_d, 0_d), 2_d);

    A.setRestitutionCst(1_d);
    B.setRestitutionCst(1_d);

    A.setMass(1_d);
    B.setMass(1_d);

    A.setVelocity(Vector3D(1_d, 0_d, 0_d));
    B.setVelocity(Vector3D(-1_d, 0_d, 0_d));

    Contact contactAB;
    EXPECT_TRUE(A.computeCollision(B, contactAB));

    reboundCollision(A, B, contactAB); // restitution = 1

    EXPECT_DECIMAL_EQ(A.getVelocity().getX(), -1_d);
    EXPECT_DECIMAL_EQ(B.getVelocity().getX(), 1_d);

    // Collision BA
    A.setVelocity(Vector3D(1_d, 0_d, 0_d));
    B.setVelocity(Vector3D(-1_d, 0_d, 0_d));

    Contact contactBA;
    EXPECT_TRUE(B.computeCollision(A, contactBA));

    reboundCollision(B, A, contactBA);

    EXPECT_DECIMAL_EQ(A.getVelocity().getX(), -1_d);
    EXPECT_DECIMAL_EQ(B.getVelocity().getX(), 1_d);
}

// Plane vs Plane
TEST(CollisionResponseTest, PlanePlaneCollision)
{
    Plane planeA(Vector3D(0_d, 0_d, 0_d), Vector3D(1_d, 2_d, 0_d), Vector3D(0_d, 0_d, -1_d));
    Plane planeB(Vector3D(0_d, 0_d, 0_d), Vector3D(1_d, 2_d, 0_d), Vector3D(0_d, 0_d, 1_d));

    planeA.setRestitutionCst(1_d);
    planeB.setRestitutionCst(1_d);

    planeA.setMass(1_d);
    planeB.setMass(1_d);

    planeA.setVelocity(Vector3D(0_d, 0_d, 1_d));
    planeB.setVelocity(Vector3D(0_d, 0_d, -1_d));

    Contact contact;
    EXPECT_TRUE(planeA.computeCollision(planeB, contact));

    reboundCollision(planeA, planeB, contact);

    EXPECT_VECTOR_EQ(Vector3D(0_d, 0_d, -1_d), planeA.getVelocity());
    EXPECT_VECTOR_EQ(Vector3D(0_d, 0_d, 1_d), planeB.getVelocity());
}

// AABB vs AABB
TEST(CollisionResponseTest, AABBAABBCollision)
{
    AABB boxA(Vector3D(-1_d, -1_d, -1_d), Vector3D(1_d, 1_d, 1_d));
    AABB boxB(Vector3D(0.5_d, 0.5_d, 0.5_d), Vector3D(2_d, 2_d, 2_d));

    boxA.setRestitutionCst(1_d);
    boxB.setRestitutionCst(1_d);

    boxA.setMass(1_d);
    boxB.setMass(1_d);

    boxA.setVelocity(Vector3D(1_d, 0_d, 0_d));
    boxB.setVelocity(Vector3D(-1_d, 0_d, 0_d));

    Contact contact;
    EXPECT_TRUE(boxA.computeCollision(boxB, contact));

    reboundCollision(boxA, boxB, contact);

    EXPECT_VECTOR_EQ(Vector3D(-1_d, 0_d, 0_d), boxA.getVelocity());
    EXPECT_VECTOR_EQ(Vector3D(1_d, 0_d, 0_d), boxB.getVelocity());
}

// ----------------------- X vs Y Collisions -----------------------

// Sphere vs Plane

TEST(CollisionResponseTest, SpherePlaneCollision)
{
    Sphere sphere(Vector3D(0_d, 0_d, 2_d), 4_d);
    Plane  plane(Vector3D(0_d, 0_d, 0_d), Vector3D(1_d, 1_d, 0_d), Vector3D(0_d, 0_d, 1_d));

    sphere.setRestitutionCst(1_d);
    plane.setRestitutionCst(1_d);

    sphere.setMass(2_d);
    plane.setMass(0_d); // immovable

    sphere.setVelocity(Vector3D(0_d, 0_d, -10_d));

    Contact contact;
    EXPECT_TRUE(sphere.computeCollision(plane, contact));
    EXPECT_VECTOR_EQ(contact.normal, Vector3D(0_d, 0_d, 1_d));

    reboundCollision(sphere, plane, contact); // restitution = 1

    EXPECT_VECTOR_EQ(Vector3D(0_d, 0_d, 10_d), sphere.getVelocity());
}

// Plane passed first: the narrow phase swaps the pair, so contact.A is the sphere, not the first argument.
// Position correction must still push the sphere out of the plane, not deeper into it.
TEST(CollisionResponseTest, PlaneSpherePositionCorrectionOrder)
{
    Plane  plane(Vector3D(0_d, 0_d, 0_d), Vector3D(10_d, 10_d, 0_d), Vector3D(0_d, 0_d, 1_d));
    Sphere sphere(Vector3D(0_d, 0_d, 0.4_d), 1_d); // radius 0.5: penetration 0.1 > slop

    plane.setMass(0_d); // immovable
    sphere.setMass(1_d);

    Contact contact;
    EXPECT_TRUE(plane.computeCollision(sphere, contact));

    reboundCollision(plane, sphere, contact);

    EXPECT_GT(sphere.getPosition().getZ(), 0.4_d);
}

// Sphere vs AABB
TEST(CollisionResponseTest, SphereAABBCollision)
{
    Sphere sphere(Vector3D(0_d, 0_d, 0_d), 1_d);
    AABB   box(Vector3D(0_d, -0.5_d, 0_d), Vector3D(0.5_d));

    sphere.setRestitutionCst(1_d);
    box.setRestitutionCst(1_d);

    sphere.setMass(1_d);
    box.setMass(1_d);

    sphere.setVelocity(Vector3D(0_d, -2_d, 0_d));
    box.setVelocity(Vector3D(0_d, 2_d, 0_d));

    Contact contact;
    EXPECT_TRUE(sphere.computeCollision(box, contact));

    reboundCollision(sphere, box, contact);

    EXPECT_VECTOR_EQ(Vector3D(0_d, 2_d, 0_d), sphere.getVelocity());
    EXPECT_VECTOR_EQ(Vector3D(0_d, -2_d, 0_d), box.getVelocity());
}

// AABB vs Plane
TEST(CollisionResponseTest, AABBPlaneCollision)
{
    AABB  box(Vector3D(-0_d, -0_d, 1_d), Vector3D(2_d));
    Plane plane(Vector3D(0_d, 0_d, 0_d), Vector3D(1_d, 0_d, 0_d), Vector3D(0_d, 0_d, 1_d));

    box.setRestitutionCst(1_d);
    plane.setRestitutionCst(1_d);

    box.setMass(1_d);
    plane.setMass(0_d); // immovable

    box.setVelocity(Vector3D(0_d, 0_d, -5_d));

    Contact contact;
    EXPECT_TRUE(box.computeCollision(plane, contact));

    reboundCollision(box, plane, contact);

    EXPECT_VECTOR_EQ(Vector3D(0_d, 0_d, 5_d), box.getVelocity());
}

// ----------------------- X vs Unknown Collisions -----------------------

// Dummy class to simulate an unknown object type
struct DummyObject : public Object
{
    ObjectType getType() const override { return ObjectType::Generic; }
    bool       computeCollision(const Object&, Contact& contact) override { return false; }
};

// Sphere vs Unknown
TEST(CollisionResponseTest, SphereUnknownCollision)
{
    Sphere      sphere(Vector3D(0_d, 0_d, 0_d), 1_d);
    DummyObject dummy;

    Contact contact;
    EXPECT_FALSE(sphere.computeCollision(dummy, contact));
    EXPECT_FALSE(dummy.computeCollision(sphere, contact));
}

// AABB vs Unknown
TEST(CollisionResponseTest, AABBUnknownCollision)
{
    AABB        box(Vector3D(-1_d, -1_d, -1_d), Vector3D(1_d, 1_d, 1_d));
    DummyObject dummy;

    Contact contact;
    EXPECT_FALSE(box.computeCollision(dummy, contact));
    EXPECT_FALSE(dummy.computeCollision(box, contact));
}

// Plane vs Unknown
TEST(CollisionResponseTest, PlaneUnknownCollision)
{
    Plane       plane(Vector3D(0_d, 0_d, 0_d), Vector3D(1_d, 0_d, 0_d), Vector3D(0_d, 0_d, 1_d));
    DummyObject dummy;

    Contact contact;
    EXPECT_FALSE(plane.computeCollision(dummy, contact));
    EXPECT_FALSE(dummy.computeCollision(plane, contact));
}