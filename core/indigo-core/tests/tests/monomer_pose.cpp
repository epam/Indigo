/****************************************************************************
 * Copyright (C) from 2009 to Present EPAM Systems.
 * This file is part of Indigo toolkit, licensed under the Apache License, 2.0.
 * http://www.apache.org/licenses/LICENSE-2.0
 ***************************************************************************/

#include "common.h"
#include "molecule/transformation.h"

using namespace indigo;

namespace
{
    constexpr float TOLERANCE = 1e-5f;
    constexpr float QUARTER_TURN = 1.5707964f;

    void expectPlaced(const Vec2f& expected, const Transformation& pose)
    {
        // The template atom is one unit to the right of the center of its template.
        const DrawingPlacement placement(pose, Vec2f(3, 4), Vec2f(10, 20));
        const Vec3f placed = placement.place(Vec3f(4, 4, 0));
        EXPECT_NEAR(expected.x, placed.x, TOLERANCE);
        EXPECT_NEAR(expected.y, placed.y, TOLERANCE);
    }
}

TEST(IndigoCoreMonomerPoseTest, ReflectsAfterTheRotation)
{
    const Vec2f no_shift(0, 0);
    expectPlaced({10, 21}, Transformation(QUARTER_TURN));
    expectPlaced({10, 19}, Transformation(QUARTER_TURN, no_shift, "vertical"));
    expectPlaced({10, 21}, Transformation(QUARTER_TURN, no_shift, "horizontal"));
    expectPlaced({9, 20}, Transformation(0.f, no_shift, "horizontal"));
    expectPlaced({15, 26}, Transformation(QUARTER_TURN, Vec2f(5, 7), "vertical"));
}

TEST(IndigoCoreMonomerPoseTest, KeepsTemplateCoordinatesWithoutAPose)
{
    expectPlaced({14, 24}, Transformation());
}

TEST(IndigoCoreMonomerPoseTest, TurnsAReflectedDrawingTheSameWay)
{
    for (const char* flip : {"vertical", "horizontal"})
    {
        SCOPED_TRACE(flip);
        Transformation pose(0.f, Vec2f(0, 0), flip);
        const Vec3f start = DrawingPlacement(pose, Vec2f(0, 0), Vec2f(0, 0)).place(Vec3f(2, 1, 0));
        pose.turn(QUARTER_TURN);
        const Vec3f turned = DrawingPlacement(pose, Vec2f(0, 0), Vec2f(0, 0)).place(Vec3f(2, 1, 0));
        EXPECT_NEAR(-start.y, turned.x, TOLERANCE);
        EXPECT_NEAR(start.x, turned.y, TOLERANCE);
    }
}

TEST(IndigoCoreMonomerPoseTest, ReadsAReflectedPoseFromAMatrix)
{
    // (x, y) goes to (0.6x - 0.8y, -0.8x - 0.6y): a turn by atan2(0.8, 0.6), then y changes its sign.
    const Mat23 matrix{{{0.6f, -0.8f, 1.f}, {-0.8f, -0.6f, 2.f}}};
    Transformation pose;
    ASSERT_TRUE(pose.fromAffineMatrix(matrix));
    EXPECT_EQ(Transformation::FlipType::vertical, pose.flip);
    EXPECT_NEAR(0.9272952f, pose.rotate, TOLERANCE);
    EXPECT_FLOAT_EQ(1.f, pose.shift.x);
    EXPECT_FLOAT_EQ(2.f, pose.shift.y);
}
