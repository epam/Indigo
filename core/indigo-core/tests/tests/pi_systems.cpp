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

// Electron counts that decide pi-system membership. Every expected value is counted by hand
// from the element's valence electrons, the charge, the bonds with their hydrogens, the
// radical and the dative bonds.

#include <gtest/gtest.h>

#include <optional>

#include <molecule/elements.h>
#include <molecule/molecule.h>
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
