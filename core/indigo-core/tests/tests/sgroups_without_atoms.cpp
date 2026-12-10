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

#include <gtest/gtest.h>

#include <initializer_list>
#include <map>
#include <string>
#include <vector>

#include <base_cpp/array.h>
#include <molecule/elements.h>
#include <molecule/molecule.h>
#include <molecule/molecule_sgroups.h>

using namespace indigo;

namespace
{
    const int NO_PARENT = -1;
    const char* const MOLECULE_DATA = "of the molecule";

    using LabelsByPosition = std::map<int, std::string>;
    using ParentLabels = std::map<std::string, std::string>; // the label of each group and of its parent, "" for none
    using ParentsByPosition = std::map<int, int>;

    // Bond i joins atoms i and i + 1
    void buildChain(Molecule& mol, int atom_count)
    {
        for (int atom_idx = 0; atom_idx < atom_count; atom_idx++)
            mol.addAtom(ELEM_C);
        for (int atom_idx = 1; atom_idx < atom_count; atom_idx++)
            mol.addBond(atom_idx - 1, atom_idx, BOND_SINGLE);
    }

    Array<int> indices(std::initializer_list<int> values)
    {
        Array<int> array;
        for (int value : values)
            array.push(value);
        return array;
    }

    int addGroup(BaseMolecule& mol, int sg_type, const char* label, std::initializer_list<int> atoms, int parent_idx)
    {
        const int sgroup_idx = mol.sgroups.addSGroup(sg_type);
        SGroup& sgroup = mol.sgroups.getSGroup(sgroup_idx);
        sgroup.label.readString(label, true);
        sgroup.parent_idx = parent_idx;
        for (int atom_idx : atoms)
            sgroup.atoms.push(atom_idx);
        return sgroup_idx;
    }

    int addDataOnBonds(BaseMolecule& mol, const char* label, std::initializer_list<int> bonds, int parent_idx)
    {
        const int sgroup_idx = addGroup(mol, SGroup::SG_TYPE_DAT, label, {}, parent_idx);
        for (int bond_idx : bonds)
            mol.sgroups.getSGroup(sgroup_idx).getBonds().push(bond_idx);
        return sgroup_idx;
    }

    void makeEachTheParentOfTheOther(MoleculeSGroups& sgroups, int first, int second)
    {
        sgroups.getSGroup(first).parent_idx = second;
        sgroups.getSGroup(second).parent_idx = first;
    }

    std::string labelOf(BaseMolecule& mol, int sgroup_idx)
    {
        const Array<char>& label = mol.sgroups.getSGroup(sgroup_idx).label;
        return label.size() > 0 ? label.ptr() : "";
    }

    LabelsByPosition labelsByPosition(BaseMolecule& mol)
    {
        LabelsByPosition labels;
        for (int sgroup_idx = mol.sgroups.begin(); sgroup_idx != mol.sgroups.end(); sgroup_idx = mol.sgroups.next(sgroup_idx))
            labels[sgroup_idx] = labelOf(mol, sgroup_idx);
        return labels;
    }

    ParentLabels parentLabels(BaseMolecule& mol)
    {
        ParentLabels links;
        const std::vector<int> parents = mol.sgroups.resolveParents();
        for (int sgroup_idx = mol.sgroups.begin(); sgroup_idx != mol.sgroups.end(); sgroup_idx = mol.sgroups.next(sgroup_idx))
            links[labelOf(mol, sgroup_idx)] = parents[sgroup_idx] >= 0 ? labelOf(mol, parents[sgroup_idx]) : "";
        return links;
    }

    ParentsByPosition parentsByPosition(MoleculeSGroups& sgroups)
    {
        ParentsByPosition result;
        const std::vector<int> parents = sgroups.resolveParents();
        for (int sgroup_idx = sgroups.begin(); sgroup_idx != sgroups.end(); sgroup_idx = sgroups.next(sgroup_idx))
            result[sgroup_idx] = parents[sgroup_idx];
        return result;
    }
} // namespace

// ---- what a group holds ---------------------------------------------------

TEST(SGroupHolds, MoleculeDataIsADataSGroupWithNothingAndNoParent)
{
    Molecule mol;
    buildChain(mol, 2);
    const int bare_data = addGroup(mol, SGroup::SG_TYPE_DAT, MOLECULE_DATA, {}, NO_PARENT);
    const int data_on_atom = addGroup(mol, SGroup::SG_TYPE_DAT, "on an atom", {0}, NO_PARENT);
    const int data_on_bond = addDataOnBonds(mol, "on a bond", {0}, NO_PARENT);
    const int data_on_crossing_bond = addGroup(mol, SGroup::SG_TYPE_DAT, "on a crossing bond", {}, NO_PARENT);
    mol.sgroups.getSGroup(data_on_crossing_bond).xbonds.push(0);
    const int bare_generic = addGroup(mol, SGroup::SG_TYPE_GEN, "generic", {}, NO_PARENT);
    const int generic_on_crossing_bond = addGroup(mol, SGroup::SG_TYPE_GEN, "generic on a crossing bond", {}, NO_PARENT);
    mol.sgroups.getSGroup(generic_on_crossing_bond).xbonds.push(0);

    EXPECT_TRUE(mol.sgroups.getSGroup(bare_data).holdsMoleculeData(NO_PARENT));
    EXPECT_FALSE(mol.sgroups.getSGroup(bare_data).holdsMoleculeData(bare_generic));
    for (int sgroup_idx : {data_on_atom, data_on_bond, data_on_crossing_bond, bare_generic})
        EXPECT_FALSE(mol.sgroups.getSGroup(sgroup_idx).holdsMoleculeData(NO_PARENT)) << labelOf(mol, sgroup_idx);

    // The crossing bonds of a data S-group are not its bonds, those of any other group are
    for (int sgroup_idx : {data_on_atom, data_on_bond, generic_on_crossing_bond})
        EXPECT_TRUE(mol.sgroups.getSGroup(sgroup_idx).holdsAtomsOrBonds()) << labelOf(mol, sgroup_idx);
    for (int sgroup_idx : {bare_data, data_on_crossing_bond, bare_generic})
        EXPECT_FALSE(mol.sgroups.getSGroup(sgroup_idx).holdsAtomsOrBonds()) << labelOf(mol, sgroup_idx);
}

// ---- copies ---------------------------------------------------------------

TEST(SGroupsInACopy, ACloneKeepsMoleculeDataInPlace)
{
    Molecule source;
    buildChain(source, 2);
    addGroup(source, SGroup::SG_TYPE_DAT, MOLECULE_DATA, {}, NO_PARENT);
    addGroup(source, SGroup::SG_TYPE_SRU, "unit", {0}, NO_PARENT);
    addGroup(source, SGroup::SG_TYPE_DAT, "on atom 1", {1}, NO_PARENT);
    const LabelsByPosition in_source = labelsByPosition(source);

    Molecule cloned;
    cloned.clone(source);
    EXPECT_EQ(in_source, labelsByPosition(cloned));

    Molecule cloned_keeping_indices;
    cloned_keeping_indices.clone_KeepIndices(source);
    EXPECT_EQ(in_source, labelsByPosition(cloned_keeping_indices));
}

TEST(SGroupsInACopy, OnlyACopyWithTheFlagTakesMoleculeData)
{
    Molecule source;
    buildChain(source, 2);
    addGroup(source, SGroup::SG_TYPE_DAT, MOLECULE_DATA, {}, NO_PARENT);
    addGroup(source, SGroup::SG_TYPE_GEN, "generic", {0}, NO_PARENT);
    const ParentLabels without_molecule_data = {{"generic", ""}};
    const ParentLabels with_molecule_data = {{MOLECULE_DATA, ""}, {"generic", ""}};

    Molecule merged;
    merged.addAtom(ELEM_N);
    merged.mergeWithMolecule(source, nullptr);
    EXPECT_EQ(without_molecule_data, parentLabels(merged));

    Molecule merged_with_the_flag;
    merged_with_the_flag.addAtom(ELEM_N);
    merged_with_the_flag.mergeWithMolecule(source, nullptr, COPY_MOLECULE_DATA);
    EXPECT_EQ(with_molecule_data, parentLabels(merged_with_the_flag));

    Molecule all_atoms;
    all_atoms.makeSubmolecule(source, indices({0, 1}), nullptr);
    EXPECT_EQ(without_molecule_data, parentLabels(all_atoms));

    Molecule all_atoms_with_the_flag;
    all_atoms_with_the_flag.makeSubmolecule(source, indices({0, 1}), nullptr, COPY_MOLECULE_DATA);
    EXPECT_EQ(with_molecule_data, parentLabels(all_atoms_with_the_flag));
}

TEST(SGroupsInACopy, AGroupWithoutAtomsGoesWithItsNearestCopiedAncestor)
{
    Molecule source;
    buildChain(source, 3);
    const int outer = addGroup(source, SGroup::SG_TYPE_GEN, "outer", {0, 1}, NO_PARENT);
    const int inner = addGroup(source, SGroup::SG_TYPE_GEN, "inner", {1}, outer);
    addGroup(source, SGroup::SG_TYPE_DAT, "data", {}, inner);

    Molecule atom_0;
    atom_0.makeSubmolecule(source, indices({0}), nullptr);
    EXPECT_EQ((ParentLabels{{"outer", ""}, {"data", "outer"}}), parentLabels(atom_0));

    Molecule atom_1;
    atom_1.makeSubmolecule(source, indices({1}), nullptr);
    EXPECT_EQ((ParentLabels{{"outer", ""}, {"inner", "outer"}, {"data", "inner"}}), parentLabels(atom_1));

    Molecule atom_2;
    atom_2.makeSubmolecule(source, indices({2}), nullptr);
    EXPECT_EQ(ParentLabels(), parentLabels(atom_2));
}

TEST(SGroupsInACopy, AGroupOnBondsOnlyGoesWithItsBonds)
{
    Molecule source;
    buildChain(source, 3);
    const int on_bond = addDataOnBonds(source, "on bond 0", {0}, NO_PARENT);
    addGroup(source, SGroup::SG_TYPE_DAT, "under it", {}, on_bond);

    Molecule with_bond_0;
    with_bond_0.makeEdgeSubmolecule(source, indices({0, 1, 2}), indices({0}), nullptr);
    EXPECT_EQ((ParentLabels{{"on bond 0", ""}, {"under it", "on bond 0"}}), parentLabels(with_bond_0));

    Molecule with_bond_1;
    with_bond_1.makeEdgeSubmolecule(source, indices({0, 1, 2}), indices({1}), nullptr);
    EXPECT_EQ(ParentLabels(), parentLabels(with_bond_1));
}

TEST(SGroupsInACopy, GroupsUnderMoleculeDataGoWithIt)
{
    Molecule source;
    buildChain(source, 2);
    const int molecule_data = addGroup(source, SGroup::SG_TYPE_DAT, MOLECULE_DATA, {}, NO_PARENT);
    addGroup(source, SGroup::SG_TYPE_DAT, "under it", {}, molecule_data);
    addGroup(source, SGroup::SG_TYPE_GEN, "generic", {0}, molecule_data);

    Molecule cloned;
    cloned.clone(source);
    EXPECT_EQ((ParentLabels{{MOLECULE_DATA, ""}, {"under it", MOLECULE_DATA}, {"generic", MOLECULE_DATA}}), parentLabels(cloned));

    Molecule atom_0;
    atom_0.makeSubmolecule(source, indices({0}), nullptr);
    EXPECT_EQ((ParentLabels{{"generic", ""}}), parentLabels(atom_0));
}

TEST(SGroupsInACopy, ACycleOfParentsKeepsNothing)
{
    Molecule source;
    buildChain(source, 2);
    const int unit = addGroup(source, SGroup::SG_TYPE_SRU, "unit", {0}, NO_PARENT);
    const int data = addGroup(source, SGroup::SG_TYPE_DAT, "data", {}, NO_PARENT);
    makeEachTheParentOfTheOther(source.sgroups, unit, data);

    Molecule cloned;
    cloned.clone(source);
    EXPECT_EQ((ParentLabels{{"unit", ""}}), parentLabels(cloned));
}

// ---- removals -------------------------------------------------------------

TEST(SGroupsAfterARemoval, MoleculeDataAndItsGroupsStay)
{
    Molecule source;
    buildChain(source, 3);
    const int molecule_data = addGroup(source, SGroup::SG_TYPE_DAT, MOLECULE_DATA, {}, NO_PARENT);
    addGroup(source, SGroup::SG_TYPE_DAT, "under it", {}, molecule_data);
    addGroup(source, SGroup::SG_TYPE_GEN, "generic", {0}, molecule_data);
    const ParentLabels all = {{MOLECULE_DATA, ""}, {"under it", MOLECULE_DATA}, {"generic", MOLECULE_DATA}};

    Molecule without_atom_1;
    without_atom_1.clone(source);
    without_atom_1.removeAtoms(indices({1}));
    EXPECT_EQ(all, parentLabels(without_atom_1));

    Molecule without_bond_0;
    without_bond_0.clone(source);
    without_bond_0.removeBonds(indices({0}));
    EXPECT_EQ(all, parentLabels(without_bond_0));

    Molecule without_atom_0;
    without_atom_0.clone(source);
    without_atom_0.removeAtoms(indices({0}));
    EXPECT_EQ((ParentLabels{{MOLECULE_DATA, ""}, {"under it", MOLECULE_DATA}}), parentLabels(without_atom_0));
}

TEST(SGroupsAfterARemoval, AGroupOnBondsOnlyGoesWithTheLastOfThem)
{
    Molecule source;
    buildChain(source, 4);
    addDataOnBonds(source, "on bonds 0 and 1", {0, 1}, NO_PARENT);
    const ParentLabels kept = {{"on bonds 0 and 1", ""}};

    Molecule by_atoms;
    by_atoms.clone(source);
    by_atoms.removeAtoms(indices({0}));
    EXPECT_EQ(kept, parentLabels(by_atoms));
    by_atoms.removeAtoms(indices({2}));
    EXPECT_EQ(ParentLabels(), parentLabels(by_atoms));

    Molecule by_bonds;
    by_bonds.clone(source);
    by_bonds.removeBonds(indices({0}));
    EXPECT_EQ(kept, parentLabels(by_bonds));
    by_bonds.removeBonds(indices({1}));
    EXPECT_EQ(ParentLabels(), parentLabels(by_bonds));
}

TEST(SGroupsAfterARemoval, AGroupWithoutAtomsGoesWithItsAncestor)
{
    Molecule mol;
    buildChain(mol, 3);
    const int generic = addGroup(mol, SGroup::SG_TYPE_GEN, "generic", {0}, NO_PARENT);
    addGroup(mol, SGroup::SG_TYPE_DAT, "under the generic", {}, generic);
    const int on_bond = addDataOnBonds(mol, "on bond 1", {1}, NO_PARENT);
    addGroup(mol, SGroup::SG_TYPE_DAT, "under the bond", {}, on_bond);

    mol.removeAtoms(indices({0}));
    EXPECT_EQ((ParentLabels{{"on bond 1", ""}, {"under the bond", "on bond 1"}}), parentLabels(mol));

    mol.removeBonds(indices({1}));
    EXPECT_EQ(ParentLabels(), parentLabels(mol));
}

TEST(SGroupsAfterARemoval, ADataSGroupOnCrossingBondsOnlyGoesWithTheLastOfThem)
{
    Molecule mol;
    buildChain(mol, 3);
    const int data = addGroup(mol, SGroup::SG_TYPE_DAT, "on crossing bond 1", {}, NO_PARENT);
    mol.sgroups.getSGroup(data).xbonds.push(1);

    mol.removeBonds(indices({0}));
    EXPECT_EQ((ParentLabels{{"on crossing bond 1", ""}}), parentLabels(mol));

    mol.removeBonds(indices({1}));
    EXPECT_EQ(ParentLabels(), parentLabels(mol));
}

TEST(SGroupsAfterARemoval, TwoAncestorsRemovedAtOnceLeaveTheNearestOneLeft)
{
    Molecule mol;
    buildChain(mol, 3);
    const int outer = addGroup(mol, SGroup::SG_TYPE_GEN, "outer", {0, 1, 2}, NO_PARENT);
    const int middle = addGroup(mol, SGroup::SG_TYPE_GEN, "middle", {1}, outer);
    const int inner = addGroup(mol, SGroup::SG_TYPE_GEN, "inner", {2}, middle);
    addGroup(mol, SGroup::SG_TYPE_DAT, "data", {}, inner);

    mol.removeAtoms(indices({1, 2}));

    EXPECT_EQ((ParentLabels{{"outer", ""}, {"data", "outer"}}), parentLabels(mol));
}

TEST(SGroupsAfterARemoval, ACycleOfParentsKeepsNothing)
{
    Molecule mol;
    buildChain(mol, 3);
    const int unit = addGroup(mol, SGroup::SG_TYPE_SRU, "unit", {0}, NO_PARENT);
    const int data = addGroup(mol, SGroup::SG_TYPE_DAT, "data", {}, NO_PARENT);
    makeEachTheParentOfTheOther(mol.sgroups, unit, data);

    mol.removeAtoms(indices({2}));

    EXPECT_EQ((ParentLabels{{"unit", ""}}), parentLabels(mol));
}

// ---- ancestors ------------------------------------------------------------

TEST(SGroupAncestors, NearestAncestorsSkipTheUnwanted)
{
    MoleculeSGroups sgroups;
    const int top = sgroups.addSGroup(SGroup::SG_TYPE_GEN);
    int parent = top;
    for (int depth = 1; depth < 4; depth++)
    {
        const int child = sgroups.addSGroup(SGroup::SG_TYPE_GEN);
        sgroups.getSGroup(child).parent_idx = parent;
        parent = child;
    }

    const std::vector<int> nearest = sgroups.nearestAncestors(sgroups.resolveParents(), [top](int sgroup_idx) { return sgroup_idx == top; });

    EXPECT_EQ(std::vector<int>({NO_PARENT, top, top, top}), nearest);
}

TEST(SGroupAncestors, AWantedGroupOnACycleIsNotItsOwnAncestor)
{
    MoleculeSGroups sgroups;
    const int first = sgroups.addSGroup(SGroup::SG_TYPE_GEN);
    const int wanted = sgroups.addSGroup(SGroup::SG_TYPE_GEN);
    sgroups.getSGroup(first).parent_idx = wanted;
    sgroups.getSGroup(wanted).parent_idx = first;

    const std::vector<int> nearest = sgroups.nearestAncestors(sgroups.resolveParents(), [wanted](int sgroup_idx) { return sgroup_idx == wanted; });

    EXPECT_EQ(wanted, nearest[first]);
    EXPECT_EQ(NO_PARENT, nearest[wanted]);
}

namespace
{
    void buildTreeAndCycle(MoleculeSGroups& sgroups)
    {
        const int parent_of_each[] = {NO_PARENT, 0, 1, 2, 1, 4, 7, 6, 7};
        for (int parent : parent_of_each)
            sgroups.getSGroup(sgroups.addSGroup(SGroup::SG_TYPE_GEN)).parent_idx = parent;
    }
} // namespace

TEST(SGroupAncestors, RemovingGroupsAtOnceEqualsRemovingThemOneByOne)
{
    const std::vector<int> removed = {1, 2, 4, 7};

    MoleculeSGroups at_once;
    buildTreeAndCycle(at_once);
    at_once.removeMovingChildrenToAncestors(removed);

    MoleculeSGroups one_by_one;
    buildTreeAndCycle(one_by_one);
    for (int sgroup_idx : removed)
        one_by_one.removeMovingChildrenToGrandparent(sgroup_idx);

    const ParentsByPosition expected = {{0, NO_PARENT}, {3, 0}, {5, 0}, {6, NO_PARENT}, {8, 6}};
    EXPECT_EQ(expected, parentsByPosition(at_once));
    EXPECT_EQ(expected, parentsByPosition(one_by_one));
}
