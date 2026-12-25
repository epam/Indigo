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
#include "molecule/monomer_footprint.h"

using namespace indigo;

namespace
{
    constexpr float TOLERANCE = 1e-4f;
    constexpr int NO_LEAVING_ATOM = -1;

    struct TestPort
    {
        const char* id;
        int atom;
        int leaving;
    };
}

class IndigoCoreMonomerExpansionTest : public IndigoCoreTest
{
protected:
    void addTemplate(const char* name, const std::vector<Vec2f>& atoms, const std::vector<std::pair<int, int>>& bonds, const std::vector<TestPort>& ports)
    {
        TGroup group;
        group.tgroup_class.readString(kMonomerClassCHEM, true);
        group.tgroup_name.readString(name, true);
        group.tgroup_alias.readString(name, true);
        group.fragment = std::make_unique<Molecule>();
        auto& fragment = group.fragment->asMolecule();
        for (const auto& atom : atoms)
            fragment.setAtomXyz(fragment.addAtom(ELEM_C), atom.x, atom.y, 0);
        for (auto [begin, end] : bonds)
            fragment.addBond(begin, end, BOND_SINGLE);
        auto& residue = static_cast<Superatom&>(fragment.sgroups.getSGroup(fragment.sgroups.addSGroup(SGroup::SG_TYPE_SUP)));
        for (int atom : fragment.vertices())
            if (std::none_of(ports.begin(), ports.end(), [&](const TestPort& port) { return port.leaving == atom; }))
                residue.atoms.push(atom);
        for (const auto& port : ports)
        {
            auto& point = residue.attachment_points[residue.attachment_points.add()];
            point.aidx = port.atom;
            point.lvidx = port.leaving;
            point.apid.readString(port.id, true);
        }
        auto& added = document.MonomerTemplateLibrary::addMonomerTemplate(group, IdtAlias());
        template_ids.emplace(name, added.id());
        document.addMonomerTemplate(added);
    }

    // Two atoms on the backbone line: R1 on the left one, R2 on the right one, a unit bond between them.
    void addSegmentTemplate()
    {
        addTemplate("T", {{-0.5f, 0}, {0.5f, 0}}, {{0, 1}}, {{kAttachmentPointR1, 0, NO_LEAVING_ATOM}, {kAttachmentPointR2, 1, NO_LEAVING_ATOM}});
    }

    KetMonomer& addMonomer(const std::string& id, const char* name, const Vec2f& position)
    {
        auto& added = static_cast<KetMonomer&>(*document.addMonomer(id, name, template_ids.at(name)));
        added.setPosition(position);
        return added;
    }

    KetMonomer& addExpanded(const std::string& id, const char* name, const Vec2f& position, const Transformation& pose = {})
    {
        auto& added = addMonomer(id, name, position);
        added.setTransformation(pose);
        setKetBoolProp(added, expanded, true);
        return added;
    }

    void link(const std::string& first, const char* first_port, const std::string& second, const char* second_port)
    {
        document.addConnection(monomer(first).ref(), first_port, monomer(second).ref(), second_port);
    }

    void chain(const std::vector<std::string>& ids)
    {
        for (size_t i = 1; i < ids.size(); ++i)
            link(ids[i - 1], kAttachmentPointR2, ids[i], kAttachmentPointR1);
    }

    void pair(const std::string& first, const std::string& second)
    {
        document.addConnection(monomer(first).ref(), HelmHydrogenPair, monomer(second).ref(), HelmHydrogenPair);
    }

    KetMonomer& monomer(const std::string& id)
    {
        return static_cast<KetMonomer&>(*document.getMonomerById(id));
    }

    void select(const std::vector<std::string>& ids)
    {
        for (const auto& id : document.monomersIds())
            setKetBoolProp(monomer(id), selected, std::find(ids.begin(), ids.end(), id) != ids.end());
    }

    Vec2f point(const std::string& id, int atom)
    {
        const auto& occurrence = monomer(id);
        const auto group = document.templates().at(occurrence.templateId()).getTGroup();
        return group->fragment->applyTransformation(occurrence.getTransformation(), occurrence.position().value())->getAtomXyz(atom).projectZ();
    }

    Vec2f middle(const std::string& id)
    {
        return (point(id, 0) + point(id, 1)) * 0.5f;
    }

    MonomerFootprint footprint(const std::string& id)
    {
        const auto& tmpl = document.templates().at(monomer(id).templateId());
        MonomerFootprint result;
        for (int atom = 0; atom < static_cast<int>(tmpl.atoms().size()); ++atom)
            result.atoms.push_back(point(id, atom));
        for (const auto& bond : tmpl.bonds())
            result.bonds.emplace_back(result.atoms[bond.atoms().first], result.atoms[bond.atoms().second]);
        return result;
    }

    void expectNoOverlaps()
    {
        const auto& ids = document.monomersIds();
        for (size_t i = 0; i < ids.size(); ++i)
        {
            EXPECT_TRUE(isKetBoolPropTrue(monomer(ids[i]), expanded)) << ids[i];
            for (size_t j = 0; j < i; ++j)
                EXPECT_FALSE(overlaps(footprint(ids[i]), footprint(ids[j]))) << ids[j] << " and " << ids[i];
        }
    }

    void expectPoint(const Vec2f& expected, const Vec2f& actual, const std::string& what)
    {
        EXPECT_NEAR(expected.x, actual.x, TOLERANCE) << what;
        EXPECT_NEAR(expected.y, actual.y, TOLERANCE) << what;
    }

    void expectPose(const Transformation& expected, const std::string& id)
    {
        const auto& pose = monomer(id).getTransformation();
        EXPECT_FLOAT_EQ(expected.rotate, pose.rotate) << id;
        EXPECT_EQ(expected.flip, pose.flip) << id;
        EXPECT_FLOAT_EQ(expected.shift.x, pose.shift.x) << id;
        EXPECT_FLOAT_EQ(expected.shift.y, pose.shift.y) << id;
    }

    KetDocument document;
    std::map<std::string, std::string> template_ids;
};

TEST_F(IndigoCoreMonomerExpansionTest, LeavesExpandedMonomersAsTheyAre)
{
    addSegmentTemplate();
    const Transformation wound(7.8539816f), quarter(1.5707963f), shifted(0.f, Vec2f(1, 2), "vertical");
    addExpanded("0", "T", {12, 4}, wound);
    addExpanded("1", "T", {12, 4}, quarter);
    addExpanded("2", "T", {12, 5}, shifted);
    addMonomer("3", "T", {12, 5});
    chain({"0", "1"});
    chain({"2", "3"});
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        SCOPED_TRACE(attempt);
        indigoExpand(document);
        expectPoint({12, 4}, *monomer("0").position(), "0");
        expectPoint({12, 4}, *monomer("1").position(), "1");
        expectPoint({12, 5}, *monomer("2").position(), "2");
        expectPose(wound, "0");
        expectPose(quarter, "1");
        expectPose(shifted, "2");
        // R2 of the shifted monomer is drawn at (13.5, 7).
        expectPoint({15, 7}, *monomer("3").position(), "3");
    }
}

TEST_F(IndigoCoreMonomerExpansionTest, AlignsBackboneAndBranchAttachmentAtoms)
{
    addTemplate("T", {{4, 3}, {6, 3}, {5, 4}, {3, 3}, {7, 3.5f}, {5, 5}}, {{0, 1}, {0, 2}, {0, 3}, {1, 4}, {2, 5}},
                {{kAttachmentPointR1, 0, 3}, {kAttachmentPointR2, 1, 4}, {kAttachmentPointR3, 2, 5}});
    addMonomer("12", "T", {0, 8});
    addMonomer("7", "T", {4, 0});
    addMonomer("101", "T", {6, 0});
    addMonomer("210", "T", {0, 8});
    addMonomer("311", "T", {0, 4});
    link("12", kAttachmentPointR1, "7", kAttachmentPointR2);
    link("101", kAttachmentPointR1, "7", kAttachmentPointR3);
    link("210", kAttachmentPointR2, "311", kAttachmentPointR1);
    indigoExpand(document);

    expectPoint({1, 0}, point("12", 0) - point("7", 1), "backbone link");
    expectPoint({0, -1}, point("101", 0) - point("7", 2), "branch link");
    expectPoint({1, 0}, point("311", 0) - point("210", 1), "link of the other chain");
    const auto pose = monomer("7").getTransformation();
    EXPECT_EQ(Transformation::FlipType::vertical, pose.flip);
    for (const char* id : {"7", "12", "210", "311"})
    {
        EXPECT_NEAR(pose.rotate, monomer(id).getTransformation().rotate, TOLERANCE) << id;
        EXPECT_EQ(pose.flip, monomer(id).getTransformation().flip) << id;
        EXPECT_LT(point(id, 0).x, point(id, 1).x) << id;
        EXPECT_NEAR(point(id, 0).y, point(id, 1).y, TOLERANCE) << id;
        EXPECT_LT(point(id, 3).x, point(id, 0).x) << id;
        EXPECT_GT(point(id, 4).x, point(id, 1).x) << id;
        EXPECT_LT(point(id, 2).y, middle(id).y) << id;
    }
    EXPECT_GT(point("101", 0).y, point("101", 1).y);
    EXPECT_GT(point("101", 3).y, point("101", 0).y);
    EXPECT_GT(point("210", 0).x, point("12", 1).x);
}

TEST_F(IndigoCoreMonomerExpansionTest, PlacesRingAttachmentsClockwise)
{
    addTemplate("T", {{3, 2}, {5, 2}, {4, 3}}, {{0, 1}, {1, 2}},
                {{kAttachmentPointR1, 0, NO_LEAVING_ATOM}, {kAttachmentPointR2, 1, NO_LEAVING_ATOM}, {kAttachmentPointR3, 2, NO_LEAVING_ATOM}});
    addTemplate("B", {{2, 1}, {2.5f, 1}}, {{0, 1}}, {{kAttachmentPointR1, 0, NO_LEAVING_ATOM}});
    addMonomer("33", "T", {-2, 0});
    addMonomer("11", "T", {2, 0});
    addMonomer("44", "T", {0, -2});
    addMonomer("22", "T", {0, 2});
    addMonomer("55", "B", {2, 1});
    addMonomer("66", "B", {-2, 1});
    chain({"11", "22", "33", "44", "11"});
    link("11", kAttachmentPointR3, "55", kAttachmentPointR1);
    link("66", kAttachmentPointR1, "33", kAttachmentPointR3);
    indigoExpand(document);

    std::vector<Vec2f> points;
    Vec2f center(0, 0);
    for (const char* id : {"11", "22", "33", "44"})
    {
        EXPECT_LE(std::abs(monomer(id).getTransformation().rotate), _2FLOAT(M_PI)) << id;
        for (int atom : {0, 1})
        {
            points.push_back(point(id, atom));
            center += points.back();
        }
    }
    center.scale(1.f / points.size());
    const float radius = (points.front() - center).length();
    for (size_t i = 0; i < points.size(); ++i)
    {
        const auto& next = points[(i + 1) % points.size()];
        EXPECT_NEAR(radius, (points[i] - center).length(), TOLERANCE) << i;
        EXPECT_LT(Vec2f::cross(points[i] - center, next - center), 0.f) << i;
        EXPECT_NEAR(i % 2 == 0 ? 2.f : 1.f, (next - points[i]).length(), TOLERANCE) << i;
    }
    EXPECT_LT((point("55", 0) - center).length(), radius);
    EXPECT_GT((point("66", 0) - center).length(), radius);
    EXPECT_NEAR(1.f, (point("55", 0) - point("11", 2)).length(), TOLERANCE);
    EXPECT_NEAR(1.f, (point("66", 0) - point("33", 2)).length(), TOLERANCE);
}

TEST_F(IndigoCoreMonomerExpansionTest, MovesExpandedNeighborsOffNewMonomer)
{
    addSegmentTemplate();
    addExpanded("0", "T", {0, 0});
    addMonomer("1", "T", {1, 0});
    addExpanded("2", "T", {2, 0});
    addExpanded("3", "T", {4, 3});
    chain({"0", "1", "2", "3"});
    indigoExpand(document);
    expectPoint({0, 0}, middle("0"), "the first expanded monomer");
    expectPoint({2, 0}, middle("1"), "the new monomer");
    expectPoint({4, 0}, middle("2"), "the neighbor that was in the way");
    expectPoint({6, 3}, middle("3"), "the monomer connected to it");
}

TEST_F(IndigoCoreMonomerExpansionTest, LeavesExpandedNeighborsThatAreNotInTheWay)
{
    addSegmentTemplate();
    addExpanded("0", "T", {0, 0});
    addMonomer("1", "T", {1, 0});
    addExpanded("2", "T", {7, 1});
    chain({"0", "1", "2"});
    indigoExpand(document);
    expectPoint({2, 0}, middle("1"), "the new monomer");
    expectPoint({7, 1}, middle("2"), "the expanded neighbor");
}

TEST_F(IndigoCoreMonomerExpansionTest, FollowsTheTurnOfAnExpandedNeighbor)
{
    addSegmentTemplate();
    addExpanded("0", "T", {0, 0}, Transformation(_2FLOAT(M_PI)));
    addMonomer("1", "T", {1, 0});
    chain({"0", "1"});
    indigoExpand(document);
    // R2 of the turned monomer is its left end.
    expectPoint({-0.5f, 0}, point("0", 1), "R2 of the turned monomer");
    expectPoint({-1.5f, 0}, point("1", 0), "R1 of the new monomer");
    expectNoOverlaps();
}

TEST_F(IndigoCoreMonomerExpansionTest, ExpandsInStepsWithoutOverlaps)
{
    addSegmentTemplate();
    const std::vector<std::string> ids{"0", "1", "2", "3", "4", "5"};
    for (size_t i = 0; i < ids.size(); ++i)
        addMonomer(ids[i], "T", {1.5f * i, 0});
    chain(ids);
    for (const auto& step : std::vector<std::vector<std::string>>{{"0", "2", "4"}, {"3"}, {}})
    {
        select(step);
        indigoExpand(document);
        for (const auto& id : step)
            EXPECT_TRUE(isKetBoolPropTrue(monomer(id), expanded)) << id;
    }
    expectNoOverlaps();
    for (size_t i = 1; i < ids.size(); ++i)
        expectPoint({1, 0}, point(ids[i], 0) - point(ids[i - 1], 1), "link to " + ids[i]);
}

TEST_F(IndigoCoreMonomerExpansionTest, ExpandsOnlySelectedMonomers)
{
    addSegmentTemplate();
    addExpanded("0", "T", {0, 0});
    addMonomer("1", "T", {1.5f, 0});
    addMonomer("2", "T", {3, 0});
    chain({"0", "1", "2"});
    select({"0", "1"});
    indigoExpand(document);
    expectPoint({0, 0}, middle("0"), "the expanded neighbor");
    expectPoint({2, 0}, middle("1"), "the selected monomer");
    EXPECT_FALSE(isKetBoolPropTrue(monomer("2"), expanded));
    EXPECT_FALSE(monomer("2").getTransformation().hasTransformation());
    // The symbol of a collapsed monomer would lie on the right end of the new one.
    expectPoint({3.5f, 0}, *monomer("2").position(), "the collapsed neighbor");
}

TEST_F(IndigoCoreMonomerExpansionTest, LaysOutRingAnewForNewMember)
{
    addSegmentTemplate();
    const std::vector<std::string> ids{"0", "1", "2", "3", "4", "5", "6"};
    for (size_t i = 0; i < ids.size(); ++i)
        addMonomer(ids[i], "T", {1.5f * i, 0});
    chain(ids);
    link("6", kAttachmentPointR2, "0", kAttachmentPointR1);
    for (const auto& step : std::vector<std::vector<std::string>>{{"0", "1", "2"}, {}})
    {
        SCOPED_TRACE(step.size());
        select(step);
        indigoExpand(document);
        Vec2f center(0, 0);
        auto place = [&](const std::string& id) { return isKetBoolPropTrue(monomer(id), expanded) ? middle(id) : *monomer(id).position(); };
        for (const auto& id : ids)
            center += place(id) * (1.f / ids.size());
        // Neighbors in the ring are neighbors on the circle, on one side of each other all the way around.
        for (size_t i = 0; i < ids.size(); ++i)
        {
            const Vec2f one = place(ids[i]) - center, next = place(ids[(i + 1) % ids.size()]) - center;
            EXPECT_NEAR(2 * M_PI / ids.size(), std::abs(ATAN2(Vec2f::cross(one, next), Vec2f::dot(one, next))), 0.1) << ids[i];
        }
    }
    expectNoOverlaps();
}

TEST_F(IndigoCoreMonomerExpansionTest, KeepsTheCenterOfARingLaidOutAnew)
{
    // Drawn far from the origin of its template, so the position of an untransformed monomer is not its center.
    addTemplate("T", {{9.5f, 20}, {10.5f, 20}}, {{0, 1}}, {{kAttachmentPointR1, 0, NO_LEAVING_ATOM}, {kAttachmentPointR2, 1, NO_LEAVING_ATOM}});
    addExpanded("0", "T", {-10, -20});
    addExpanded("1", "T", {-8, -20});
    addMonomer("2", "T", {4, 3});
    chain({"0", "1", "2", "0"});
    expectPoint({2, 0}, middle("1"), "the drawn center of an expanded monomer");
    indigoExpand(document);
    expectPoint({2, 1}, (middle("0") + middle("1") + middle("2")) * (1.f / 3), "the center of the ring");
    expectNoOverlaps();
}

class IndigoCoreDuplexExpansionTest : public IndigoCoreMonomerExpansionTest
{
protected:
    void SetUp() override
    {
        IndigoCoreMonomerExpansionTest::SetUp();
        addTemplate("T", {{3, 4}, {3, 2}}, {{0, 1}}, {{kAttachmentPointR1, 0, NO_LEAVING_ATOM}, {kAttachmentPointR3, 1, NO_LEAVING_ATOM}});
        addMonomer("4", "T", {0, -0.5f});
        addMonomer("1", "T", {0, 1});
        addMonomer("2", "T", {0, -1});
        addMonomer("3", "T", {0, 0.5f});
        link("1", kAttachmentPointR3, "3", kAttachmentPointR1);
        link("2", kAttachmentPointR3, "4", kAttachmentPointR1);
        pair("4", "3");
    }

    // The branch on `upper` looks down at the branch on `lower`, which looks up.
    void expectPaired(const char* upper, const char* upper_branch, const char* lower, const char* lower_branch)
    {
        EXPECT_GT(point(upper_branch, 0).y, point(upper_branch, 1).y);
        EXPECT_GT(point(upper_branch, 1).y, point(lower_branch, 1).y);
        EXPECT_GT(point(lower_branch, 1).y, point(lower_branch, 0).y);
        EXPECT_NEAR(point(upper_branch, 0).x, point(lower_branch, 0).x, TOLERANCE);
        EXPECT_NEAR(1.f, (point(upper, 1) - point(upper_branch, 0)).length(), TOLERANCE);
        EXPECT_NEAR(1.f, (point(lower, 1) - point(lower_branch, 0)).length(), TOLERANCE);
    }
};

TEST_F(IndigoCoreDuplexExpansionTest, FacesPairedBranchesTowardEachOther)
{
    indigoExpand(document);
    expectPaired("1", "3", "2", "4");
    ASSERT_EQ(3, document.connections().size());
    EXPECT_EQ(KetConnectionHydro, document.connections().back().connectionType());
}

TEST_F(IndigoCoreDuplexExpansionTest, PairsStrandWithTheOneExpandedBefore)
{
    select({"1", "3"});
    indigoExpand(document);
    const auto top = middle("1");
    select({});
    indigoExpand(document);
    expectPoint(top, middle("1"), "the strand expanded first");
    expectPaired("1", "3", "2", "4");
}

TEST_F(IndigoCoreDuplexExpansionTest, PutsNewStrandWhereExpandedBranchesLook)
{
    select({"2", "4"});
    indigoExpand(document);
    const auto kept = middle("2");
    select({"1", "3"});
    indigoExpand(document);
    expectPoint(kept, middle("2"), "the strand expanded first");
    expectPaired("2", "4", "1", "3");
}

TEST_F(IndigoCoreDuplexExpansionTest, PutsNewStrandAboveBranchesThatLookUp)
{
    for (const char* id : {"2", "4"})
        setKetBoolProp(monomer(id), expanded, true);
    monomer("2").setPosition(Vec2f(0, -5));
    monomer("4").setPosition(Vec2f(0, -2));
    for (const char* id : {"2", "4"})
        monomer(id).setTransformation(Transformation(_2FLOAT(M_PI)));
    indigoExpand(document);
    expectPoint({0, -5}, middle("2"), "the expanded strand");
    expectPaired("1", "3", "2", "4");
}

TEST_F(IndigoCoreMonomerExpansionTest, MovesComponentWithExpandedMonomerOnlyOffAnother)
{
    addSegmentTemplate();
    addExpanded("0", "T", {3, 0});
    addExpanded("1", "T", {0, 0});
    addMonomer("2", "T", {1, 0});
    addExpanded("3", "T", {0, 0.5f});
    addMonomer("4", "T", {1, 0.5f});
    chain({"1", "2"});
    chain({"3", "4"});
    indigoExpand(document);
    expectPoint({3, 0}, middle("0"), "the component without new monomers");
    // The new monomer of the second component ends at 2.5, where the first one begins.
    EXPECT_GT(point("1", 0).x, point("0", 1).x);
    expectPoint({2, 0}, middle("2") - middle("1"), "the component moved as a whole");
    expectPoint({0, 0.5f}, middle("3"), "the component that covers nothing");
}
