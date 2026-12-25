/****************************************************************************
 * Copyright (C) from 2009 to Present EPAM Systems.
 *
 * This file is part of Indigo toolkit.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 ***************************************************************************/

// The rules that the renderer and the CDXML writer share: what is read off the brackets of a group on the page
// (y down), the label at the closing bracket, and the BracketUsage of CDX and CDXML behind each S-group type.

#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include <base_c/defs.h>
#include <molecule/CDXConstants.h>
#include <molecule/cdxml_sgroup_usage.h>
#include <molecule/molecule.h>
#include <molecule/sgroup_bracket_label.h>
#include <molecule/sgroup_brackets.h>

#include "common.h"

using namespace indigo;

class IndigoCoreSGroupBracketRulesTest : public IndigoCoreTest
{
protected:
    static BracketLine bracket(float x1, float y1, float x2, float y2)
    {
        return {Vec2f(x1, y1), Vec2f(x2, y2)};
    }

    SGroup& addGroup(int type, std::optional<int> subtype = std::nullopt)
    {
        SGroup& sgroup = _molecule.sgroups.getSGroup(_molecule.sgroups.addSGroup(type));
        if (subtype.has_value())
            sgroup.sgroup_subtype = subtype.value();
        return sgroup;
    }

    Molecule _molecule;
};

TEST_F(IndigoCoreSGroupBracketRulesTest, Closing_IsTheRightmostBracket)
{
    const SGroupBrackets brackets({bracket(0, 2, 0, 0), bracket(10, 0, 10, 2)});
    EXPECT_FLOAT_EQ(10.f, brackets.closing().from.x);
}

TEST_F(IndigoCoreSGroupBracketRulesTest, Closing_OfBracketsOneAboveTheOther_IsTheLowerOne)
{
    const SGroupBrackets brackets({bracket(0, 5, 4, 5), bracket(0, 0, 4, 0)});
    EXPECT_FLOAT_EQ(5.f, brackets.closing().from.y);
}

TEST_F(IndigoCoreSGroupBracketRulesTest, Ends_OfAVerticalBracket_AreByHeight)
{
    const BracketLine running_down = bracket(0, 0, 0, 10);
    const BracketLine running_up = bracket(0, 10, 0, 0);
    EXPECT_FLOAT_EQ(10.f, SGroupBrackets::lowerEnd(running_down).y);
    EXPECT_FLOAT_EQ(10.f, SGroupBrackets::lowerEnd(running_up).y);
    EXPECT_FLOAT_EQ(0.f, SGroupBrackets::upperEnd(running_down).y);
    EXPECT_FLOAT_EQ(0.f, SGroupBrackets::upperEnd(running_up).y);
}

TEST_F(IndigoCoreSGroupBracketRulesTest, Ends_OfAHorizontalBracket_AreLeftAndRight)
{
    const BracketLine running_left = bracket(5, 3, 1, 3);
    const BracketLine running_right = bracket(1, 3, 5, 3);
    EXPECT_FLOAT_EQ(1.f, SGroupBrackets::lowerEnd(running_left).x);
    EXPECT_FLOAT_EQ(1.f, SGroupBrackets::lowerEnd(running_right).x);
    EXPECT_FLOAT_EQ(5.f, SGroupBrackets::upperEnd(running_left).x);
    EXPECT_FLOAT_EQ(5.f, SGroupBrackets::upperEnd(running_right).x);
}

TEST_F(IndigoCoreSGroupBracketRulesTest, PairGap_IsTheDistanceBetweenTheMiddles)
{
    // Middles (0, 1) and (3, 5)
    const SGroupBrackets brackets({bracket(0, 0, 0, 2), bracket(3, 4, 3, 6)});
    ASSERT_TRUE(brackets.pairGap().has_value());
    EXPECT_FLOAT_EQ(5.f, brackets.pairGap().value());
}

TEST_F(IndigoCoreSGroupBracketRulesTest, PairGap_OfOneOrThreeBracketsOrOfAPairInOnePlace_IsNone)
{
    EXPECT_FALSE(SGroupBrackets({bracket(0, 0, 0, 2)}).pairGap().has_value());
    EXPECT_FALSE(SGroupBrackets({bracket(0, 0, 0, 2), bracket(3, 0, 3, 2), bracket(6, 0, 6, 2)}).pairGap().has_value());
    EXPECT_FALSE(SGroupBrackets({bracket(0, 0, 0, 2), bracket(0, 2, 0, 0)}).pairGap().has_value());
}

TEST_F(IndigoCoreSGroupBracketRulesTest, HookDirection_TurnsTowardsTheTarget)
{
    const BracketLine vertical = bracket(0, 0, 0, 2);
    const Vec2f to_the_right = SGroupBrackets::hookDirection(vertical, Vec2f(5, 1));
    const Vec2f to_the_left = SGroupBrackets::hookDirection(vertical, Vec2f(-5, 1));
    EXPECT_FLOAT_EQ(1.f, to_the_right.x);
    EXPECT_NEAR(0.f, to_the_right.y, 1e-6f);
    EXPECT_FLOAT_EQ(-1.f, to_the_left.x);
    EXPECT_NEAR(0.f, to_the_left.y, 1e-6f);
}

TEST_F(IndigoCoreSGroupBracketRulesTest, Label_OfARepeatingUnit_IsItsLabelOrN)
{
    SGroup& labelled = addGroup(SGroup::SG_TYPE_SRU);
    labelled.label.readString("k", true);
    EXPECT_EQ("k", SGroupBracketLabel::text(labelled));
    EXPECT_EQ("n", SGroupBracketLabel::text(addGroup(SGroup::SG_TYPE_SRU)));
}

TEST_F(IndigoCoreSGroupBracketRulesTest, Label_OfACopolymer_NamesItsSubtype)
{
    EXPECT_EQ("co", SGroupBracketLabel::text(addGroup(SGroup::SG_TYPE_COP)));
    EXPECT_EQ("alt", SGroupBracketLabel::text(addGroup(SGroup::SG_TYPE_COP, SGroup::SG_SUBTYPE_ALT)));
    EXPECT_EQ("ran", SGroupBracketLabel::text(addGroup(SGroup::SG_TYPE_COP, SGroup::SG_SUBTYPE_RAN)));
    EXPECT_EQ("blk", SGroupBracketLabel::text(addGroup(SGroup::SG_TYPE_COP, SGroup::SG_SUBTYPE_BLO)));
}

TEST_F(IndigoCoreSGroupBracketRulesTest, Label_OfAComponentAMixtureAndAFormulation)
{
    SGroup& numbered = addGroup(SGroup::SG_TYPE_COM);
    numbered.component_order = 2;
    EXPECT_EQ("c2", SGroupBracketLabel::text(numbered));
    EXPECT_EQ("c", SGroupBracketLabel::text(addGroup(SGroup::SG_TYPE_COM)));
    EXPECT_EQ("mix", SGroupBracketLabel::text(addGroup(SGroup::SG_TYPE_MIX)));
    EXPECT_EQ("f", SGroupBracketLabel::text(addGroup(SGroup::SG_TYPE_FOR)));
}

TEST_F(IndigoCoreSGroupBracketRulesTest, Label_OfAMonomerAMerACrosslinkAModificationAGraftAndAnyPolymer)
{
    EXPECT_EQ("mon", SGroupBracketLabel::text(addGroup(SGroup::SG_TYPE_MON)));
    EXPECT_EQ("mer", SGroupBracketLabel::text(addGroup(SGroup::SG_TYPE_MER)));
    EXPECT_EQ("xl", SGroupBracketLabel::text(addGroup(SGroup::SG_TYPE_CRO)));
    EXPECT_EQ("mod", SGroupBracketLabel::text(addGroup(SGroup::SG_TYPE_MOD)));
    EXPECT_EQ("grf", SGroupBracketLabel::text(addGroup(SGroup::SG_TYPE_GRA)));
    EXPECT_EQ("anyp", SGroupBracketLabel::text(addGroup(SGroup::SG_TYPE_ANY)));
}

TEST_F(IndigoCoreSGroupBracketRulesTest, Label_OfAnotherType_IsEmpty)
{
    EXPECT_EQ("", SGroupBracketLabel::text(addGroup(SGroup::SG_TYPE_GEN)));
}

TEST_F(IndigoCoreSGroupBracketRulesTest, Usage_OfEveryTypeAndSubtype_ReadsBothWays)
{
    struct Row
    {
        int usage;
        int type;
        std::optional<int> subtype;
    };
    const std::vector<Row> rows = {
        {kCDXBracketUsage_SRU, SGroup::SG_TYPE_SRU, std::nullopt},
        {kCDXBracketUsage_Copolymer, SGroup::SG_TYPE_COP, std::nullopt},
        {kCDXBracketUsage_CopolymerAlternating, SGroup::SG_TYPE_COP, SGroup::SG_SUBTYPE_ALT},
        {kCDXBracketUsage_CopolymerRandom, SGroup::SG_TYPE_COP, SGroup::SG_SUBTYPE_RAN},
        {kCDXBracketUsage_CopolymerBlock, SGroup::SG_TYPE_COP, SGroup::SG_SUBTYPE_BLO},
        {kCDXBracketUsage_Component, SGroup::SG_TYPE_COM, std::nullopt},
        {kCDXBracketUsage_MixtureUnordered, SGroup::SG_TYPE_MIX, std::nullopt},
        {kCDXBracketUsage_MixtureOrdered, SGroup::SG_TYPE_FOR, std::nullopt},
    };
    for (const Row& row : rows)
    {
        EXPECT_EQ(row.type, CdxmlSGroupUsage::sgroupType(row.usage));
        EXPECT_EQ(row.subtype, CdxmlSGroupUsage::sgroupSubtype(row.usage));
        EXPECT_EQ(row.usage, CdxmlSGroupUsage::bracketUsage(addGroup(row.type, row.subtype)));
    }
}

TEST_F(IndigoCoreSGroupBracketRulesTest, Usage_OfARepeatingUnitWithASubtype_IsThatOfTheUnit)
{
    EXPECT_EQ(kCDXBracketUsage_SRU, CdxmlSGroupUsage::bracketUsage(addGroup(SGroup::SG_TYPE_SRU, SGroup::SG_SUBTYPE_ALT)));
}

TEST_F(IndigoCoreSGroupBracketRulesTest, Usage_OutsideTheTable_IsNone)
{
    EXPECT_FALSE(CdxmlSGroupUsage::sgroupType(kCDXBracketUsage_MultipleGroup).has_value());
    EXPECT_FALSE(CdxmlSGroupUsage::sgroupSubtype(kCDXBracketUsage_Generic).has_value());
    EXPECT_FALSE(CdxmlSGroupUsage::bracketUsage(addGroup(SGroup::SG_TYPE_MUL)).has_value());
    EXPECT_FALSE(CdxmlSGroupUsage::bracketUsage(addGroup(SGroup::SG_TYPE_GEN)).has_value());
}
