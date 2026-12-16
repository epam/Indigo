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

// Delocalisation of pi systems onto their attachment groups. Expected charges, radicals and
// hydrogen counts are those of the structure as the test builds it.

#include <gtest/gtest.h>

#include <string>
#include <vector>

#include <molecule/elements.h>
#include <molecule/molecule.h>
#include <molecule/molecule_attachment_groups.h>
#include <molecule/molecule_delocalizer.h>

#include "common.h"
#include "pi_structures.h"

using namespace indigo;
using namespace pi_structures;

class IndigoCoreDelocalizerTest : public IndigoCoreTest
{
protected:
    static int delocalize(Molecule& mol, const std::vector<int>& selected_atoms = {})
    {
        Array<int> selection;
        for (int atom_idx : selected_atoms)
            selection.push(atom_idx);
        return MoleculeDelocalizer::delocalize(mol, selection);
    }

    static std::string errorOf(Molecule& mol, const std::vector<int>& selected_atoms = {})
    {
        try
        {
            delocalize(mol, selected_atoms);
        }
        catch (const Exception& error)
        {
            return error.message();
        }
        return "";
    }

    static void expectBondOrders(Molecule& mol, const std::vector<int>& bonds, int order)
    {
        for (int bond_idx : bonds)
            EXPECT_EQ(order, mol.getBondOrder(bond_idx)) << "bond " << bond_idx;
    }

    static void expectAtomsWithout(Molecule& mol, const std::vector<int>& atoms)
    {
        for (int atom_idx : atoms)
        {
            EXPECT_EQ(0, mol.getAtomCharge(atom_idx)) << "atom " << atom_idx;
            EXPECT_EQ(0, mol.getAtomRadical(atom_idx)) << "atom " << atom_idx;
        }
    }

    static void expectImplicitH(Molecule& mol, const std::vector<int>& implicit_h)
    {
        for (size_t atom_idx = 0; atom_idx < implicit_h.size(); atom_idx++)
            EXPECT_EQ(implicit_h[atom_idx], mol.getImplicitH(static_cast<int>(atom_idx))) << "atom " << atom_idx;
    }

    static const AttachmentGroup& groupOf(Molecule& mol, int group_idx)
    {
        return mol.attachment_groups.group(group_idx);
    }

    // Diazomethane, C=[N+]=[N-]: atoms 0, 1, 2 and bonds 0, 1 on a vertical line, the carbon at carbon_y and the
    // terminal nitrogen at terminal_nitrogen_y. The nitrogen in the middle is shared by the pi systems C=N and N=N.
    static void addDiazomethane(Molecule& mol, float carbon_y, float terminal_nitrogen_y)
    {
        const int carbon = addHeterocumulene(mol, ELEM_C, ELEM_N, ELEM_N);
        const int nitrogen = carbon + 1;
        const int terminal_nitrogen = carbon + 2;
        mol.setAtomCharge(nitrogen, 1);
        mol.setAtomCharge(terminal_nitrogen, -1);
        place(mol, carbon, 0, carbon_y);
        place(mol, nitrogen, 0, (carbon_y + terminal_nitrogen_y) / 2);
        place(mol, terminal_nitrogen, 0, terminal_nitrogen_y);
    }
};

TEST_F(IndigoCoreDelocalizerTest, cyclopentadienideMovesItsChargeOntoTheGroup)
{
    Molecule mol;
    addCyclopentadienide(mol);
    const int group = addGroup(mol, {0, 1, 2, 3, 4});

    EXPECT_EQ(1, delocalize(mol));
    expectBondOrders(mol, {0, 1, 2, 3, 4}, BOND_AROMATIC);
    expectAtomsWithout(mol, {0, 1, 2, 3, 4});
    expectImplicitH(mol, {1, 1, 1, 1, 1});
    EXPECT_EQ(-1, groupOf(mol, group).charge());
    EXPECT_EQ(0, groupOf(mol, group).radical());
}

TEST_F(IndigoCoreDelocalizerTest, chargeIsAddedToTheChargeTheGroupHas)
{
    Molecule mol;
    addCyclopentadienide(mol);
    const int group = addGroup(mol, {0, 1, 2, 3, 4});
    mol.attachment_groups.group(group).setCharge(1);

    delocalize(mol);
    EXPECT_EQ(0, groupOf(mol, group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, cyclooctatetraenideGivesTheGroupBothCharges)
{
    Molecule mol;
    addRing(mol, {BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_SINGLE, BOND_SINGLE});
    mol.setAtomCharge(6, -1);
    mol.setAtomCharge(7, -1);
    const int group = addGroup(mol, {0, 1, 2, 3, 4, 5, 6, 7});

    EXPECT_EQ(1, delocalize(mol));
    expectBondOrders(mol, {0, 1, 2, 3, 4, 5, 6, 7}, BOND_AROMATIC);
    expectAtomsWithout(mol, {0, 1, 2, 3, 4, 5, 6, 7});
    expectImplicitH(mol, {1, 1, 1, 1, 1, 1, 1, 1});
    EXPECT_EQ(-2, groupOf(mol, group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, propargylAnionTripleBondBecomesAromatic)
{
    Molecule mol;
    addChain(mol, {BOND_TRIPLE, BOND_SINGLE});
    mol.setAtomCharge(2, -1);
    const int group = addGroup(mol, {0, 1, 2});

    EXPECT_EQ(1, delocalize(mol));
    expectBondOrders(mol, {0, 1}, BOND_AROMATIC);
    expectAtomsWithout(mol, {0, 1, 2});
    expectImplicitH(mol, {1, 0, 2});
    EXPECT_EQ(-1, groupOf(mol, group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, allylAnionAndCationMoveTheirCharges)
{
    for (int charge : {-1, 1})
    {
        Molecule mol;
        addChain(mol, {BOND_DOUBLE, BOND_SINGLE});
        mol.setAtomCharge(2, charge);
        const int group = addGroup(mol, {0, 1, 2});

        EXPECT_EQ(1, delocalize(mol)) << "charge " << charge;
        expectBondOrders(mol, {0, 1}, BOND_AROMATIC);
        expectAtomsWithout(mol, {0, 1, 2});
        expectImplicitH(mol, {2, 1, 2});
        EXPECT_EQ(charge, groupOf(mol, group).charge());
    }
}

TEST_F(IndigoCoreDelocalizerTest, allylRadicalMovesItsRadicalOntoTheGroup)
{
    Molecule mol;
    addChain(mol, {BOND_DOUBLE, BOND_SINGLE});
    mol.setAtomRadical(2, RADICAL_DOUBLET);
    const int group = addGroup(mol, {0, 1, 2});

    EXPECT_EQ(1, delocalize(mol));
    expectAtomsWithout(mol, {0, 1, 2});
    expectImplicitH(mol, {2, 1, 2});
    EXPECT_EQ(RADICAL_DOUBLET, groupOf(mol, group).radical());
    EXPECT_EQ(0, groupOf(mol, group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, diradicalKeepsItsTypeOnTheGroup)
{
    // Vinylcarbene: the triplet carbon has one hydrogen.
    Molecule mol;
    addChain(mol, {BOND_DOUBLE, BOND_SINGLE});
    mol.setAtomRadical(2, RADICAL_TRIPLET);
    const int group = addGroup(mol, {0, 1, 2});

    EXPECT_EQ(1, delocalize(mol));
    expectAtomsWithout(mol, {0, 1, 2});
    expectImplicitH(mol, {2, 1, 1});
    EXPECT_EQ(RADICAL_TRIPLET, groupOf(mol, group).radical());
}

TEST_F(IndigoCoreDelocalizerTest, enolateOxygenGivesItsChargeToTheGroup)
{
    Molecule mol;
    addChain(mol, {BOND_DOUBLE});
    const int oxygen = addCharged(mol, ELEM_O, -1);
    mol.addBond(1, oxygen, BOND_SINGLE);
    const int group = addGroup(mol, {0, 1, oxygen});

    EXPECT_EQ(1, delocalize(mol));
    expectBondOrders(mol, {0, 1}, BOND_AROMATIC);
    expectAtomsWithout(mol, {0, 1, oxygen});
    expectImplicitH(mol, {2, 1, 0});
    EXPECT_EQ(-1, groupOf(mol, group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, carboxylateKeepsTheBondToItsMethyl)
{
    // Atoms: 0 methyl, 1 carboxyl carbon, 2 carbonyl oxygen, 3 O-; bonds: 0 C-C, 1 C=O, 2 C-O-.
    Molecule mol;
    addChain(mol, {BOND_SINGLE});
    mol.addBond(1, mol.addAtom(ELEM_O), BOND_DOUBLE);
    mol.addBond(1, addCharged(mol, ELEM_O, -1), BOND_SINGLE);
    const int group = addGroup(mol, {1, 2, 3});

    EXPECT_EQ(1, delocalize(mol));
    expectBondOrders(mol, {0}, BOND_SINGLE);
    expectBondOrders(mol, {1, 2}, BOND_AROMATIC);
    expectAtomsWithout(mol, {1, 2, 3});
    expectImplicitH(mol, {3, 0, 0, 0});
    EXPECT_EQ(-1, groupOf(mol, group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, neutralSystemOnlyGetsAromaticBonds)
{
    Molecule mol;
    addRing(mol, {BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE});
    const int group = addGroup(mol, {0, 1, 2, 3, 4, 5});

    EXPECT_EQ(1, delocalize(mol));
    expectBondOrders(mol, {0, 1, 2, 3, 4, 5}, BOND_AROMATIC);
    expectImplicitH(mol, {1, 1, 1, 1, 1, 1});
    EXPECT_EQ(0, groupOf(mol, group).charge());
    EXPECT_EQ(0, groupOf(mol, group).radical());
}

TEST_F(IndigoCoreDelocalizerTest, delocalisingTwiceChangesNothingMore)
{
    Molecule mol;
    addCyclopentadienide(mol);
    const int group = addGroup(mol, {0, 1, 2, 3, 4});
    delocalize(mol);

    EXPECT_EQ(1, delocalize(mol));
    expectBondOrders(mol, {0, 1, 2, 3, 4}, BOND_AROMATIC);
    expectImplicitH(mol, {1, 1, 1, 1, 1});
    EXPECT_EQ(-1, groupOf(mol, group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, aromaticAtomGetsTheHydrogensOfItsKekuleStructure)
{
    // Cyclopentadienide drawn with aromatic bonds: the degree of the charged carbon does not tell its hydrogens.
    Molecule mol;
    const int carbanion = addAromaticRing(mol, 5) + 4;
    mol.setAtomCharge(carbanion, -1);
    ASSERT_EQ(-1, mol.getImplicitH_NoThrow(carbanion, -1));
    const int group = addGroup(mol, {0, 1, 2, 3, 4});

    EXPECT_EQ(1, delocalize(mol));
    expectAtomsWithout(mol, {0, 1, 2, 3, 4});
    expectImplicitH(mol, {1, 1, 1, 1, 1});
    EXPECT_EQ(-1, groupOf(mol, group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, systemWithAnAtomOfInvalidValenceIsLeftUnchanged)
{
    // Ethylene whose first carbon has three more carbons: five bonds leave its hydrogens unknown.
    Molecule mol;
    const int carbon = addChain(mol, {BOND_DOUBLE});
    for (int i = 0; i < 3; i++)
        mol.addBond(carbon, mol.addAtom(ELEM_C), BOND_SINGLE);
    addGroup(mol, {carbon, carbon + 1});

    EXPECT_EQ(0, delocalize(mol));
    expectBondOrders(mol, {0}, BOND_DOUBLE);
}

TEST_F(IndigoCoreDelocalizerTest, systemBeyondItsGroupIsLeftUnchanged)
{
    // Chlorocyclopentadienide: the chlorine joins the pi system but not the group.
    Molecule mol;
    addCyclopentadienide(mol);
    const int group = addGroup(mol, {0, 1, 2, 3, 4});
    mol.addBond(0, mol.addAtom(ELEM_Cl), BOND_SINGLE);

    EXPECT_EQ(0, delocalize(mol));
    expectBondOrders(mol, {0, 2}, BOND_DOUBLE);
    EXPECT_EQ(-1, mol.getAtomCharge(4));
    EXPECT_EQ(0, groupOf(mol, group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, systemWithoutGroupIsLeftUnchanged)
{
    Molecule mol;
    addCyclopentadienide(mol);

    EXPECT_EQ(0, delocalize(mol));
    expectBondOrders(mol, {0, 2}, BOND_DOUBLE);
    EXPECT_EQ(-1, mol.getAtomCharge(4));
}

TEST_F(IndigoCoreDelocalizerTest, groupThatHasARadicalIsLeftUnchanged)
{
    Molecule mol;
    addCyclopentadienide(mol);
    const int group = addGroup(mol, {0, 1, 2, 3, 4});
    mol.attachment_groups.group(group).setRadical(RADICAL_DOUBLET);

    EXPECT_EQ(0, delocalize(mol));
    expectBondOrders(mol, {0, 2}, BOND_DOUBLE);
    EXPECT_EQ(-1, mol.getAtomCharge(4));
    EXPECT_EQ(0, groupOf(mol, group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, groupHoldingTwoSystemsIsLeftUnchanged)
{
    // Two ethylenes, atoms 0=1 and 2=3, in one group.
    Molecule mol;
    addChain(mol, {BOND_DOUBLE});
    addChain(mol, {BOND_DOUBLE});
    addGroup(mol, {0, 1, 2, 3});

    EXPECT_EQ(0, delocalize(mol));
    expectBondOrders(mol, {0, 1}, BOND_DOUBLE);
}

TEST_F(IndigoCoreDelocalizerTest, twoRadicalAtomsRaiseTheErrorAndChangeNothing)
{
    // Atoms 0 and 3 are radicals next to the double bond 1=2.
    Molecule mol;
    addChain(mol, {BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE});
    mol.setAtomRadical(0, RADICAL_DOUBLET);
    mol.setAtomRadical(3, RADICAL_DOUBLET);
    const int group = addGroup(mol, {0, 1, 2, 3});

    EXPECT_EQ("molecule delocalizer: Electron localisation is not possible for this structure.", errorOf(mol));
    expectBondOrders(mol, {1}, BOND_DOUBLE);
    EXPECT_EQ(RADICAL_DOUBLET, mol.getAtomRadical(0));
    EXPECT_EQ(RADICAL_DOUBLET, mol.getAtomRadical(3));
    EXPECT_EQ(0, groupOf(mol, group).radical());
}

TEST_F(IndigoCoreDelocalizerTest, errorLeavesTheOtherSystemsUnchanged)
{
    // Cyclopentadienide, atoms 0..4, before the system with two radical atoms, atoms 5..8.
    Molecule mol;
    addCyclopentadienide(mol);
    const int ring_group = addGroup(mol, {0, 1, 2, 3, 4});
    addChain(mol, {BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE});
    mol.setAtomRadical(5, RADICAL_DOUBLET);
    mol.setAtomRadical(8, RADICAL_DOUBLET);
    addGroup(mol, {5, 6, 7, 8});

    EXPECT_FALSE(errorOf(mol).empty());
    expectBondOrders(mol, {0, 2}, BOND_DOUBLE);
    EXPECT_EQ(-1, mol.getAtomCharge(4));
    EXPECT_EQ(0, groupOf(mol, ring_group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, selectionLimitsTheOperationToTheSystemsItHolds)
{
    // Two cyclopentadienides, atoms 0..4 and 5..9, each in its own group.
    Molecule mol;
    addCyclopentadienide(mol);
    const int first_group = addGroup(mol, {0, 1, 2, 3, 4});
    addCyclopentadienide(mol);
    const int second_group = addGroup(mol, {5, 6, 7, 8, 9});

    EXPECT_EQ(1, delocalize(mol, {5, 6, 7, 8, 9}));
    expectBondOrders(mol, {0, 2}, BOND_DOUBLE);
    EXPECT_EQ(0, groupOf(mol, first_group).charge());
    expectBondOrders(mol, {5, 6, 7, 8, 9}, BOND_AROMATIC);
    EXPECT_EQ(-1, groupOf(mol, second_group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, partlySelectedSystemIsLeftUnchanged)
{
    Molecule mol;
    addCyclopentadienide(mol);
    const int group = addGroup(mol, {0, 1, 2, 3, 4});

    EXPECT_EQ(0, delocalize(mol, {0, 1, 2, 3}));
    expectBondOrders(mol, {0, 2}, BOND_DOUBLE);
    EXPECT_EQ(0, groupOf(mol, group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, selectedAtomThatDoesNotExistIsRejected)
{
    Molecule mol;
    addCyclopentadienide(mol);
    addGroup(mol, {0, 1, 2, 3, 4});

    EXPECT_EQ("molecule delocalizer: selected atom 42 does not exist", errorOf(mol, {0, 42}));
    expectBondOrders(mol, {0, 2}, BOND_DOUBLE);
}

// A pi system that shares an atom with another: an atom with two double bonds is in the system on each of them.

TEST_F(IndigoCoreDelocalizerTest, alleneBoundThroughOneDoubleBondIsDelocalisedOnThatBond)
{
    Molecule mol;
    addChain(mol, {BOND_DOUBLE, BOND_DOUBLE});
    addGroup(mol, {0, 1});

    EXPECT_EQ(1, delocalize(mol));
    EXPECT_EQ(BOND_AROMATIC, mol.getBondOrder(0));
    EXPECT_EQ(BOND_DOUBLE, mol.getBondOrder(1));
    expectImplicitH(mol, {2, 0, 2});
}

TEST_F(IndigoCoreDelocalizerTest, alleneWhollyInOneGroupIsLeftUnchanged)
{
    // One group holds one pi system, and here it would hold two.
    Molecule mol;
    addChain(mol, {BOND_DOUBLE, BOND_DOUBLE});
    addGroup(mol, {0, 1, 2});

    EXPECT_EQ(0, delocalize(mol));
    expectBondOrders(mol, {0, 1}, BOND_DOUBLE);
}

TEST_F(IndigoCoreDelocalizerTest, carbonDioxideBoundThroughOneDoubleBond)
{
    Molecule mol;
    const int first_oxygen = addHeterocumulene(mol, ELEM_O, ELEM_C, ELEM_O);
    addGroup(mol, {first_oxygen, first_oxygen + 1});

    EXPECT_EQ(1, delocalize(mol));
    EXPECT_EQ(BOND_AROMATIC, mol.getBondOrder(0));
    EXPECT_EQ(BOND_DOUBLE, mol.getBondOrder(1));
}

TEST_F(IndigoCoreDelocalizerTest, chargeOfASharedAtomGoesToTheGroupOfTheSystemThatCountsIt)
{
    // The carbon on top: the system C=N counts the charge of the shared nitrogen.
    Molecule mol;
    addDiazomethane(mol, 2, 0);
    const int group = addGroup(mol, {0, 1});

    EXPECT_EQ(1, delocalize(mol));
    EXPECT_EQ(1, groupOf(mol, group).charge());
    EXPECT_EQ(0, mol.getAtomCharge(1));
    EXPECT_EQ(-1, mol.getAtomCharge(2));
    EXPECT_EQ(BOND_AROMATIC, mol.getBondOrder(0));
    EXPECT_EQ(BOND_DOUBLE, mol.getBondOrder(1));
}

TEST_F(IndigoCoreDelocalizerTest, chargeOfASharedAtomStaysWhenTheOtherSystemCountsIt)
{
    // The terminal nitrogen on top: the system N=N counts the charge of the shared nitrogen.
    Molecule mol;
    addDiazomethane(mol, 0, 2);
    const int group = addGroup(mol, {0, 1});

    EXPECT_EQ(1, delocalize(mol));
    EXPECT_EQ(0, groupOf(mol, group).charge());
    EXPECT_EQ(1, mol.getAtomCharge(1));
    EXPECT_EQ(BOND_AROMATIC, mol.getBondOrder(0));
    expectImplicitH(mol, {2, 0, 0});
}

TEST_F(IndigoCoreDelocalizerTest, radicalOfASharedAtomStaysWhenTheOtherSystemCountsIt)
{
    // C=P=C with a radical on the phosphorus; without coordinates the system of atoms 0 and 1 counts it, so
    // for the system of atoms 1 and 2 it is the other system's.
    Molecule mol;
    addHeterocumulene(mol, ELEM_C, ELEM_P, ELEM_C);
    mol.setAtomRadical(1, RADICAL_DOUBLET);
    const int group = addGroup(mol, {1, 2});

    EXPECT_EQ(1, delocalize(mol));
    EXPECT_EQ(0, groupOf(mol, group).radical());
    EXPECT_EQ(RADICAL_DOUBLET, mol.getAtomRadical(1));
    EXPECT_EQ(BOND_AROMATIC, mol.getBondOrder(1));
}

TEST_F(IndigoCoreDelocalizerTest, bothSystemsOfASharedAtomMoveItsChargeOnce)
{
    // The carbon on top: the system C=N counts the charge of the shared nitrogen.
    Molecule mol;
    addDiazomethane(mol, 2, 0);
    const int carbon_group = addGroup(mol, {0, 1});
    const int nitrogen_group = addGroup(mol, {1, 2});

    EXPECT_EQ(2, delocalize(mol));
    EXPECT_EQ(1, groupOf(mol, carbon_group).charge());
    EXPECT_EQ(-1, groupOf(mol, nitrogen_group).charge());
    EXPECT_EQ(0, mol.getAtomCharge(1));
}

TEST_F(IndigoCoreDelocalizerTest, bothSystemsOfASharedAtomMoveItsRadicalOnce)
{
    // C=P=C with a radical on the phosphorus, which the system of atoms 0 and 1 counts.
    Molecule mol;
    addHeterocumulene(mol, ELEM_C, ELEM_P, ELEM_C);
    mol.setAtomRadical(1, RADICAL_DOUBLET);
    const int first_group = addGroup(mol, {0, 1});
    const int second_group = addGroup(mol, {1, 2});

    EXPECT_EQ(2, delocalize(mol));
    EXPECT_EQ(RADICAL_DOUBLET, groupOf(mol, first_group).radical());
    EXPECT_EQ(0, groupOf(mol, second_group).radical());
    EXPECT_EQ(0, mol.getAtomRadical(1));
}

TEST_F(IndigoCoreDelocalizerTest, secondSystemOfASharedAtomIsLeftUnchangedOnceTheFirstIsDelocalised)
{
    // The terminal nitrogen on top. Once C=N is delocalised, the middle nitrogen has an aromatic bond and a double bond
    // and is no longer shared: N=N joins the delocalised system, which reaches beyond the group of the nitrogens.
    Molecule mol;
    addDiazomethane(mol, 0, 2);
    addGroup(mol, {0, 1});
    const int nitrogen_group = addGroup(mol, {1, 2});

    EXPECT_EQ(1, delocalize(mol, {0, 1}));
    EXPECT_EQ(0, delocalize(mol, {1, 2}));
    EXPECT_EQ(BOND_DOUBLE, mol.getBondOrder(1));
    EXPECT_EQ(1, mol.getAtomCharge(1));
    EXPECT_EQ(-1, mol.getAtomCharge(2));
    EXPECT_EQ(0, groupOf(mol, nitrogen_group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, groupMayHoldAtomsOutsideEveryPiSystem)
{
    // Methylcyclopentadienide whose group holds the methyl carbon too.
    Molecule mol;
    addCyclopentadienide(mol);
    const int methyl = mol.addAtom(ELEM_C);
    mol.addBond(0, methyl, BOND_SINGLE);
    const int group = addGroup(mol, {0, 1, 2, 3, 4, methyl});

    EXPECT_EQ(1, delocalize(mol));
    EXPECT_EQ(-1, groupOf(mol, group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, twoRadicalAtomsOfASystemLeftUnchangedRaiseNoError)
{
    // Atoms 0 and 3 are radicals next to the double bond 1=2: no group holds the system, then a group holds it
    // but only three of its atoms are selected.
    Molecule mol;
    addChain(mol, {BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE});
    mol.setAtomRadical(0, RADICAL_DOUBLET);
    mol.setAtomRadical(3, RADICAL_DOUBLET);

    EXPECT_EQ(0, delocalize(mol));
    addGroup(mol, {0, 1, 2, 3});
    EXPECT_EQ(0, delocalize(mol, {0, 1, 2}));
    expectBondOrders(mol, {1}, BOND_DOUBLE);
}
