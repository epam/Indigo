/****************************************************************************
 * Copyright (C) from 2009 to Present EPAM Systems.
 * This file is part of Indigo toolkit, licensed under the Apache License, 2.0.
 * http://www.apache.org/licenses/LICENSE-2.0
 ***************************************************************************/

#include "common.h"
#include "molecule/ket_document.h"
#include "molecule/mm_expand.h"
#include "molecule/molecule.h"
#include "molecule/monomer_commons.h"

using namespace indigo;

class IndigoCoreExpandedMonomersTest : public IndigoCoreTest
{
protected:
    // A template of two atoms on a horizontal line; R1 is the left one, R2 the right one, and with `leaving` a third atom leaves R2.
    int addTemplate(const char* monomer_class, const char* name, const char* alias, float width, bool leaving = false)
    {
        const int index = molecule.tgroups.addTGroup();
        auto& group = molecule.tgroups.getTGroup(index);
        group.tgroup_class.readString(monomer_class, true);
        group.tgroup_name.readString(name, true);
        if (alias)
            group.tgroup_alias.readString(alias, true);
        group.fragment = std::make_unique<Molecule>();
        auto& fragment = group.fragment->asMolecule();
        const int left = fragment.addAtom(ELEM_C), right = fragment.addAtom(ELEM_C);
        fragment.setAtomXyz(left, -width / 2, 0, 0);
        fragment.setAtomXyz(right, width / 2, 0, 0);
        fragment.addBond(left, right, BOND_SINGLE);
        auto& residue = static_cast<Superatom&>(fragment.sgroups.getSGroup(fragment.sgroups.addSGroup(SGroup::SG_TYPE_SUP)));
        residue.atoms.push(left);
        residue.atoms.push(right);
        auto add_point = [&](const char* id, int atom, int leaving_atom) {
            auto& point = residue.attachment_points[residue.attachment_points.add()];
            point.aidx = atom;
            point.lvidx = leaving_atom;
            point.apid.readString(id, true);
        };
        int leaving_atom = -1;
        if (leaving)
        {
            leaving_atom = fragment.addAtom(ELEM_O);
            fragment.setAtomXyz(leaving_atom, width / 2 + 1, 0, 0);
            fragment.addBond(right, leaving_atom, BOND_SINGLE);
        }
        add_point(kLeftAttachmentPoint, left, -1);
        add_point(kRightAttachmentPoint, right, leaving_atom);
        return index;
    }

    int addMonomer(const char* name, const char* monomer_class, const Vec2f& position, DisplayOption display, int template_index = -1)
    {
        const int atom = molecule.addTemplateAtom(name);
        molecule.setTemplateAtomClass(atom, monomer_class);
        molecule.setTemplateAtomDisplayOption(atom, display);
        if (template_index >= 0)
            molecule.setTemplateAtomTemplateIndex(atom, template_index);
        molecule.setAtomXyz(atom, position.x, position.y, 0);
        return atom;
    }

    void link(int left, int right)
    {
        molecule.addBond(left, right, BOND_SINGLE);
        molecule.setTemplateAtomAttachmentOrder(left, right, kRightAttachmentPoint);
        molecule.setTemplateAtomAttachmentOrder(right, left, kLeftAttachmentPoint);
    }

    Rect2f boxOf(int atom)
    {
        Vec2f lower, upper;
        molecule.getAtomBoundingBox(atom, 0.f, LABEL_MODE_NONE, lower, upper);
        return Rect2f(lower, upper);
    }

    Molecule molecule;
};

TEST_F(IndigoCoreExpandedMonomersTest, BoxOfExpandedMonomerCoversItsTemplate)
{
    const int index = addTemplate(kMonomerClassCHEM, "T", "T", 4.f);
    const int expanded = addMonomer("T", kMonomerClassCHEM, {10, 1}, DisplayOption::Expanded, index);
    const int collapsed = addMonomer("T", kMonomerClassCHEM, {10, 1}, DisplayOption::Contracted, index);
    EXPECT_FLOAT_EQ(8.f, boxOf(expanded).left());
    EXPECT_FLOAT_EQ(12.f, boxOf(expanded).right());
    EXPECT_FLOAT_EQ(1.f, boxOf(expanded).bottom());
    EXPECT_FLOAT_EQ(0.f, boxOf(collapsed).width());

    molecule.setTemplateAtomTransform(expanded, Transformation(_2FLOAT(M_PI / 2)));
    EXPECT_NEAR(0.f, boxOf(expanded).width(), 1e-5f);
    EXPECT_FLOAT_EQ(4.f, boxOf(expanded).height());
}

TEST_F(IndigoCoreExpandedMonomersTest, BoxUsesTheTemplateOfTheSameClass)
{
    addTemplate(kMonomerClassAA, "Ala", "A", 5.f);
    addTemplate(kMonomerClassCHEM, "Linker", nullptr, 7.f);
    addTemplate(kMonomerClassBASE, "Ade", "A", 2.f);
    EXPECT_FLOAT_EQ(2.f, boxOf(addMonomer("A", kMonomerClassBASE, {0, 0}, DisplayOption::Expanded)).width());
    EXPECT_FLOAT_EQ(5.f, boxOf(addMonomer("A", kMonomerClassAA, {0, 0}, DisplayOption::Expanded)).width());
    EXPECT_FLOAT_EQ(0.f, boxOf(addMonomer("Unknown", kMonomerClassBASE, {0, 0}, DisplayOption::Expanded)).width());
}

TEST_F(IndigoCoreExpandedMonomersTest, BoxLeavesOutAtomsThatLeaveUsedPoints)
{
    const int index = addTemplate(kMonomerClassCHEM, "T", "T", 2.f, true);
    const int first = addMonomer("T", kMonomerClassCHEM, {0, 0}, DisplayOption::Expanded, index);
    const int second = addMonomer("T", kMonomerClassCHEM, {5, 0}, DisplayOption::Expanded, index);
    EXPECT_FLOAT_EQ(3.f, boxOf(first).width());
    link(first, second);
    EXPECT_FLOAT_EQ(2.f, boxOf(first).width());
    EXPECT_FLOAT_EQ(3.f, boxOf(second).width());
    // Measuring leaves the molecule as it is.
    EXPECT_EQ(1, molecule.getTemplateAtomAttachmentPointsCount(first));
}

class IndigoCoreDocumentMoleculeTest : public IndigoCoreExpandedMonomersTest
{
protected:
    // A bond of ordinary atoms in a repeating unit, then a chain of three collapsed monomers.
    void SetUp() override
    {
        IndigoCoreExpandedMonomersTest::SetUp();
        const int carbon = molecule.addAtom(ELEM_C), oxygen = molecule.addAtom(ELEM_O);
        molecule.setAtomXyz(carbon, 0, 5, 0);
        molecule.setAtomXyz(oxygen, 1, 5, 0);
        molecule.addBond(carbon, oxygen, BOND_SINGLE);
        auto& unit = molecule.sgroups.getSGroup(molecule.sgroups.addSGroup(SGroup::SG_TYPE_SRU));
        unit.atoms.push(carbon);
        const int index = addTemplate(kMonomerClassAA, "T", "T", 1.f);
        for (int i = 0; i < 3; ++i)
            addMonomer("T", kMonomerClassAA, {1.5f * i, 0}, DisplayOption::Contracted, index);
        link(FIRST_MONOMER, FIRST_MONOMER + 1);
        link(FIRST_MONOMER + 1, FIRST_MONOMER + 2);
        document = std::make_unique<KetDocument>(molecule);
        shown = &document->getBaseMolecule();
    }

    void expectDrawnAsTheDocument(int monomer)
    {
        SCOPED_TRACE(monomer);
        const auto& source = static_cast<const KetMonomer&>(*document->getMonomerById(document->monomersIds()[monomer]));
        const int atom = FIRST_MONOMER + monomer;
        EXPECT_FLOAT_EQ(source.position()->x, shown->getAtomXyz(atom).x);
        EXPECT_FLOAT_EQ(source.position()->y, shown->getAtomXyz(atom).y);
        EXPECT_FLOAT_EQ(source.getTransformation().rotate, shown->getTemplateAtomTransform(atom).rotate);
        EXPECT_EQ(DisplayOption::Expanded, shown->getTemplateAtomDisplayOption(atom));
    }

    static constexpr int FIRST_MONOMER = 2;
    std::unique_ptr<KetDocument> document;
    BaseMolecule* shown = nullptr;
};

TEST_F(IndigoCoreDocumentMoleculeTest, ExpansionRedrawsTheMoleculeInPlace)
{
    shown->name.readString("a name of the molecule only", true);
    ASSERT_NE(DisplayOption::Expanded, shown->getTemplateAtomDisplayOption(FIRST_MONOMER));
    indigoExpand(*document);
    ASSERT_EQ(shown, &document->getBaseMolecule());
    EXPECT_STREQ("a name of the molecule only", shown->name.ptr());
    for (int monomer : {0, 1, 2})
        expectDrawnAsTheDocument(monomer);
}

TEST_F(IndigoCoreDocumentMoleculeTest, ExpansionDrawsOrdinaryAtomsWhereTheDocumentHasThem)
{
    shown->setAtomXyz(0, 100, 100, 0);
    shown->setBondDirection(0, BOND_UP);
    indigoExpand(*document);
    EXPECT_FLOAT_EQ(0.f, shown->getAtomXyz(0).x);
    EXPECT_FLOAT_EQ(5.f, shown->getAtomXyz(0).y);
    EXPECT_EQ(BOND_ZERO, shown->getBondDirection(0));
}

TEST_F(IndigoCoreDocumentMoleculeTest, ExpansionKeepsWedgesOfAtomsThatDidNotMove)
{
    shown->setBondDirection(0, BOND_UP);
    indigoExpand(*document);
    EXPECT_EQ(BOND_UP, shown->getBondDirection(0));
}

TEST_F(IndigoCoreDocumentMoleculeTest, ExpansionDrawsBracketsAsTheDocumentHasThem)
{
    // The size of the brackets follows the bond lengths, and expansion changes those.
    const auto fresh = std::make_unique<KetDocument>(molecule);
    indigoExpand(*fresh);
    auto& original = fresh->getBaseMolecule().sgroups;
    ASSERT_EQ(1, original.getSGroupCount());
    auto& brackets = shown->sgroups.getSGroup(0).brackets;
    ASSERT_EQ(original.getSGroup(0).brackets.size(), brackets.size());
    ASSERT_GT(brackets.size(), 0);
    brackets[0][0].set(70, 80);
    indigoExpand(*document);
    EXPECT_FLOAT_EQ(original.getSGroup(0).brackets[0][0].x, brackets[0][0].x);
    EXPECT_FLOAT_EQ(original.getSGroup(0).brackets[0][0].y, brackets[0][0].y);
}

TEST_F(IndigoCoreDocumentMoleculeTest, ExpansionFindsMonomersAfterAnAtomIsRemoved)
{
    shown->removeAtom(FIRST_MONOMER);
    // The new atom takes the index of the removed monomer.
    const int added = shown->asMolecule().addAtom(ELEM_N);
    ASSERT_EQ(FIRST_MONOMER, added);
    shown->setAtomXyz(added, 50, 60, 0);
    indigoExpand(*document);
    EXPECT_FLOAT_EQ(50.f, shown->getAtomXyz(added).x);
    EXPECT_FLOAT_EQ(60.f, shown->getAtomXyz(added).y);
    for (int monomer : {1, 2})
        expectDrawnAsTheDocument(monomer);
}

TEST_F(IndigoCoreDocumentMoleculeTest, ExpansionDropsSequenceNumbersTheDocumentDoesNotHave)
{
    shown->setTemplateAtomSeqid(FIRST_MONOMER, 7);
    indigoExpand(*document);
    EXPECT_EQ(document->getBaseMolecule().getTemplateAtomSeqid(FIRST_MONOMER + 1), shown->getTemplateAtomSeqid(FIRST_MONOMER));
}

TEST_F(IndigoCoreDocumentMoleculeTest, MoleculeIsExpandedAsItsDocument)
{
    molecule.name.readString("a name", true);
    molecule.setAtomXyz(FIRST_MONOMER, 0.123456789f, 0, 0);
    indigoExpand(molecule);
    indigoExpand(*document);
    EXPECT_STREQ("a name", molecule.name.ptr());
    EXPECT_EQ(5, molecule.vertexCount());
    EXPECT_FLOAT_EQ(1.f, molecule.getAtomXyz(1).x);
    EXPECT_FLOAT_EQ(5.f, molecule.getAtomXyz(1).y);
    for (int atom : {FIRST_MONOMER + 1, FIRST_MONOMER + 2})
    {
        SCOPED_TRACE(atom);
        EXPECT_EQ(DisplayOption::Expanded, molecule.getTemplateAtomDisplayOption(atom));
        const Vec2f expected = shown->getAtomXyz(atom).projectZ() - shown->getAtomXyz(FIRST_MONOMER).projectZ();
        const Vec2f actual = molecule.getAtomXyz(atom).projectZ() - molecule.getAtomXyz(FIRST_MONOMER).projectZ();
        EXPECT_NEAR(expected.x, actual.x, 1e-5f);
        EXPECT_NEAR(expected.y, actual.y, 1e-5f);
        EXPECT_FLOAT_EQ(shown->getTemplateAtomTransform(atom).rotate, molecule.getTemplateAtomTransform(atom).rotate);
    }
}

TEST_F(IndigoCoreDocumentMoleculeTest, MoleculeKeepsPlacesOfMonomersThatStay)
{
    molecule.setTemplateAtomDisplayOption(FIRST_MONOMER, DisplayOption::Expanded);
    molecule.setAtomXyz(FIRST_MONOMER, 0.123456789f, 0, 0);
    indigoExpand(molecule);
    EXPECT_EQ(0.123456789f, molecule.getAtomXyz(FIRST_MONOMER).x);
    EXPECT_NE(3.f, molecule.getAtomXyz(FIRST_MONOMER + 2).x);
}

TEST_F(IndigoCoreTest, ExpansionLeavesAMoleculeWithoutMonomersAsItIs)
{
    Molecule ordinary;
    ordinary.setAtomXyz(ordinary.addAtom(ELEM_C), 1, 2, 0);
    ordinary.addAtom(ELEM_O);
    ordinary.removeAtom(0);
    indigoExpand(ordinary);
    EXPECT_EQ(1, ordinary.vertexCount());
    EXPECT_TRUE(ordinary.hasVertex(1));
}

class IndigoCoreExpandedLayoutTest : public IndigoCoreExpandedMonomersTest
{
protected:
    // A chain of three monomers on top of each other. The leaving atom puts the center of the template off its origin.
    void SetUp() override
    {
        IndigoCoreExpandedMonomersTest::SetUp();
        const int index = addTemplate(kMonomerClassAA, "T", "T", 1.f, true);
        for (int i = 0; i < 3; ++i)
            addMonomer("T", kMonomerClassAA, {7, 8}, DisplayOption::Expanded, index);
        link(0, 1);
        link(1, 2);
    }

    void expectPlace(const Vec2f& expected, int atom)
    {
        EXPECT_NEAR(expected.x, molecule.getAtomXyz(atom).x, 1e-5f) << atom;
        EXPECT_NEAR(expected.y, molecule.getAtomXyz(atom).y, 1e-5f) << atom;
    }
};

TEST_F(IndigoCoreExpandedLayoutTest, LaysOutAChainAnew)
{
    molecule.setTemplateAtomTransform(1, Transformation(1.f, Vec2f(3, 3), "vertical"));
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        SCOPED_TRACE(attempt);
        layoutExpandedMonomers(molecule);
        // A unit bond inside each monomer, a unit link to the next one.
        for (int atom : {1, 2})
            expectPlace(molecule.getAtomXyz(0).projectZ() + Vec2f(2.f * atom, 0), atom);
        expectPlace({7, 8}, 0);
        for (int atom : {0, 1, 2})
            EXPECT_FALSE(molecule.getTemplateAtomTransform(atom).hasTransformation()) << atom;
    }
}

TEST_F(IndigoCoreExpandedLayoutTest, LaysOutOnlyTheChosenMonomers)
{
    const Transformation pose(1.f);
    for (int atom : {0, 1, 2})
        molecule.setTemplateAtomTransform(atom, pose);
    layoutExpandedMonomers(molecule, std::set<int>{});
    EXPECT_EQ(pose.rotate, molecule.getTemplateAtomTransform(2).rotate);
    layoutExpandedMonomers(molecule, std::set<int>{2});
    for (int atom : {0, 1})
        EXPECT_EQ(pose.rotate, molecule.getTemplateAtomTransform(atom).rotate) << atom;
    EXPECT_NE(pose.rotate, molecule.getTemplateAtomTransform(2).rotate);
    expectPlace({7, 8}, 0);
}

TEST_F(IndigoCoreExpandedLayoutTest, CollapsedMonomersFollowTheLinks)
{
    for (int atom : {1, 2})
    {
        molecule.setTemplateAtomDisplayOption(atom, DisplayOption::Contracted);
        // The chain of the collapsed ones runs to the left.
        molecule.setAtomXyz(atom, 7 - 1.5f * atom, 8, 0);
    }
    layoutExpandedMonomers(molecule);
    EXPECT_GT(molecule.getAtomXyz(1).x, molecule.getAtomXyz(0).x);
    expectPlace(molecule.getAtomXyz(1).projectZ() + Vec2f(1.5f, 0), 2);
    for (int atom : {1, 2})
        EXPECT_EQ(DisplayOption::Contracted, molecule.getTemplateAtomDisplayOption(atom)) << atom;
}

TEST_F(IndigoCoreExpandedLayoutTest, CollapsedMonomersNextToTheChosenOnesStayTogether)
{
    for (int atom : {1, 2})
    {
        molecule.setTemplateAtomDisplayOption(atom, DisplayOption::Contracted);
        molecule.setAtomXyz(atom, 7 - 1.5f * atom, 8, 0);
    }
    layoutExpandedMonomers(molecule, std::set<int>{0});
    expectPlace(molecule.getAtomXyz(1).projectZ() - Vec2f(1.5f, 0), 2);
}

TEST_F(IndigoCoreExpandedLayoutTest, LeavesCollapsedMonomersAlone)
{
    for (int atom : {0, 1, 2})
        molecule.setTemplateAtomDisplayOption(atom, DisplayOption::Contracted);
    layoutExpandedMonomers(molecule);
    for (int atom : {0, 1, 2})
        expectPlace({7, 8}, atom);
}
