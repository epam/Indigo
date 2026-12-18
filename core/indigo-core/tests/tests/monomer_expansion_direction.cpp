/****************************************************************************
 * Copyright (C) from 2009 to Present EPAM Systems.
 * This file is part of Indigo toolkit, licensed under the Apache License, 2.0.
 * http://www.apache.org/licenses/LICENSE-2.0
 ***************************************************************************/

#include "common.h"
#include "molecule/ket_document.h"
#include "molecule/ket_document_json_loader.h"
#include "molecule/mm_expand.h"

using namespace indigo;

TEST_F(IndigoCoreTest, MonomerExpansionMovesOnlyUnexpandedOccurrences)
{
    const char* json = R"({
        "root":{"nodes":[{"$ref":"a"},{"$ref":"b"},{"$ref":"c"},{"$ref":"d"}],
            "templates":[{"$ref":"monomerTemplate-T"}],"connections":[
                {"connectionType":"single","endpoint1":{"monomerId":"a","attachmentPointId":"R2"},"endpoint2":{"monomerId":"b","attachmentPointId":"R1"}},
                {"connectionType":"single","endpoint1":{"monomerId":"c","attachmentPointId":"R2"},"endpoint2":{"monomerId":"d","attachmentPointId":"R1"}}]},
        "a":{"type":"monomer","id":"0","alias":"T","templateId":"T","expanded":true,"position":{"x":12,"y":4},"transformation":{"rotate":7.8539816}},
        "b":{"type":"monomer","id":"1","alias":"T","templateId":"T","expanded":true,"position":{"x":12,"y":4},"transformation":{"rotate":1.5707963}},
        "c":{"type":"monomer","id":"2","alias":"T","templateId":"T","expanded":true,"position":{"x":12,"y":5},"transformation":{"flip":"vertical","shift":{"x":1,"y":2}}},
        "d":{"type":"monomer","id":"3","alias":"T","templateId":"T","position":{"x":12,"y":5}},
        "monomerTemplate-T":{"type":"monomerTemplate","id":"T","class":"CHEM","alias":"T",
            "atoms":[{"label":"C","location":[-0.5,0,0]},{"label":"C","location":[0.5,0,0]}],
            "bonds":[{"type":1,"atoms":[0,1]}],"attachmentPoints":[{"attachmentAtom":0,"type":"left"},{"attachmentAtom":1,"type":"right"}]}
    })";
    KetDocument document;
    KetDocumentJsonLoader loader;
    loader.parseJson(json, document);
    auto monomer = [&](const char* id) -> const KetMonomer& { return static_cast<const KetMonomer&>(*document.getMonomerById(id)); };
    const Transformation poses[] = {monomer("0").getTransformation(), monomer("1").getTransformation(), monomer("2").getTransformation()};
    auto& cached = document.getBaseMolecule();
    cached.setAtomXyz(2, 12.f, 5.f, 3.f);
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        SCOPED_TRACE(attempt);
        indigoExpand(document);
        for (const char* id : {"0", "1", "2"})
        {
            const auto& pose = poses[id[0] - '0'];
            EXPECT_FLOAT_EQ(12.f, monomer(id).position()->x);
            EXPECT_FLOAT_EQ(id[0] == '2' ? 5.f : 4.f, monomer(id).position()->y);
            EXPECT_FLOAT_EQ(pose.rotate, monomer(id).getTransformation().rotate);
            EXPECT_EQ(pose.flip, monomer(id).getTransformation().flip);
            EXPECT_FLOAT_EQ(pose.shift.x, monomer(id).getTransformation().shift.x);
            EXPECT_FLOAT_EQ(pose.shift.y, monomer(id).getTransformation().shift.y);
        }
        EXPECT_FLOAT_EQ(3.f, cached.getAtomXyz(2).z);
        EXPECT_FLOAT_EQ(15.f, monomer("3").position()->x);
        EXPECT_FLOAT_EQ(7.f, monomer("3").position()->y);
        EXPECT_EQ(DisplayOption::Expanded, cached.getTemplateAtomDisplayOption(3));
        EXPECT_FLOAT_EQ(15.f, cached.getAtomXyz(3).x);
        EXPECT_FLOAT_EQ(7.f, cached.getAtomXyz(3).y);
    }
}

TEST_F(IndigoCoreTest, MonomerExpansionAlignsBackboneAndBranchAttachmentAtoms)
{
    constexpr const char* json = R"({
        "root": {
            "nodes": [{"$ref":"right"},{"$ref":"junction"},{"$ref":"branch"},{"$ref":"other"},{"$ref":"other-right"}],
            "templates": [{"$ref":"monomerTemplate-T"}],
            "connections": [
                {"connectionType":"single","endpoint1":{"monomerId":"right","attachmentPointId":"R1"},"endpoint2":{"monomerId":"junction","attachmentPointId":"R2"}},
                {"connectionType":"single","endpoint1":{"monomerId":"branch","attachmentPointId":"R1"},"endpoint2":{"monomerId":"junction","attachmentPointId":"R3"}},
                {"connectionType":"single","endpoint1":{"monomerId":"other","attachmentPointId":"R2"},"endpoint2":{"monomerId":"other-right","attachmentPointId":"R1"}}
            ]
        },
        "right":{"type":"monomer","id":"12","alias":"T","templateId":"T","position":{"x":0,"y":8}},
        "junction":{"type":"monomer","id":"7","alias":"T","templateId":"T","position":{"x":4,"y":0}},
        "branch":{"type":"monomer","id":"101","alias":"T","templateId":"T","position":{"x":6,"y":0}},
        "other":{"type":"monomer","id":"210","alias":"T","templateId":"T","position":{"x":0,"y":8}},
        "other-right":{"type":"monomer","id":"311","alias":"T","templateId":"T","position":{"x":0,"y":4}},
        "monomerTemplate-T":{"type":"monomerTemplate","id":"T","class":"CHEM","alias":"T",
            "atoms":[{"label":"C","location":[4,3,0]},{"label":"C","location":[6,3,0]},{"label":"C","location":[5,4,0]},
                     {"label":"O","location":[3,3,0]},{"label":"O","location":[7,3.5,0]},{"label":"O","location":[5,5,0]}],
            "bonds":[{"type":1,"atoms":[0,1]},{"type":1,"atoms":[0,2]},{"type":1,"atoms":[0,3]},
                     {"type":1,"atoms":[1,4]},{"type":1,"atoms":[2,5]}],
            "attachmentPoints":[{"attachmentAtom":0,"type":"left","leavingGroup":{"atoms":[3]}},
                                {"attachmentAtom":1,"type":"right","leavingGroup":{"atoms":[4]}},
                                {"attachmentAtom":2,"type":"side","leavingGroup":{"atoms":[5]}}]
        }
    })";

    KetDocument document;
    KetDocumentJsonLoader loader;
    loader.parseJson(json, document);
    const auto fragment = document.templates().at("T").getTGroup();
    auto monomer = [&](const char* id) -> KetMonomer& { return static_cast<KetMonomer&>(*document.getMonomerById(id)); };
    auto point = [&](const char* id, int atom) {
        const auto& occurrence = monomer(id);
        auto displayed = fragment->fragment->applyTransformation(occurrence.getTransformation(), occurrence.position().value());
        return displayed->getAtomXyz(atom).projectZ();
    };
    auto check_links = [&]() {
        auto backbone = point("12", 0) - point("7", 1);
        auto branch = point("101", 0) - point("7", 2);
        auto other = point("311", 0) - point("210", 1);
        EXPECT_NEAR(1.f, backbone.x, 1e-4f);
        EXPECT_NEAR(0.f, backbone.y, 1e-4f);
        EXPECT_NEAR(0.f, branch.x, 1e-4f);
        EXPECT_NEAR(-1.f, branch.y, 1e-4f);
        EXPECT_NEAR(1.f, other.x, 1e-4f);
        EXPECT_NEAR(0.f, other.y, 1e-4f);
    };
    auto* cached = &document.getBaseMolecule();
    cached->name.readString("cache-only name", true);
    EXPECT_NE(DisplayOption::Expanded, cached->getTemplateAtomDisplayOption(1));
    indigoExpand(document);
    auto& updated = document.getBaseMolecule();
    ASSERT_EQ(cached, &updated);
    ASSERT_GT(updated.name.size(), 0);
    EXPECT_STREQ("cache-only name", updated.name.ptr());
    auto id = document.monomersIds().begin();
    for (int v : updated.vertices())
    {
        if (!updated.isTemplateAtom(v))
            continue;
        ASSERT_NE(id, document.monomersIds().end());
        const auto& occurrence = monomer((id++)->c_str());
        ASSERT_TRUE(occurrence.position());
        EXPECT_FLOAT_EQ(occurrence.position()->x, updated.getAtomXyz(v).x);
        EXPECT_FLOAT_EQ(occurrence.position()->y, updated.getAtomXyz(v).y);
        const auto& pose = updated.getTemplateAtomTransform(v);
        EXPECT_FLOAT_EQ(occurrence.getTransformation().rotate, pose.rotate);
        EXPECT_EQ(occurrence.getTransformation().flip, pose.flip);
        EXPECT_EQ(DisplayOption::Expanded, updated.getTemplateAtomDisplayOption(v));
    }
    EXPECT_EQ(document.monomersIds().end(), id);
    check_links();
    for (const char* id : {"7", "12", "210", "311"})
    {
        const auto& pose = monomer(id).getTransformation();
        const auto& backbone_pose = monomer("7").getTransformation();
        EXPECT_NEAR(backbone_pose.rotate, pose.rotate, 1e-4f) << id;
        EXPECT_EQ(backbone_pose.flip, pose.flip) << id;
        EXPECT_LT(point(id, 0).x, point(id, 1).x) << id;
        EXPECT_NEAR(point(id, 0).y, point(id, 1).y, 1e-4f) << id;
        EXPECT_LT(point(id, 3).x, point(id, 0).x) << id;
        EXPECT_GT(point(id, 4).x, point(id, 1).x) << id;
        EXPECT_LT(point(id, 2).y, (point(id, 0).y + point(id, 1).y) * 0.5f) << id;
    }
    EXPECT_LT(point("7", 0).x, point("7", 1).x);
    EXPECT_LT(point("7", 1).x, point("12", 0).x);
    EXPECT_LT(point("12", 0).x, point("12", 1).x);
    EXPECT_GT(point("101", 0).y, point("101", 1).y);
    EXPECT_GT(point("101", 3).y, point("101", 0).y);
    EXPECT_GT(point("210", 0).x, point("12", 1).x);
    EXPECT_EQ(DisplayOption::Expanded, document.getBaseMolecule().getTemplateAtomDisplayOption(1));
    auto atoms = document.getBaseMolecule().expandedMonomersToAtoms();
    EXPECT_GT(atoms->vertexCount(), 5);
    EXPECT_EQ(Transformation::FlipType::vertical, monomer("7").getTransformation().flip);
    auto before = point("12", 0);
    indigoExpand(document);
    check_links();
    EXPECT_NEAR(0.f, (point("12", 0) - before).length(), 1e-4f);

    setKetBoolProp(monomer("101"), selected, true);
    before = point("7", 2);
    indigoExpand(document);
    EXPECT_NEAR(0.f, (point("7", 2) - before).length(), 1e-4f);
    EXPECT_NEAR(-1.f, (point("101", 0) - before).y, 1e-4f);
}

TEST_F(IndigoCoreTest, MonomerExpansionPlacesRingAttachmentsClockwise)
{
    constexpr const char* json = R"({
        "root": {
            "nodes":[{"$ref":"c"},{"$ref":"a"},{"$ref":"d"},{"$ref":"b"},{"$ref":"branch-a"},{"$ref":"branch-c"}],
            "templates":[{"$ref":"monomerTemplate-T"},{"$ref":"monomerTemplate-B"}],
            "connections":[
                {"connectionType":"single","endpoint1":{"monomerId":"b","attachmentPointId":"R1"},"endpoint2":{"monomerId":"a","attachmentPointId":"R2"}},
                {"connectionType":"single","endpoint1":{"monomerId":"c","attachmentPointId":"R2"},"endpoint2":{"monomerId":"d","attachmentPointId":"R1"}},
                {"connectionType":"single","endpoint1":{"monomerId":"d","attachmentPointId":"R2"},"endpoint2":{"monomerId":"a","attachmentPointId":"R1"}},
                {"connectionType":"single","endpoint1":{"monomerId":"b","attachmentPointId":"R2"},"endpoint2":{"monomerId":"c","attachmentPointId":"R1"}},
                {"connectionType":"single","endpoint1":{"monomerId":"a","attachmentPointId":"R3"},"endpoint2":{"monomerId":"branch-a","attachmentPointId":"R1"}},
                {"connectionType":"single","endpoint1":{"monomerId":"branch-c","attachmentPointId":"R1"},"endpoint2":{"monomerId":"c","attachmentPointId":"R3"}}
            ]
        },
        "a":{"type":"monomer","id":"11","alias":"T","templateId":"T","position":{"x":2,"y":0}},
        "b":{"type":"monomer","id":"22","alias":"T","templateId":"T","position":{"x":0,"y":2}},
        "c":{"type":"monomer","id":"33","alias":"T","templateId":"T","position":{"x":-2,"y":0}},
        "d":{"type":"monomer","id":"44","alias":"T","templateId":"T","position":{"x":0,"y":-2}},
        "branch-a":{"type":"monomer","id":"55","alias":"B","templateId":"B","position":{"x":2,"y":1}},
        "branch-c":{"type":"monomer","id":"66","alias":"B","templateId":"B","position":{"x":-2,"y":1}},
        "monomerTemplate-B":{"type":"monomerTemplate","id":"B","class":"Base","alias":"B",
            "atoms":[{"label":"C","location":[2,1,0]},{"label":"C","location":[2.5,1,0]}],
            "bonds":[{"type":1,"atoms":[0,1]}],
            "attachmentPoints":[{"attachmentAtom":0,"type":"left"}]
        },
        "monomerTemplate-T":{"type":"monomerTemplate","id":"T","class":"CHEM","alias":"T",
            "atoms":[{"label":"C","location":[3,2,0]},{"label":"C","location":[5,2,0]},{"label":"O","location":[4,3,0]}],
            "bonds":[{"type":1,"atoms":[0,1]},{"type":1,"atoms":[1,2]}],
            "attachmentPoints":[{"attachmentAtom":0,"type":"left"},{"attachmentAtom":1,"type":"right"},{"attachmentAtom":2,"type":"side"}]
        }
    })";
    KetDocument document;
    KetDocumentJsonLoader loader;
    loader.parseJson(json, document);
    const auto group = document.templates().at("T").getTGroup();
    const auto base = document.templates().at("B").getTGroup();
    auto point = [&](const char* id, const TGroup& shape, int atom) {
        const auto& monomer = static_cast<const KetMonomer&>(*document.getMonomerById(id));
        auto displayed = shape.fragment->applyTransformation(monomer.getTransformation(), monomer.position().value());
        return displayed->getAtomXyz(atom).projectZ();
    };
    auto check_ring = [&]() {
        for (const auto& id : document.monomersIds())
        {
            const auto& monomer = static_cast<const KetMonomer&>(*document.getMonomerById(id));
            EXPECT_LE(std::abs(monomer.getTransformation().rotate), _2FLOAT(M_PI)) << id;
        }
        std::vector<Vec2f> points;
        Vec2f center(0, 0);
        for (const char* id : {"11", "22", "33", "44"})
        {
            for (int atom : {0, 1})
            {
                points.push_back(point(id, *group, atom));
                center += points.back();
            }
        }
        center.scale(1.f / points.size());
        float radius = (points.front() - center).length();
        for (size_t i = 0; i < points.size(); ++i)
        {
            const auto& next = points[(i + 1) % points.size()];
            EXPECT_NEAR(radius, (points[i] - center).length(), 1e-4f) << i;
            EXPECT_LT(Vec2f::cross(points[i] - center, next - center), 0.f) << i;
            EXPECT_NEAR(i % 2 == 0 ? 2.f : 1.f, (next - points[i]).length(), 1e-4f) << i;
        }
        auto inside = point("55", *base, 0), outside = point("66", *base, 0);
        EXPECT_LT((inside - center).length(), radius);
        EXPECT_GT((outside - center).length(), radius);
        EXPECT_NEAR(1.f, (inside - point("11", *group, 2)).length(), 1e-4f);
        EXPECT_NEAR(1.f, (outside - point("33", *group, 2)).length(), 1e-4f);
    };
    indigoExpand(document);
    check_ring();
    indigoExpand(document);
    check_ring();

    auto& fixed = static_cast<KetMonomer&>(*document.getMonomerById("11"));
    auto position = fixed.position().value();
    auto transform = fixed.getTransformation();
    auto& moving = static_cast<KetMonomer&>(*document.getMonomerById("22"));
    setKetBoolProp(moving, selected, true);
    const auto selected_position = moving.position().value();
    const auto selected_transform = moving.getTransformation();
    indigoExpand(document);
    EXPECT_FLOAT_EQ(selected_position.x, moving.position()->x);
    EXPECT_FLOAT_EQ(selected_position.y, moving.position()->y);
    EXPECT_FLOAT_EQ(selected_transform.rotate, moving.getTransformation().rotate);
    EXPECT_EQ(selected_transform.flip, moving.getTransformation().flip);
    EXPECT_FLOAT_EQ(position.x, fixed.position()->x);
    EXPECT_FLOAT_EQ(position.y, fixed.position()->y);
    EXPECT_FLOAT_EQ(transform.rotate, fixed.getTransformation().rotate);
    EXPECT_EQ(transform.flip, fixed.getTransformation().flip);
}

TEST_F(IndigoCoreTest, MonomerExpansionFacesHydrogenPairedBranchesTowardEachOther)
{
    constexpr const char* json = R"({
      "root":{"nodes":[{"$ref":"b"},{"$ref":"top"},{"$ref":"bottom"},{"$ref":"a"}],
              "templates":[{"$ref":"monomerTemplate-T"}],"connections":[
        {"connectionType":"single","endpoint1":{"monomerId":"top","attachmentPointId":"R3"},"endpoint2":{"monomerId":"a","attachmentPointId":"R1"}},
        {"connectionType":"single","endpoint1":{"monomerId":"bottom","attachmentPointId":"R3"},"endpoint2":{"monomerId":"b","attachmentPointId":"R1"}},
        {"connectionType":"hydrogen","endpoint1":{"monomerId":"b"},"endpoint2":{"monomerId":"a"}}]},
      "top":{"type":"monomer","id":"1","alias":"T","templateId":"T","position":{"x":0,"y":1}},
      "bottom":{"type":"monomer","id":"2","alias":"T","templateId":"T","position":{"x":0,"y":-1}},
      "a":{"type":"monomer","id":"3","alias":"T","templateId":"T","position":{"x":0,"y":0.5}},
      "b":{"type":"monomer","id":"4","alias":"T","templateId":"T","position":{"x":0,"y":-0.5}},
      "monomerTemplate-T":{"type":"monomerTemplate","id":"T","class":"CHEM","alias":"T",
        "atoms":[{"label":"C","location":[3,4,0]},{"label":"C","location":[3,2,0]}],
        "bonds":[{"type":1,"atoms":[0,1]}],
        "attachmentPoints":[{"attachmentAtom":0,"type":"left"},{"attachmentAtom":1,"type":"side"}]}
    })";
    KetDocument document;
    KetDocumentJsonLoader loader;
    loader.parseJson(json, document);
    const auto template_group = document.templates().at("T").getTGroup();
    auto point = [&](const char* id, int atom) {
        const auto& monomer = static_cast<const KetMonomer&>(*document.getMonomerById(id));
        auto displayed = template_group->fragment->applyTransformation(monomer.getTransformation(), monomer.position().value());
        return displayed->getAtomXyz(atom).projectZ();
    };
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        SCOPED_TRACE(attempt);
        indigoExpand(document);
        EXPECT_GT(point("3", 0).y, point("3", 1).y);
        EXPECT_GT(point("3", 1).y, point("4", 1).y);
        EXPECT_GT(point("4", 1).y, point("4", 0).y);
        EXPECT_NEAR(point("3", 0).x, point("4", 0).x, 1e-4f);
        EXPECT_NEAR(1.f, (point("1", 1) - point("3", 0)).length(), 1e-4f);
        EXPECT_NEAR(1.f, (point("2", 1) - point("4", 0)).length(), 1e-4f);
        ASSERT_EQ(3, document.connections().size());
        EXPECT_EQ(KetConnectionHydro, document.connections().back().connectionType());
    }
}
