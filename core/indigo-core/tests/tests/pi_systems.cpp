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

// Pi systems and the electron counts that decide membership. Every expected value is worked
// out by hand: counts from the element's valence electrons, the charge, the bonds with their
// hydrogens, the radical and the dative bonds; systems as atom and bond indices in the order
// the test adds them.

#include <gtest/gtest.h>

#include <optional>
#include <vector>

#include <molecule/elements.h>
#include <molecule/molecule.h>
#include <molecule/molecule_attachment_groups.h>
#include <molecule/molecule_pi_systems.h>

#include "common.h"

using namespace indigo;

class IndigoCorePiSystemsTest : public IndigoCoreTest
{
protected:
    struct Counts
    {
        std::optional<int> remaining_electrons;
        bool lone_pair;
        bool empty_orbital;
    };

    static Counts countsOf(Molecule& mol, int atom_idx)
    {
        MoleculePiSystems pi_systems(mol);
        return {pi_systems.remainingElectrons(atom_idx), pi_systems.hasLonePair(atom_idx), pi_systems.hasEmptyOrbital(atom_idx)};
    }

    static void expectCounts(const Counts& counts, int remaining_electrons, bool lone_pair, bool empty_orbital)
    {
        ASSERT_TRUE(counts.remaining_electrons.has_value());
        EXPECT_EQ(remaining_electrons, *counts.remaining_electrons);
        EXPECT_EQ(lone_pair, counts.lone_pair);
        EXPECT_EQ(empty_orbital, counts.empty_orbital);
    }

    static int addCharged(Molecule& mol, int element, int charge)
    {
        const int atom = mol.addAtom(element);
        mol.setAtomCharge(atom, charge);
        return atom;
    }

    // Methyl carbon with one substituent of `element`; returns the substituent.
    static int addMethylSubstituent(Molecule& mol, int element, int charge)
    {
        const int carbon = mol.addAtom(ELEM_C);
        const int substituent = addCharged(mol, element, charge);
        mol.addBond(carbon, substituent, BOND_SINGLE);
        return substituent;
    }

    // A ring of CH carbons joined by aromatic bonds.
    static void makeAromaticRing(Molecule& mol, int size)
    {
        for (int i = 0; i < size; i++)
            mol.addAtom(ELEM_C);
        for (int i = 0; i < size; i++)
            mol.addBond(i, (i + 1) % size, BOND_AROMATIC);
        for (int i = 0; i < size; i++)
            mol.setImplicitH(i, 1);
    }

    // A chain of carbons; bond i joins atom i and atom i + 1 with orders[i].
    static void makeChain(Molecule& mol, const std::vector<int>& orders)
    {
        for (size_t i = 0; i <= orders.size(); i++)
            mol.addAtom(ELEM_C);
        for (size_t i = 0; i < orders.size(); i++)
            mol.addBond(static_cast<int>(i), static_cast<int>(i) + 1, orders[i]);
    }

    // A ring of carbons; bond i joins atom i and atom (i + 1) % size with orders[i].
    static void makeRing(Molecule& mol, const std::vector<int>& orders)
    {
        const int size = static_cast<int>(orders.size());
        for (int i = 0; i < size; i++)
            mol.addAtom(ELEM_C);
        for (int i = 0; i < size; i++)
            mol.addBond(i, (i + 1) % size, orders[i]);
    }

    // Cyclopentadienide: atoms 0..4, bonds 0..4, the charge on atom 4.
    static void makeCyclopentadienide(Molecule& mol)
    {
        makeRing(mol, {BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_SINGLE});
        mol.setAtomCharge(4, -1);
    }

    static int addGroup(Molecule& mol, const std::vector<int>& atoms)
    {
        const int group_idx = mol.attachment_groups.addGroup();
        mol.attachment_groups.group(group_idx).setAtoms(atoms);
        return group_idx;
    }

    static std::vector<MoleculePiSystems::PiSystem> systemsOf(Molecule& mol)
    {
        return MoleculePiSystems(mol).systems();
    }

    static MoleculePiSystems::PiSystem onlySystemOf(Molecule& mol)
    {
        const std::vector<MoleculePiSystems::PiSystem> systems = systemsOf(mol);
        EXPECT_EQ(1u, systems.size());
        return systems.empty() ? MoleculePiSystems::PiSystem() : systems.front();
    }

    static std::vector<std::vector<int>> atomsOfSystems(Molecule& mol)
    {
        std::vector<std::vector<int>> atoms;
        for (const MoleculePiSystems::PiSystem& system : systemsOf(mol))
            atoms.push_back(system.atoms);
        return atoms;
    }

    // A chain of three atoms joined by double bonds, as a ketene or carbon dioxide; atoms 0, 1, 2.
    static void makeHeterocumulene(Molecule& mol, int first_element, int central_element, int last_element)
    {
        mol.addAtom(first_element);
        mol.addAtom(central_element);
        mol.addAtom(last_element);
        mol.addBond(0, 1, BOND_DOUBLE);
        mol.addBond(1, 2, BOND_DOUBLE);
    }

    static void place(Molecule& mol, int atom_idx, float x, float y)
    {
        mol.setAtomXyz(atom_idx, x, y, 0);
        mol.have_xyz = true;
    }
};

TEST_F(IndigoCorePiSystemsTest, saturatedCarbonHasNoLonePairAndNoEmptyOrbital)
{
    Molecule mol;
    mol.addAtom(ELEM_C);

    // 4 - 4 (H) = 0
    expectCounts(countsOf(mol, 0), 0, false, false);
}

TEST_F(IndigoCorePiSystemsTest, carbocationHasAnEmptyOrbital)
{
    Molecule mol;
    addCharged(mol, ELEM_C, 1);

    // 4 - 1 (charge) - 3 (H) = 0, three of four orbitals used
    expectCounts(countsOf(mol, 0), 0, false, true);
}

TEST_F(IndigoCorePiSystemsTest, carbanionHasALonePair)
{
    Molecule mol;
    addCharged(mol, ELEM_C, -1);

    // 4 + 1 (charge) - 3 (H) = 2
    expectCounts(countsOf(mol, 0), 2, true, false);
}

TEST_F(IndigoCorePiSystemsTest, radicalElectronIsNotALonePair)
{
    Molecule mol;
    mol.addAtom(ELEM_C);
    mol.setAtomRadical(0, RADICAL_DOUBLET);

    // 4 - 3 (H) - 1 (radical) = 0
    expectCounts(countsOf(mol, 0), 0, false, false);
}

TEST_F(IndigoCorePiSystemsTest, aminoNitrogenHasALonePair)
{
    Molecule mol;
    mol.addAtom(ELEM_N);

    // 5 - 3 (H) = 2
    expectCounts(countsOf(mol, 0), 2, true, false);
}

TEST_F(IndigoCorePiSystemsTest, ammoniumNitrogenHasNoLonePair)
{
    Molecule mol;
    addCharged(mol, ELEM_N, 1);

    // 5 - 1 (charge) - 4 (H) = 0
    expectCounts(countsOf(mol, 0), 0, false, false);
}

TEST_F(IndigoCorePiSystemsTest, etherOxygenHasTwoLonePairs)
{
    Molecule mol;
    const int oxygen = addMethylSubstituent(mol, ELEM_O, 0);
    const int carbon = mol.addAtom(ELEM_C);
    mol.addBond(oxygen, carbon, BOND_SINGLE);

    // 6 - 2 (bonds) = 4
    expectCounts(countsOf(mol, oxygen), 4, true, false);
}

TEST_F(IndigoCorePiSystemsTest, alkoxideOxygenHasThreeLonePairs)
{
    Molecule mol;
    const int oxygen = addMethylSubstituent(mol, ELEM_O, -1);

    // 6 + 1 (charge) - 1 (bond) = 6
    expectCounts(countsOf(mol, oxygen), 6, true, false);
}

TEST_F(IndigoCorePiSystemsTest, boraneHasAnEmptyOrbital)
{
    Molecule mol;
    mol.addAtom(ELEM_B);

    // 3 - 3 (H) = 0, three of four orbitals used
    expectCounts(countsOf(mol, 0), 0, false, true);
}

TEST_F(IndigoCorePiSystemsTest, borohydrideHasNoEmptyOrbital)
{
    Molecule mol;
    addCharged(mol, ELEM_B, -1);

    // 3 + 1 (charge) - 4 (H) = 0
    expectCounts(countsOf(mol, 0), 0, false, false);
}

TEST_F(IndigoCorePiSystemsTest, halogenSubstituentHasThreeLonePairs)
{
    Molecule chloromethane;
    const int chlorine = addMethylSubstituent(chloromethane, ELEM_Cl, 0);
    Molecule bromomethane;
    const int bromine = addMethylSubstituent(bromomethane, ELEM_Br, 0);

    // 7 - 1 (bond) = 6
    expectCounts(countsOf(chloromethane, chlorine), 6, true, false);
    expectCounts(countsOf(bromomethane, bromine), 6, true, false);
}

TEST_F(IndigoCorePiSystemsTest, fluorideHasFourLonePairs)
{
    Molecule mol;
    addCharged(mol, ELEM_F, -1);

    // 7 + 1 (charge) = 8
    expectCounts(countsOf(mol, 0), 8, true, false);
}

TEST_F(IndigoCorePiSystemsTest, dativeBondSpendsTheDonorPairAndTheAcceptorOrbital)
{
    // H3N -> BH3
    Molecule mol;
    const int nitrogen = mol.addAtom(ELEM_N);
    const int boron = mol.addAtom(ELEM_B);
    mol.addBond(nitrogen, boron, _BOND_COORDINATION);

    // N: 5 - 3 (H) - 2 (donated pair) = 0
    expectCounts(countsOf(mol, nitrogen), 0, false, false);
    // B: 3 - 3 (H) = 0, its free orbital taken by the accepted pair
    expectCounts(countsOf(mol, boron), 0, false, false);
}

TEST_F(IndigoCorePiSystemsTest, aromaticHeteroatomsAreCounted)
{
    // The degree of an aromatic nitrogen or sulfur with two bonds does not tell its hydrogens; the Kekule
    // structure of the ring does.
    Molecule pyridine;
    loadMolecule("c1ccncc1", pyridine);
    // N: 5 - 3 (Kekule bonds) = 2
    expectCounts(countsOf(pyridine, 3), 2, true, false);

    Molecule thiophene;
    loadMolecule("c1ccsc1", thiophene);
    // S: 6 - 2 = 4
    expectCounts(countsOf(thiophene, 3), 4, true, false);
}

TEST_F(IndigoCorePiSystemsTest, ringsWithAnExocyclicDoubleBondAreCounted)
{
    // Aromatic rings with an exocyclic C=O, as the generic aromaticity model writes 2-pyridone and caffeine, have a
    // Kekule structure, and every atom of the ring is counted from it.
    const int ring_size = 6;
    Molecule pyridone; // O=c1cccc[nH]1
    makeAromaticRing(pyridone, ring_size);
    const int carbonyl_carbon = 0;
    const int nitrogen = ring_size - 1;
    pyridone.resetAtom(nitrogen, ELEM_N);
    pyridone.setImplicitH(nitrogen, 1);
    pyridone.addBond(carbonyl_carbon, pyridone.addAtom(ELEM_O), BOND_DOUBLE);
    pyridone.setImplicitH(carbonyl_carbon, 0);

    // As in O=C1C=CC=CN1 - N: 5 - 3 = 2; every carbon of the ring: 4 - 4 = 0
    expectCounts(countsOf(pyridone, nitrogen), 2, true, false);
    for (int carbon = 0; carbon < nitrogen; carbon++)
        expectCounts(countsOf(pyridone, carbon), 0, false, false);

    // Caffeine, Cn1c(=O)c2c(ncn2C)n(C)c1=O: two fused rings, the atoms named by their positions in the purine.
    Molecule caffeine;
    const int nitrogen_1 = caffeine.addAtom(ELEM_N);
    const int carbon_2 = caffeine.addAtom(ELEM_C);
    const int nitrogen_3 = caffeine.addAtom(ELEM_N);
    const int carbon_4 = caffeine.addAtom(ELEM_C);
    const int carbon_5 = caffeine.addAtom(ELEM_C);
    const int carbon_6 = caffeine.addAtom(ELEM_C);
    const int nitrogen_7 = caffeine.addAtom(ELEM_N);
    const int carbon_8 = caffeine.addAtom(ELEM_C);
    const int nitrogen_9 = caffeine.addAtom(ELEM_N);
    caffeine.addBond(nitrogen_1, carbon_2, BOND_AROMATIC);
    caffeine.addBond(carbon_2, nitrogen_3, BOND_AROMATIC);
    caffeine.addBond(nitrogen_3, carbon_4, BOND_AROMATIC);
    caffeine.addBond(carbon_4, carbon_5, BOND_AROMATIC);
    caffeine.addBond(carbon_5, carbon_6, BOND_AROMATIC);
    caffeine.addBond(carbon_6, nitrogen_1, BOND_AROMATIC);
    caffeine.addBond(carbon_5, nitrogen_7, BOND_AROMATIC);
    caffeine.addBond(nitrogen_7, carbon_8, BOND_AROMATIC);
    caffeine.addBond(carbon_8, nitrogen_9, BOND_AROMATIC);
    caffeine.addBond(nitrogen_9, carbon_4, BOND_AROMATIC);
    for (int carbonyl : {carbon_2, carbon_6})
        caffeine.addBond(carbonyl, caffeine.addAtom(ELEM_O), BOND_DOUBLE);
    for (int methylated_nitrogen : {nitrogen_1, nitrogen_3, nitrogen_7})
        caffeine.addBond(methylated_nitrogen, caffeine.addAtom(ELEM_C), BOND_SINGLE);
    caffeine.setImplicitH(carbon_8, 1);

    // As in CN1C(=O)C2=C(N=CN2C)N(C)C1=O - each N: 5 - 3 = 2; every carbon of the rings: 4 - 4 = 0
    for (int ring_nitrogen : {nitrogen_1, nitrogen_3, nitrogen_7, nitrogen_9})
        expectCounts(countsOf(caffeine, ring_nitrogen), 2, true, false);
    for (int ring_carbon : {carbon_2, carbon_4, carbon_5, carbon_6, carbon_8})
        expectCounts(countsOf(caffeine, ring_carbon), 0, false, false);
}

TEST_F(IndigoCorePiSystemsTest, aromaticAtomCountsItsKekuleBonds)
{
    Molecule benzene;
    makeAromaticRing(benzene, 6);

    // 4 - 3 (Kekule bonds) - 1 (H) = 0
    expectCounts(countsOf(benzene, 0), 0, false, false);
}

TEST_F(IndigoCorePiSystemsTest, aromaticAtomOfARingWithoutKekuleStructureIsNotCounted)
{
    // The form a cyclopentadienyl takes once its charge has moved to the attachment group.
    Molecule mol;
    makeAromaticRing(mol, 5);

    EXPECT_FALSE(countsOf(mol, 0).remaining_electrons.has_value());
}

TEST_F(IndigoCorePiSystemsTest, substituentOfARingWithoutKekuleStructureIsCounted)
{
    Molecule mol;
    makeAromaticRing(mol, 5);
    const int chlorine = mol.addAtom(ELEM_Cl);
    mol.addBond(0, chlorine, BOND_SINGLE);
    mol.setImplicitH(0, 0);

    // 7 - 1 (bond) = 6
    expectCounts(countsOf(mol, chlorine), 6, true, false);
}

TEST_F(IndigoCorePiSystemsTest, transitionMetalHasNoEmptyOrbital)
{
    // ScCl3: three bonds on three valence electrons leave an orbital that a main-group atom
    // would count as empty.
    Molecule mol;
    const int scandium = mol.addAtom(ELEM_Sc);
    for (int i = 0; i < 3; i++)
        mol.addBond(scandium, mol.addAtom(ELEM_Cl), BOND_SINGLE);

    EXPECT_FALSE(countsOf(mol, scandium).empty_orbital);
}

TEST_F(IndigoCorePiSystemsTest, pseudoatomIsNotCounted)
{
    Molecule mol;
    const int pseudoatom = mol.addAtom(ELEM_PSEUDO);
    mol.setPseudoAtom(pseudoatom, "X");

    const Counts counts = countsOf(mol, pseudoatom);
    EXPECT_FALSE(counts.remaining_electrons.has_value());
    EXPECT_FALSE(counts.lone_pair);
    EXPECT_FALSE(counts.empty_orbital);
}

TEST_F(IndigoCorePiSystemsTest, cyclopentadienideIsOneSystemOfItsFiveAtoms)
{
    Molecule mol;
    makeCyclopentadienide(mol);

    const MoleculePiSystems::PiSystem system = onlySystemOf(mol);
    EXPECT_EQ(std::vector<int>({0, 1, 2, 3, 4}), system.atoms);
    EXPECT_EQ(std::vector<int>({0, 1, 2, 3, 4}), system.bonds);
    EXPECT_EQ(-1, system.charge);
    EXPECT_EQ(0, system.radical_atoms);
    EXPECT_FALSE(system.has_triple_bond);
    EXPECT_FALSE(system.delocalised);
    EXPECT_EQ(-1, system.attachment_group);
}

TEST_F(IndigoCorePiSystemsTest, groupHoldingTheWholeSystemIsReported)
{
    Molecule mol;
    makeCyclopentadienide(mol);
    addGroup(mol, {2});
    const int ring_group = addGroup(mol, {0, 1, 2, 3, 4});

    EXPECT_EQ(ring_group, onlySystemOf(mol).attachment_group);
}

TEST_F(IndigoCorePiSystemsTest, methylsOfPentamethylcyclopentadienideStayOutside)
{
    Molecule mol;
    makeCyclopentadienide(mol);
    for (int ring_atom = 0; ring_atom < 5; ring_atom++)
        mol.addBond(ring_atom, mol.addAtom(ELEM_C), BOND_SINGLE);

    EXPECT_EQ(std::vector<int>({0, 1, 2, 3, 4}), onlySystemOf(mol).atoms);
}

TEST_F(IndigoCorePiSystemsTest, kekuleBenzeneIsNotDelocalised)
{
    Molecule mol;
    makeRing(mol, {BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE});

    const MoleculePiSystems::PiSystem system = onlySystemOf(mol);
    EXPECT_EQ(std::vector<int>({0, 1, 2, 3, 4, 5}), system.atoms);
    EXPECT_FALSE(system.delocalised);
}

TEST_F(IndigoCorePiSystemsTest, aromaticBenzeneIsDelocalised)
{
    Molecule mol;
    makeAromaticRing(mol, 6);

    const MoleculePiSystems::PiSystem system = onlySystemOf(mol);
    EXPECT_EQ(std::vector<int>({0, 1, 2, 3, 4, 5}), system.atoms);
    EXPECT_TRUE(system.delocalised);
}

TEST_F(IndigoCorePiSystemsTest, aromaticRingWithASubstituentInTheSystemIsNotDelocalised)
{
    // Phenolate: the oxygen joins through its lone pairs by a single bond.
    Molecule mol;
    makeAromaticRing(mol, 6);
    const int oxygen = addCharged(mol, ELEM_O, -1);
    mol.addBond(0, oxygen, BOND_SINGLE);
    mol.setImplicitH(0, 0);

    const MoleculePiSystems::PiSystem system = onlySystemOf(mol);
    EXPECT_EQ(std::vector<int>({0, 1, 2, 3, 4, 5, 6}), system.atoms);
    EXPECT_FALSE(system.delocalised);
}

TEST_F(IndigoCorePiSystemsTest, delocalisedCyclopentadienylIsFoundThroughItsAromaticBonds)
{
    // The charge has moved to the attachment group; the ring has no Kekule structure.
    Molecule mol;
    makeAromaticRing(mol, 5);
    const int ring_group = addGroup(mol, {0, 1, 2, 3, 4});
    mol.attachment_groups.group(ring_group).setCharge(-1);

    const MoleculePiSystems::PiSystem system = onlySystemOf(mol);
    EXPECT_EQ(std::vector<int>({0, 1, 2, 3, 4}), system.atoms);
    EXPECT_TRUE(system.delocalised);
    EXPECT_EQ(0, system.charge);
    EXPECT_EQ(ring_group, system.attachment_group);
}

TEST_F(IndigoCorePiSystemsTest, allylAnionCarbanionJoinsThroughItsLonePair)
{
    Molecule mol;
    makeChain(mol, {BOND_DOUBLE, BOND_SINGLE});
    mol.setAtomCharge(2, -1);

    const MoleculePiSystems::PiSystem system = onlySystemOf(mol);
    EXPECT_EQ(std::vector<int>({0, 1, 2}), system.atoms);
    EXPECT_EQ(std::vector<int>({0, 1}), system.bonds);
    EXPECT_EQ(-1, system.charge);
}

TEST_F(IndigoCorePiSystemsTest, allylCationCarbocationJoinsThroughItsEmptyOrbital)
{
    Molecule mol;
    makeChain(mol, {BOND_DOUBLE, BOND_SINGLE});
    mol.setAtomCharge(2, 1);

    const MoleculePiSystems::PiSystem system = onlySystemOf(mol);
    EXPECT_EQ(std::vector<int>({0, 1, 2}), system.atoms);
    EXPECT_EQ(1, system.charge);
}

TEST_F(IndigoCorePiSystemsTest, allylRadicalCarbonJoinsThroughItsRadical)
{
    Molecule mol;
    makeChain(mol, {BOND_DOUBLE, BOND_SINGLE});
    mol.setAtomRadical(2, RADICAL_DOUBLET);

    const MoleculePiSystems::PiSystem system = onlySystemOf(mol);
    EXPECT_EQ(std::vector<int>({0, 1, 2}), system.atoms);
    EXPECT_EQ(1, system.radical_atoms);
    EXPECT_EQ(0, system.charge);
}

TEST_F(IndigoCorePiSystemsTest, propargylAnionHasATripleBond)
{
    Molecule mol;
    makeChain(mol, {BOND_TRIPLE, BOND_SINGLE});
    mol.setAtomCharge(2, -1);

    const MoleculePiSystems::PiSystem system = onlySystemOf(mol);
    EXPECT_EQ(std::vector<int>({0, 1, 2}), system.atoms);
    EXPECT_TRUE(system.has_triple_bond);
}

TEST_F(IndigoCorePiSystemsTest, enolateOxygenJoinsThroughItsLonePairs)
{
    Molecule mol;
    makeChain(mol, {BOND_DOUBLE});
    const int oxygen = addCharged(mol, ELEM_O, -1);
    mol.addBond(1, oxygen, BOND_SINGLE);

    EXPECT_EQ(std::vector<int>({0, 1, 2}), onlySystemOf(mol).atoms);
}

TEST_F(IndigoCorePiSystemsTest, carboxylateTakesBothOxygensButNotTheMethyl)
{
    // Atoms: 0 methyl, 1 carboxyl carbon, 2 carbonyl oxygen, 3 O-.
    Molecule mol;
    makeChain(mol, {BOND_SINGLE});
    const int carbonyl = mol.addAtom(ELEM_O);
    mol.addBond(1, carbonyl, BOND_DOUBLE);
    const int oxide = addCharged(mol, ELEM_O, -1);
    mol.addBond(1, oxide, BOND_SINGLE);

    const MoleculePiSystems::PiSystem system = onlySystemOf(mol);
    EXPECT_EQ(std::vector<int>({1, 2, 3}), system.atoms);
    EXPECT_EQ(std::vector<int>({1, 2}), system.bonds);
    EXPECT_EQ(-1, system.charge);
}

TEST_F(IndigoCorePiSystemsTest, tropyliumIsOneSystemOfSevenAtoms)
{
    Molecule mol;
    makeRing(mol, {BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_SINGLE});
    mol.setAtomCharge(6, 1);

    const MoleculePiSystems::PiSystem system = onlySystemOf(mol);
    EXPECT_EQ(std::vector<int>({0, 1, 2, 3, 4, 5, 6}), system.atoms);
    EXPECT_EQ(1, system.charge);
}

TEST_F(IndigoCorePiSystemsTest, cyclooctatetraenideIsOneSystemWithTwoCharges)
{
    Molecule mol;
    makeRing(mol, {BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_SINGLE, BOND_SINGLE});
    mol.setAtomCharge(6, -1);
    mol.setAtomCharge(7, -1);

    const MoleculePiSystems::PiSystem system = onlySystemOf(mol);
    EXPECT_EQ(std::vector<int>({0, 1, 2, 3, 4, 5, 6, 7}), system.atoms);
    EXPECT_EQ(-2, system.charge);
}

TEST_F(IndigoCorePiSystemsTest, chlorineOfChlorocyclopentadienideTakesTheSystemOutOfItsGroup)
{
    Molecule mol;
    makeCyclopentadienide(mol);
    addGroup(mol, {0, 1, 2, 3, 4});
    const int chlorine = mol.addAtom(ELEM_Cl);
    mol.addBond(0, chlorine, BOND_SINGLE);

    const MoleculePiSystems::PiSystem system = onlySystemOf(mol);
    EXPECT_EQ(std::vector<int>({0, 1, 2, 3, 4, 5}), system.atoms);
    EXPECT_EQ(-1, system.attachment_group);
}

TEST_F(IndigoCorePiSystemsTest, methoxyOxygenJoinsButItsMethylDoesNot)
{
    Molecule mol;
    makeCyclopentadienide(mol);
    const int oxygen = mol.addAtom(ELEM_O);
    mol.addBond(0, oxygen, BOND_SINGLE);
    mol.addBond(oxygen, mol.addAtom(ELEM_C), BOND_SINGLE);

    EXPECT_EQ(std::vector<int>({0, 1, 2, 3, 4, 5}), onlySystemOf(mol).atoms);
}

TEST_F(IndigoCorePiSystemsTest, lonePairTwoBondsAwayStaysOutside)
{
    // Allyl alcohol: the CH2 between the double bond and the OH brings nothing.
    Molecule mol;
    makeChain(mol, {BOND_DOUBLE, BOND_SINGLE});
    mol.addBond(2, mol.addAtom(ELEM_O), BOND_SINGLE);

    EXPECT_EQ(std::vector<int>({0, 1}), onlySystemOf(mol).atoms);
}

TEST_F(IndigoCorePiSystemsTest, saturatedCarbonSeparatesTwoSystemsOrderedByTheirLowestAtom)
{
    // Penta-1,4-diene.
    Molecule mol;
    makeChain(mol, {BOND_DOUBLE, BOND_SINGLE, BOND_SINGLE, BOND_DOUBLE});

    const std::vector<MoleculePiSystems::PiSystem> systems = systemsOf(mol);
    ASSERT_EQ(2u, systems.size());
    EXPECT_EQ(std::vector<int>({0, 1}), systems[0].atoms);
    EXPECT_EQ(std::vector<int>({3, 4}), systems[1].atoms);
}

TEST_F(IndigoCorePiSystemsTest, etherOxygenJoinsTwoDoubleBondsIntoOneSystem)
{
    // Divinyl ether: atoms 0=1-O(4)-2=3.
    Molecule mol;
    makeChain(mol, {BOND_DOUBLE});
    mol.addAtom(ELEM_C);
    mol.addAtom(ELEM_C);
    mol.addBond(2, 3, BOND_DOUBLE);
    const int oxygen = mol.addAtom(ELEM_O);
    mol.addBond(1, oxygen, BOND_SINGLE);
    mol.addBond(oxygen, 2, BOND_SINGLE);

    const MoleculePiSystems::PiSystem system = onlySystemOf(mol);
    EXPECT_EQ(std::vector<int>({0, 1, 2, 3, 4}), system.atoms);
    EXPECT_EQ(std::vector<int>({0, 1, 2, 3}), system.bonds);
}

TEST_F(IndigoCorePiSystemsTest, hydrogenBondDoesNotJoinAnAtomToASystem)
{
    // Formaldehyde and a water oxygen held by a hydrogen bond to the carbonyl oxygen.
    Molecule mol;
    makeChain(mol, {});
    const int carbonyl = mol.addAtom(ELEM_O);
    mol.addBond(0, carbonyl, BOND_DOUBLE);
    mol.addBond(carbonyl, mol.addAtom(ELEM_O), _BOND_HYDROGEN);

    EXPECT_EQ(std::vector<int>({0, 1}), onlySystemOf(mol).atoms);
}

TEST_F(IndigoCorePiSystemsTest, doubleBondToAPseudoatomMakesNoSystem)
{
    Molecule mol;
    makeChain(mol, {});
    const int pseudoatom = mol.addAtom(ELEM_PSEUDO);
    mol.setPseudoAtom(pseudoatom, "X");
    mol.addBond(0, pseudoatom, BOND_DOUBLE);

    EXPECT_TRUE(systemsOf(mol).empty());
}

TEST_F(IndigoCorePiSystemsTest, saturatedMoleculeHasNoSystems)
{
    Molecule mol;
    makeChain(mol, {BOND_SINGLE, BOND_SINGLE});
    mol.addBond(1, mol.addAtom(ELEM_O), BOND_SINGLE);

    EXPECT_TRUE(systemsOf(mol).empty());
}

TEST_F(IndigoCorePiSystemsTest, hydrogenBondDoesNotMergeTwoSystems)
{
    // Two formaldehydes, carbonyl oxygens 1 and 3 held by a hydrogen bond.
    Molecule mol;
    for (int i = 0; i < 2; i++)
    {
        const int carbon = mol.addAtom(ELEM_C);
        mol.addBond(carbon, mol.addAtom(ELEM_O), BOND_DOUBLE);
    }
    mol.addBond(1, 3, _BOND_HYDROGEN);

    const std::vector<MoleculePiSystems::PiSystem> systems = systemsOf(mol);
    ASSERT_EQ(2u, systems.size());
    EXPECT_EQ(std::vector<int>({0, 1}), systems[0].atoms);
    EXPECT_EQ(std::vector<int>({2, 3}), systems[1].atoms);
}

TEST_F(IndigoCorePiSystemsTest, dativeBondDoesNotJoinAnAtomToASystem)
{
    // A Kekule pyridine whose nitrogen, atom 3, donates to the palladium of PdCl2, atom 7.
    Molecule mol;
    loadMolecule("C1=CC=NC=C1.Cl[Pd]Cl", mol);
    mol.addBond(3, 7, _BOND_COORDINATION);

    EXPECT_EQ((std::vector<std::vector<int>>{{0, 1, 2, 3, 4, 5}}), atomsOfSystems(mol));
}

TEST_F(IndigoCorePiSystemsTest, zeroOrderBondDoesNotJoinAnAtomToASystem)
{
    // Ethylene and a chloride, whose lone pairs would join it, held by a zero-order bond.
    Molecule mol;
    loadMolecule("C=C.[Cl-]", mol);
    mol.addBond(1, 2, BOND_ZERO);

    EXPECT_EQ((std::vector<std::vector<int>>{{0, 1}}), atomsOfSystems(mol));
}

// An atom with two double bonds interrupts a pi system and belongs to the system on each of them.

TEST_F(IndigoCorePiSystemsTest, alleneIsTwoSystemsThatShareItsCentralCarbon)
{
    Molecule mol;
    makeChain(mol, {BOND_DOUBLE, BOND_DOUBLE});

    const std::vector<MoleculePiSystems::PiSystem> systems = systemsOf(mol);
    ASSERT_EQ(2u, systems.size());
    EXPECT_EQ((std::vector<int>{0, 1}), systems[0].atoms);
    EXPECT_EQ((std::vector<int>{0}), systems[0].bonds);
    EXPECT_EQ((std::vector<int>{1, 2}), systems[1].atoms);
    EXPECT_EQ((std::vector<int>{1}), systems[1].bonds);
}

TEST_F(IndigoCorePiSystemsTest, keteneAndCarbonDioxideAreSplitAtTheirCarbon)
{
    Molecule ketene;
    makeHeterocumulene(ketene, ELEM_C, ELEM_C, ELEM_O);
    EXPECT_EQ((std::vector<std::vector<int>>{{0, 1}, {1, 2}}), atomsOfSystems(ketene));

    Molecule carbon_dioxide;
    makeHeterocumulene(carbon_dioxide, ELEM_O, ELEM_C, ELEM_O);
    EXPECT_EQ((std::vector<std::vector<int>>{{0, 1}, {1, 2}}), atomsOfSystems(carbon_dioxide));
}

TEST_F(IndigoCorePiSystemsTest, everyDoubleBondOfACumuleneIsASystemOfItsTwoAtoms)
{
    // Butatriene: both inner carbons have two double bonds, and the bond between them joins no walk.
    Molecule mol;
    makeChain(mol, {BOND_DOUBLE, BOND_DOUBLE, BOND_DOUBLE});

    const std::vector<MoleculePiSystems::PiSystem> systems = systemsOf(mol);
    ASSERT_EQ(3u, systems.size());
    EXPECT_EQ((std::vector<int>{0, 1}), systems[0].atoms);
    EXPECT_EQ((std::vector<int>{1, 2}), systems[1].atoms);
    EXPECT_EQ((std::vector<int>{1}), systems[1].bonds);
    EXPECT_EQ((std::vector<int>{2, 3}), systems[2].atoms);
}

TEST_F(IndigoCorePiSystemsTest, neighboursOfAnAtomWithTwoDoubleBondsAreNotJoinedThroughIt)
{
    // Divinyl sulfone, C=C-S(=O)(=O)-C=C: atoms 0, 1 and 5, 6 are the vinyls, 2 the sulfur, 3 and 4 its oxygens.
    Molecule mol;
    for (int element : {ELEM_C, ELEM_C, ELEM_S, ELEM_O, ELEM_O, ELEM_C, ELEM_C})
        mol.addAtom(element);
    mol.addBond(0, 1, BOND_DOUBLE);
    mol.addBond(1, 2, BOND_SINGLE);
    mol.addBond(2, 3, BOND_DOUBLE);
    mol.addBond(2, 4, BOND_DOUBLE);
    mol.addBond(2, 5, BOND_SINGLE);
    mol.addBond(5, 6, BOND_DOUBLE);

    EXPECT_EQ((std::vector<std::vector<int>>{{0, 1}, {2, 3}, {2, 4}, {5, 6}}), atomsOfSystems(mol));
}

TEST_F(IndigoCorePiSystemsTest, lonePairNextToOnlyAnAtomWithTwoDoubleBondsStaysOutside)
{
    // Methanesulfonamide, C-S(=O)(=O)-N: the nitrogen has a lone pair, but its only neighbour with a
    // double bond is the sulfur.
    Molecule mol;
    for (int element : {ELEM_C, ELEM_S, ELEM_O, ELEM_O, ELEM_N})
        mol.addAtom(element);
    mol.addBond(0, 1, BOND_SINGLE);
    mol.addBond(1, 2, BOND_DOUBLE);
    mol.addBond(1, 3, BOND_DOUBLE);
    mol.addBond(1, 4, BOND_SINGLE);

    EXPECT_EQ((std::vector<std::vector<int>>{{1, 2}, {1, 3}}), atomsOfSystems(mol));
}

TEST_F(IndigoCorePiSystemsTest, lonePairJoinsTheSystemOfItsOwnNeighbourOnly)
{
    // Allenol, CH2=C=CH-OH: the oxygen joins through atom 2, which has one double bond.
    Molecule mol;
    makeChain(mol, {BOND_DOUBLE, BOND_DOUBLE});
    const int oxygen = mol.addAtom(ELEM_O);
    mol.addBond(2, oxygen, BOND_SINGLE);

    EXPECT_EQ((std::vector<std::vector<int>>{{0, 1}, {1, 2, oxygen}}), atomsOfSystems(mol));
}

TEST_F(IndigoCorePiSystemsTest, atomWithThreeDoubleBondsIsInASystemOnEachOfThem)
{
    // Sulfur trioxide.
    Molecule mol;
    mol.addAtom(ELEM_S);
    for (int i = 1; i <= 3; i++)
    {
        mol.addAtom(ELEM_O);
        mol.addBond(0, i, BOND_DOUBLE);
    }

    EXPECT_EQ((std::vector<std::vector<int>>{{0, 1}, {0, 2}, {0, 3}}), atomsOfSystems(mol));
}

TEST_F(IndigoCorePiSystemsTest, sharedAtomThatClosesARingIsInItsSystemOnce)
{
    // A three-membered ring C=C=C whose outer carbons are joined by a single bond: both double bonds of
    // the middle carbon lead into the same system.
    Molecule mol;
    makeChain(mol, {BOND_DOUBLE, BOND_DOUBLE});
    mol.addBond(0, 2, BOND_SINGLE);

    const MoleculePiSystems::PiSystem system = onlySystemOf(mol);
    EXPECT_EQ((std::vector<int>{0, 1, 2}), system.atoms);
    EXPECT_EQ((std::vector<int>{0, 1, 2}), system.bonds);
    EXPECT_TRUE(system.foreign_atoms.empty());
}

// The charge and the radical of a shared atom are counted in one of its systems: the one whose
// first other atom comes first on the canvas.

TEST_F(IndigoCorePiSystemsTest, chargeOfASharedAtomIsCountedInTheUpperSystem)
{
    // Diazomethane, C=[N+]=[N-]: the carbon above the nitrogens and to their right; the height decides first.
    Molecule mol;
    makeHeterocumulene(mol, ELEM_C, ELEM_N, ELEM_N);
    mol.setAtomCharge(1, 1);
    mol.setAtomCharge(2, -1);
    place(mol, 0, 2, 2);
    place(mol, 1, 1, 1);
    place(mol, 2, 0, 0);

    const std::vector<MoleculePiSystems::PiSystem> systems = systemsOf(mol);
    ASSERT_EQ(2u, systems.size());
    EXPECT_EQ(1, systems[0].charge);
    EXPECT_TRUE(systems[0].foreign_atoms.empty());
    EXPECT_EQ(-1, systems[1].charge);
    EXPECT_EQ((std::vector<int>{1}), systems[1].foreign_atoms);
}

TEST_F(IndigoCorePiSystemsTest, chargeOfASharedAtomFollowsTheCanvasNotTheAtomOrder)
{
    // The same diazomethane upside down: the terminal nitrogen is on top now.
    Molecule mol;
    makeHeterocumulene(mol, ELEM_C, ELEM_N, ELEM_N);
    mol.setAtomCharge(1, 1);
    mol.setAtomCharge(2, -1);
    place(mol, 0, 0, 0);
    place(mol, 1, 0, 1);
    place(mol, 2, 0, 2);

    const std::vector<MoleculePiSystems::PiSystem> systems = systemsOf(mol);
    ASSERT_EQ(2u, systems.size());
    EXPECT_EQ(0, systems[0].charge);
    EXPECT_EQ((std::vector<int>{1}), systems[0].foreign_atoms);
    EXPECT_EQ(0, systems[1].charge);
    EXPECT_TRUE(systems[1].foreign_atoms.empty());
}

TEST_F(IndigoCorePiSystemsTest, atTheSameHeightTheLeftSystemCountsTheSharedAtom)
{
    Molecule mol;
    makeHeterocumulene(mol, ELEM_C, ELEM_N, ELEM_N);
    mol.setAtomCharge(1, 1);
    mol.setAtomCharge(2, -1);
    place(mol, 0, 2, 0);
    place(mol, 1, 1, 0);
    place(mol, 2, 0, 0);

    const std::vector<MoleculePiSystems::PiSystem> systems = systemsOf(mol);
    ASSERT_EQ(2u, systems.size());
    EXPECT_EQ((std::vector<int>{1}), systems[0].foreign_atoms);
    EXPECT_TRUE(systems[1].foreign_atoms.empty());
}

TEST_F(IndigoCorePiSystemsTest, sharedAtomItselfDoesNotDecideWhichSystemCountsIt)
{
    // The shared nitrogen on top, the terminal nitrogen below it on the right, the carbon on the left:
    // the systems are compared by the carbon and the terminal nitrogen.
    Molecule mol;
    makeHeterocumulene(mol, ELEM_N, ELEM_N, ELEM_C);
    mol.setAtomCharge(0, -1);
    mol.setAtomCharge(1, 1);
    place(mol, 0, 2, 0);
    place(mol, 1, 1, 1);
    place(mol, 2, 0, 0);

    const std::vector<MoleculePiSystems::PiSystem> systems = systemsOf(mol);
    ASSERT_EQ(2u, systems.size());
    EXPECT_EQ((std::vector<int>{1}), systems[0].foreign_atoms);
    EXPECT_EQ(-1, systems[0].charge);
    EXPECT_EQ(1, systems[1].charge);
}

TEST_F(IndigoCorePiSystemsTest, withoutCoordinatesTheSystemWithTheLowerAtomCountsTheSharedAtom)
{
    Molecule mol;
    makeHeterocumulene(mol, ELEM_C, ELEM_N, ELEM_N);
    mol.setAtomCharge(1, 1);
    mol.setAtomCharge(2, -1);

    const std::vector<MoleculePiSystems::PiSystem> systems = systemsOf(mol);
    ASSERT_EQ(2u, systems.size());
    EXPECT_EQ(1, systems[0].charge);
    EXPECT_EQ((std::vector<int>{1}), systems[1].foreign_atoms);
}

TEST_F(IndigoCorePiSystemsTest, radicalOfASharedAtomIsCountedOnce)
{
    // The methanesulfonyl radical, CH3-S(=O)(=O)*: the sulfur, atom 1, shares its radical between the systems of
    // its two S=O bonds, and without coordinates the one with the lower atoms counts it.
    Molecule mol;
    for (int element : {ELEM_C, ELEM_S, ELEM_O, ELEM_O})
        mol.addAtom(element);
    mol.addBond(0, 1, BOND_SINGLE);
    mol.addBond(1, 2, BOND_DOUBLE);
    mol.addBond(1, 3, BOND_DOUBLE);
    mol.setAtomRadical(1, RADICAL_DOUBLET);

    const std::vector<MoleculePiSystems::PiSystem> systems = systemsOf(mol);
    ASSERT_EQ(2u, systems.size());
    EXPECT_EQ(1, systems[0].radical_atoms);
    EXPECT_TRUE(systems[0].foreign_atoms.empty());
    EXPECT_EQ(0, systems[1].radical_atoms);
    EXPECT_EQ(std::vector<int>({1}), systems[1].foreign_atoms);
}

TEST_F(IndigoCorePiSystemsTest, secondAtomOnTheCanvasDecidesWhenTheFirstIsShared)
{
    // Allenol, CH2=C=CH-OH, with the shared atom 1 on top and the oxygen above atom 0. The topmost atom of both
    // systems is the shared one, so the next one decides: the oxygen of {1, 2, 3} is above atom 0 of {0, 1}.
    Molecule mol;
    makeChain(mol, {BOND_DOUBLE, BOND_DOUBLE});
    const int oxygen = mol.addAtom(ELEM_O);
    mol.addBond(2, oxygen, BOND_SINGLE);
    place(mol, 0, 0, 0);
    place(mol, 1, 1, 2);
    place(mol, 2, 2, 0);
    place(mol, oxygen, 3, 1);

    const std::vector<MoleculePiSystems::PiSystem> systems = systemsOf(mol);
    ASSERT_EQ(2u, systems.size());
    EXPECT_EQ(std::vector<int>({0, 1}), systems[0].atoms);
    EXPECT_EQ(std::vector<int>({1}), systems[0].foreign_atoms);
    EXPECT_EQ(std::vector<int>({1, 2, oxygen}), systems[1].atoms);
    EXPECT_TRUE(systems[1].foreign_atoms.empty());
}

TEST_F(IndigoCorePiSystemsTest, systemWithoutBondsIsNotDelocalised)
{
    // Osmiamate, N#[Os](=O)(=O)[O-]: the triple bond into the osmium, an atom with two double bonds, is in no
    // system, so the nitrogen is a system of its own without bonds.
    Molecule mol;
    loadMolecule("N#[Os](=O)(=O)[O-]", mol);

    const std::vector<MoleculePiSystems::PiSystem> systems = systemsOf(mol);
    ASSERT_FALSE(systems.empty());
    ASSERT_TRUE(systems[0].bonds.empty());
    EXPECT_FALSE(systems[0].delocalised);
}
