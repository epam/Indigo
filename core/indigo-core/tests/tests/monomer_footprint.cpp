/****************************************************************************
 * Copyright (C) from 2009 to Present EPAM Systems.
 * This file is part of Indigo toolkit, licensed under the Apache License, 2.0.
 * http://www.apache.org/licenses/LICENSE-2.0
 ***************************************************************************/

#include <gtest/gtest.h>

#include <limits>
#include <random>

#include "molecule/monomer_footprint.h"

using namespace indigo;

namespace
{
    MonomerFootprint atomAt(float x, float y)
    {
        return {{Vec2f(x, y)}, {}};
    }

    MonomerFootprint bondBetween(const Vec2f& begin, const Vec2f& end)
    {
        return {{}, {{begin, end}}};
    }

    bool overlapsAnyOf(const FootprintIndex& index, const MonomerFootprint& shape)
    {
        return index.any(shape, [&](int, const MonomerFootprint& other) { return overlaps(shape, other); });
    }
}

TEST(MonomerFootprintTest, AtomsOverlapWithinTheClearance)
{
    EXPECT_TRUE(overlaps(atomAt(0, 0), atomAt(0.24f, 0)));
    EXPECT_FALSE(overlaps(atomAt(0, 0), atomAt(0.26f, 0)));
}

TEST(MonomerFootprintTest, AtomOverlapsBondWithinTheClearance)
{
    const auto bond = bondBetween({0, 0}, {2, 0});
    for (const auto& atom : {atomAt(1, 0.24f), atomAt(2.24f, 0)})
    {
        EXPECT_TRUE(overlaps(atom, bond));
        EXPECT_TRUE(overlaps(bond, atom));
    }
    EXPECT_FALSE(overlaps(atomAt(1, 0.26f), bond));
    EXPECT_FALSE(overlaps(atomAt(2.26f, 0), bond));
}

TEST(MonomerFootprintTest, BondsCrossOnlyAtInnerPoints)
{
    const auto bond = bondBetween({0, 0}, {2, 0});
    EXPECT_TRUE(crosses(bond, bondBetween({1, -1}, {1, 1})));
    EXPECT_TRUE(overlaps(bond, bondBetween({1, -1}, {1, 1})));
    EXPECT_FALSE(crosses(bond, bondBetween({2, 0}, {3, 1})));
    EXPECT_FALSE(crosses(bond, bondBetween({3, -1}, {3, 1})));
}

TEST(MonomerFootprintTest, IndexFindsWhatComparingEveryPairFinds)
{
    std::mt19937 random(4002);
    std::uniform_real_distribution<float> place(-30.f, 30.f), size(-2.f, 2.f);
    std::vector<MonomerFootprint> shapes;
    FootprintIndex index;
    for (int i = 0; i < 300; ++i)
    {
        const Vec2f begin(place(random), place(random));
        // Every tenth footprint is a link across the drawing, longer than any cell walk is worth.
        const Vec2f end = i % 10 ? begin + Vec2f(size(random), size(random)) : Vec2f(place(random) * 10, place(random) * 10);
        shapes.push_back({{begin, end}, {{begin, end}}});
        index.set(i, shapes.back());
    }
    int found = 0;
    for (const auto& shape : shapes)
    {
        std::set<int> expected, actual;
        for (size_t i = 0; i < shapes.size(); ++i)
            if (overlaps(shape, shapes[i]))
                expected.insert(static_cast<int>(i));
        index.any(shape, [&](int owner, const MonomerFootprint& other) {
            if (overlaps(shape, other))
                actual.insert(owner);
            return false;
        });
        EXPECT_EQ(expected, actual);
        found += static_cast<int>(actual.size()) - 1;
    }
    EXPECT_GT(found, 0);
}

TEST(MonomerFootprintTest, IndexForgetsAReplacedFootprint)
{
    FootprintIndex index;
    index.set(1, atomAt(0, 0));
    index.set(2, atomAt(5, 0));
    index.set(1, atomAt(10, 0));
    EXPECT_FALSE(overlapsAnyOf(index, atomAt(0, 0)));
    EXPECT_TRUE(overlapsAnyOf(index, atomAt(5, 0)));
    EXPECT_TRUE(overlapsAnyOf(index, atomAt(10, 0)));
    index.set(2, {});
    EXPECT_FALSE(overlapsAnyOf(index, atomAt(5, 0)));
}

TEST(MonomerFootprintTest, IndexTakesCoordinatesThatFitNoGrid)
{
    FootprintIndex index;
    index.set(1, atomAt(1e30f, -1e30f));
    index.set(2, atomAt(std::numeric_limits<float>::quiet_NaN(), 0));
    index.set(3, atomAt(1, 1));
    EXPECT_TRUE(overlapsAnyOf(index, atomAt(1e30f, -1e30f)));
    EXPECT_TRUE(overlapsAnyOf(index, atomAt(1, 1)));
    EXPECT_FALSE(overlapsAnyOf(index, atomAt(-1, -1)));
}

TEST(MonomerFootprintTest, BoundsTakeInAtomsAndBonds)
{
    const auto bounds = MonomerFootprint{{Vec2f(1, 2)}, {{Vec2f(-1, 3), Vec2f(4, 6)}}}.bounds();
    EXPECT_FLOAT_EQ(-1.f, bounds.left());
    EXPECT_FLOAT_EQ(2.f, bounds.bottom());
    EXPECT_FLOAT_EQ(4.f, bounds.right());
    EXPECT_FLOAT_EQ(6.f, bounds.top());
}
