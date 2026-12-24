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

// Delocalisation of pi systems onto their attachment groups and localisation back onto their atoms.
// Expected charges, radicals, bond orders and hydrogen counts are worked out by hand for the
// structure as the test builds it.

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
    static constexpr const char* LOCALISATION_IMPOSSIBLE = "molecule delocalizer: Electron localisation is not possible for this structure.";

    static int delocalize(Molecule& mol, const std::vector<int>& selected_atoms = {})
    {
        Array<int> selection;
        for (int atom_idx : selected_atoms)
            selection.push(atom_idx);
        return MoleculeDelocalizer::delocalize(mol, selection);
    }

    static int localize(Molecule& mol, const std::vector<int>& selected_atoms = {})
    {
        Array<int> selection;
        for (int atom_idx : selected_atoms)
            selection.push(atom_idx);
        return MoleculeDelocalizer::localize(mol, selection);
    }

    template <typename Operation>
    static std::string errorOf(Operation operation)
    {
        try
        {
            operation();
        }
        catch (const Exception& error)
        {
            return error.message();
        }
        return "";
    }

    // Aromatic chain of carbons with the given hydrogen counts, the form a delocalised open chain takes.
    static int addAromaticChain(Molecule& mol, const std::vector<int>& implicit_h)
    {
        const int first = addChain(mol, std::vector<int>(implicit_h.size() - 1, BOND_AROMATIC));
        for (size_t i = 0; i < implicit_h.size(); i++)
            mol.setImplicitH(first + static_cast<int>(i), implicit_h[i]);
        return first;
    }

    static int addChargedGroup(Molecule& mol, const std::vector<int>& atoms, int charge)
    {
        const int group_idx = addGroup(mol, atoms);
        mol.attachment_groups.group(group_idx).setCharge(charge);
        return group_idx;
    }

    static void expectCharges(Molecule& mol, const std::vector<int>& charges)
    {
        for (size_t atom_idx = 0; atom_idx < charges.size(); atom_idx++)
            EXPECT_EQ(charges[atom_idx], mol.getAtomCharge(static_cast<int>(atom_idx))) << "atom " << atom_idx;
    }

    static void expectOrders(Molecule& mol, const std::vector<int>& orders)
    {
        for (size_t bond_idx = 0; bond_idx < orders.size(); bond_idx++)
            EXPECT_EQ(orders[bond_idx], mol.getBondOrder(static_cast<int>(bond_idx))) << "bond " << bond_idx;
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

    EXPECT_EQ(LOCALISATION_IMPOSSIBLE, errorOf([&mol] { delocalize(mol); }));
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

    EXPECT_FALSE(errorOf([&mol] { delocalize(mol); }).empty());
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

    EXPECT_EQ("molecule delocalizer: selected atom 42 does not exist", errorOf([&mol] { delocalize(mol, {0, 42}); }));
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

TEST_F(IndigoCoreDelocalizerTest, cyclopentadienylGetsItsChargeBackOnOneCarbon)
{
    Molecule mol;
    addAromaticRing(mol, 5);
    const int group = addChargedGroup(mol, {0, 1, 2, 3, 4}, -1);

    EXPECT_EQ(1, localize(mol));
    // Without coordinates the first of the equal carbons, atom 0, takes the charge.
    expectCharges(mol, {-1, 0, 0, 0, 0});
    expectOrders(mol, {BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE});
    expectImplicitH(mol, {1, 1, 1, 1, 1});
    EXPECT_EQ(0, groupOf(mol, group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, delocalisedAndLocalisedCyclopentadienideKeepsItsChargeAndHydrogens)
{
    Molecule mol;
    addCyclopentadienide(mol);
    const int group = addGroup(mol, {0, 1, 2, 3, 4});
    delocalize(mol);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {-1, 0, 0, 0, 0});
    expectImplicitH(mol, {1, 1, 1, 1, 1});
    EXPECT_EQ(0, groupOf(mol, group).charge());
    expectOrders(mol, {BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE});
}

TEST_F(IndigoCoreDelocalizerTest, tropyliumGivesItsChargeToOneCarbon)
{
    Molecule mol;
    addAromaticRing(mol, 7);
    addChargedGroup(mol, {0, 1, 2, 3, 4, 5, 6}, 1);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {1, 0, 0, 0, 0, 0, 0});
    expectOrders(mol, {BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE});
}

// A positive charge goes first to an atom that has an octet with it.

TEST_F(IndigoCoreDelocalizerTest, iminiumTakesItsChargeOnNitrogen)
{
    // Formaldiminium, H2C~NH2 with +1 on the group: the nitrogen has an octet with four bonds, the carbon
    // would be left with a sextet.
    Molecule mol;
    const int carbon = mol.addAtom(ELEM_C);
    const int nitrogen = mol.addAtom(ELEM_N);
    mol.addBond(carbon, nitrogen, BOND_AROMATIC);
    mol.setImplicitH(carbon, 2);
    mol.setImplicitH(nitrogen, 2);
    addChargedGroup(mol, {carbon, nitrogen}, 1);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {0, 1});
    expectOrders(mol, {BOND_DOUBLE});
}

TEST_F(IndigoCoreDelocalizerTest, oxocarbeniumTakesItsChargeOnOxygen)
{
    // H2C~OH with +1 on the group.
    Molecule mol;
    const int carbon = mol.addAtom(ELEM_C);
    const int oxygen = mol.addAtom(ELEM_O);
    mol.addBond(carbon, oxygen, BOND_AROMATIC);
    mol.setImplicitH(carbon, 2);
    mol.setImplicitH(oxygen, 1);
    addChargedGroup(mol, {carbon, oxygen}, 1);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {0, 1});
    expectOrders(mol, {BOND_DOUBLE});
}

TEST_F(IndigoCoreDelocalizerTest, acyliumTakesItsChargeOnOxygenWithATripleBond)
{
    // H3C-C~O with +1 on the group of the carbonyl carbon and the oxygen.
    Molecule mol;
    const int methyl = mol.addAtom(ELEM_C);
    const int carbon = mol.addAtom(ELEM_C);
    const int oxygen = mol.addAtom(ELEM_O);
    mol.addBond(methyl, carbon, BOND_SINGLE);
    mol.addBond(carbon, oxygen, BOND_AROMATIC);
    mol.setImplicitH(carbon, 0);
    mol.setImplicitH(oxygen, 0);
    addChargedGroup(mol, {carbon, oxygen}, 1);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {0, 0, 1});
    expectOrders(mol, {BOND_SINGLE, BOND_TRIPLE});
}

TEST_F(IndigoCoreDelocalizerTest, ofTwoAtomsWithAnOctetTheLessElectronegativeTakesTheCharge)
{
    // H2N~CH~OH with +1 on the group: both the nitrogen and the oxygen would have an octet.
    Molecule mol;
    const int nitrogen = mol.addAtom(ELEM_N);
    const int carbon = mol.addAtom(ELEM_C);
    const int oxygen = mol.addAtom(ELEM_O);
    mol.addBond(nitrogen, carbon, BOND_AROMATIC);
    mol.addBond(carbon, oxygen, BOND_AROMATIC);
    mol.setImplicitH(nitrogen, 2);
    mol.setImplicitH(carbon, 1);
    mol.setImplicitH(oxygen, 1);
    addChargedGroup(mol, {nitrogen, carbon, oxygen}, 1);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {1, 0, 0});
    expectOrders(mol, {BOND_DOUBLE, BOND_SINGLE});
}

TEST_F(IndigoCoreDelocalizerTest, amidiniumTakesItsChargeOnTheFirstOfItsNitrogens)
{
    // H2N~CH~NH2 with +1 on the group, no coordinates: the nitrogen with the lower index.
    Molecule mol;
    const int first_nitrogen = mol.addAtom(ELEM_N);
    const int carbon = mol.addAtom(ELEM_C);
    const int second_nitrogen = mol.addAtom(ELEM_N);
    mol.addBond(first_nitrogen, carbon, BOND_AROMATIC);
    mol.addBond(carbon, second_nitrogen, BOND_AROMATIC);
    mol.setImplicitH(first_nitrogen, 2);
    mol.setImplicitH(carbon, 1);
    mol.setImplicitH(second_nitrogen, 2);
    addChargedGroup(mol, {first_nitrogen, carbon, second_nitrogen}, 1);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {1, 0, 0});
    expectOrders(mol, {BOND_DOUBLE, BOND_SINGLE});
}

TEST_F(IndigoCoreDelocalizerTest, tenElectronsAreNotAnOctet)
{
    // (CH3)2S(=O)~NH2 with +1 on the group: sulfur, the less electronegative atom, would have ten electrons
    // with the charge, so the nitrogen takes it with eight.
    Molecule mol;
    const int sulfur = mol.addAtom(ELEM_S);
    const int nitrogen = mol.addAtom(ELEM_N);
    mol.addBond(sulfur, nitrogen, BOND_AROMATIC);
    mol.addBond(sulfur, mol.addAtom(ELEM_C), BOND_SINGLE);
    mol.addBond(sulfur, mol.addAtom(ELEM_C), BOND_SINGLE);
    mol.addBond(sulfur, mol.addAtom(ELEM_O), BOND_DOUBLE);
    mol.setImplicitH(sulfur, 0);
    mol.setImplicitH(nitrogen, 2);
    addChargedGroup(mol, {sulfur, nitrogen}, 1);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {0, 1, 0, 0, 0});
    expectOrders(mol, {BOND_DOUBLE, BOND_SINGLE, BOND_SINGLE, BOND_DOUBLE});
}

TEST_F(IndigoCoreDelocalizerTest, onlyTheAtomThatTakesTheChargeNeedsAnOctet)
{
    // H2N~CH~CH2 whose last carbon has +1 of its own, and +1 on the group: the nitrogen takes the charge of the
    // group with an octet, although the charged carbon has none.
    Molecule mol;
    const int nitrogen = mol.addAtom(ELEM_N);
    const int carbon = mol.addAtom(ELEM_C);
    const int charged_carbon = addCharged(mol, ELEM_C, 1);
    mol.addBond(nitrogen, carbon, BOND_AROMATIC);
    mol.addBond(carbon, charged_carbon, BOND_AROMATIC);
    mol.setImplicitH(nitrogen, 2);
    mol.setImplicitH(carbon, 1);
    mol.setImplicitH(charged_carbon, 2);
    addChargedGroup(mol, {nitrogen, carbon, charged_carbon}, 1);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {1, 0, 1});
    expectOrders(mol, {BOND_DOUBLE, BOND_SINGLE});
}

TEST_F(IndigoCoreDelocalizerTest, withoutAnOctetThePositiveChargeGoesToTheLeastElectronegativeAtom)
{
    // An allyl cation, H2C~CH~CH2 with +1 on the group: no carbon can have an octet.
    Molecule mol;
    addAromaticChain(mol, {2, 1, 2});
    addChargedGroup(mol, {0, 1, 2}, 1);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {1, 0, 0});
    expectOrders(mol, {BOND_SINGLE, BOND_DOUBLE});
}

TEST_F(IndigoCoreDelocalizerTest, negativeChargeDoesNotLookForAnOctet)
{
    // (CH3)2S~CH~CH2 with -1 on the group: sulfur, the most electronegative atom, takes the charge with ten
    // electrons, although the last carbon would have an octet with it.
    Molecule mol;
    const int sulfur = mol.addAtom(ELEM_S);
    const int carbon = mol.addAtom(ELEM_C);
    const int last_carbon = mol.addAtom(ELEM_C);
    mol.addBond(sulfur, carbon, BOND_AROMATIC);
    mol.addBond(carbon, last_carbon, BOND_AROMATIC);
    mol.addBond(sulfur, mol.addAtom(ELEM_C), BOND_SINGLE);
    mol.addBond(sulfur, mol.addAtom(ELEM_C), BOND_SINGLE);
    mol.setImplicitH(sulfur, 0);
    mol.setImplicitH(carbon, 1);
    mol.setImplicitH(last_carbon, 2);
    addChargedGroup(mol, {sulfur, carbon, last_carbon}, -1);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {-1, 0, 0, 0, 0});
    expectOrders(mol, {BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_SINGLE});
}

TEST_F(IndigoCoreDelocalizerTest, enolateChargeGoesToOxygen)
{
    // CH2~CH~O with -1 on the group.
    Molecule mol;
    addAromaticChain(mol, {2, 1});
    const int oxygen = mol.addAtom(ELEM_O);
    mol.addBond(1, oxygen, BOND_AROMATIC);
    mol.setImplicitH(oxygen, 0);
    addChargedGroup(mol, {0, 1, oxygen}, -1);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {0, 0, -1});
    expectOrders(mol, {BOND_DOUBLE, BOND_SINGLE});
}

TEST_F(IndigoCoreDelocalizerTest, carboxylateChargeGoesToOneOxygen)
{
    // Atoms: 0 methyl, 1 carboxyl carbon, 2 and 3 oxygens; bonds: 0 C-C, 1 C~O, 2 C~O.
    Molecule mol;
    addChain(mol, {BOND_SINGLE});
    mol.addBond(1, mol.addAtom(ELEM_O), BOND_AROMATIC);
    mol.addBond(1, mol.addAtom(ELEM_O), BOND_AROMATIC);
    for (int atom_idx : {1, 2, 3})
        mol.setImplicitH(atom_idx, 0);
    addChargedGroup(mol, {1, 2, 3}, -1);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {0, 0, -1, 0});
    expectOrders(mol, {BOND_SINGLE, BOND_SINGLE, BOND_DOUBLE});
}

TEST_F(IndigoCoreDelocalizerTest, allylAnionDrawnWithTheCentralCarbonOnTopTakesTheChargeOnATerminalCarbon)
{
    // The central carbon is the first candidate and has no arrangement; the left terminal carbon is next.
    Molecule mol;
    addAromaticChain(mol, {2, 1, 2});
    mol.setAtomXyz(0, Vec3f(-1, 0, 0));
    mol.setAtomXyz(1, Vec3f(0, 1, 0));
    mol.setAtomXyz(2, Vec3f(1, 0, 0));
    mol.have_xyz = true;
    addChargedGroup(mol, {0, 1, 2}, -1);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {-1, 0, 0});
    expectOrders(mol, {BOND_SINGLE, BOND_DOUBLE});
}

TEST_F(IndigoCoreDelocalizerTest, propargylAnionOnItsCHTakesTheAllenylForm)
{
    // HC~C~CH2 with -1: without coordinates atom 0 takes the charge, HC(-)=C=CH2.
    Molecule mol;
    addAromaticChain(mol, {1, 0, 2});
    addChargedGroup(mol, {0, 1, 2}, -1);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {-1, 0, 0});
    expectOrders(mol, {BOND_DOUBLE, BOND_DOUBLE});
}

TEST_F(IndigoCoreDelocalizerTest, propargylAnionOnItsCH2KeepsTheTripleBond)
{
    // The CH2 drawn on top takes the charge: HC#C-CH2(-).
    Molecule mol;
    addAromaticChain(mol, {1, 0, 2});
    mol.setAtomXyz(0, Vec3f(-1, 0, 0));
    mol.setAtomXyz(1, Vec3f(0, 0, 0));
    mol.setAtomXyz(2, Vec3f(1, 1, 0));
    mol.have_xyz = true;
    addChargedGroup(mol, {0, 1, 2}, -1);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {0, 0, -1});
    expectOrders(mol, {BOND_TRIPLE, BOND_SINGLE});
}

TEST_F(IndigoCoreDelocalizerTest, cyclooctatetraenidePlacesOneChargePerAtom)
{
    Molecule mol;
    addAromaticRing(mol, 8);
    addChargedGroup(mol, {0, 1, 2, 3, 4, 5, 6, 7}, -2);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {-1, -1, 0, 0, 0, 0, 0, 0});
    expectOrders(mol, {BOND_SINGLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE});
}

TEST_F(IndigoCoreDelocalizerTest, cyclooctatetraenideWithItsFirstCandidatesOppositeTakesTheNextPair)
{
    // Ring order 0-2-4-6-1-3-5-7: atoms 0 and 1, the first pair of candidates, sit opposite each other and leave two
    // chains of three carbons, which have no arrangement.
    Molecule mol;
    constexpr int ring_size = 8;
    for (int i = 0; i < ring_size; i++)
        mol.addAtom(ELEM_C);
    const int ring[ring_size] = {0, 2, 4, 6, 1, 3, 5, 7};
    for (int i = 0; i < ring_size; i++)
        mol.addBond(ring[i], ring[(i + 1) % ring_size], BOND_AROMATIC);
    for (int i = 0; i < ring_size; i++)
        mol.setImplicitH(i, 1);
    addChargedGroup(mol, {0, 1, 2, 3, 4, 5, 6, 7}, -2);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {-1, 0, -1, 0, 0, 0, 0, 0});
    expectOrders(mol, {BOND_SINGLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE});
}

TEST_F(IndigoCoreDelocalizerTest, nitromethaneWhoseChargesCancelledIsNotLocalised)
{
    // CH3-N(+)(=O)-O(-) with the nitrogen and both oxygens in one group: delocalisation leaves the group no charge,
    // and no neutral arrangement gives the nitrogen three bonds.
    Molecule mol;
    const int carbon = mol.addAtom(ELEM_C);
    const int nitrogen = addCharged(mol, ELEM_N, 1);
    const int oxygen = mol.addAtom(ELEM_O);
    const int oxide = addCharged(mol, ELEM_O, -1);
    mol.addBond(carbon, nitrogen, BOND_SINGLE);
    mol.addBond(nitrogen, oxygen, BOND_DOUBLE);
    mol.addBond(nitrogen, oxide, BOND_SINGLE);
    mol.setImplicitH(carbon, 3);
    for (int atom_idx : {nitrogen, oxygen, oxide})
        mol.setImplicitH(atom_idx, 0);
    const int group = addGroup(mol, {nitrogen, oxygen, oxide});
    ASSERT_EQ(1, delocalize(mol));
    ASSERT_EQ(0, groupOf(mol, group).charge());

    EXPECT_EQ(LOCALISATION_IMPOSSIBLE, errorOf([&mol] { localize(mol); }));
    expectBondOrders(mol, {1, 2}, BOND_AROMATIC);
}

// Every atom keeps the lowest valence of its element with its charge when an arrangement gives it one.

TEST_F(IndigoCoreDelocalizerTest, delocalisedAndLocalisedThiopheneKeepsADivalentSulfurWhereverItIsNumbered)
{
    constexpr int ring_size = 5;
    for (int sulfur = 0; sulfur < ring_size; sulfur++)
    {
        SCOPED_TRACE(testing::Message() << "sulfur at " << sulfur);
        // Bond i joins atoms i and i + 1: the two bonds of the sulfur are single, the two across from it double.
        std::vector<int> orders(ring_size, BOND_SINGLE);
        orders[(sulfur + 1) % ring_size] = BOND_DOUBLE;
        orders[(sulfur + 3) % ring_size] = BOND_DOUBLE;
        Molecule mol;
        addRing(mol, orders);
        mol.resetAtom(sulfur, ELEM_S);
        for (int atom_idx = 0; atom_idx < ring_size; atom_idx++)
            mol.setImplicitH(atom_idx, atom_idx == sulfur ? 0 : 1);
        addGroup(mol, {0, 1, 2, 3, 4});
        ASSERT_EQ(1, delocalize(mol));

        EXPECT_EQ(1, localize(mol));
        expectOrders(mol, orders);
    }
}

TEST_F(IndigoCoreDelocalizerTest, chlorocyclopentadienideKeepsANeutralChlorineWithOneBond)
{
    // ClC1=CC=C[CH-]1 with the chlorine in the group of its ring: atom 0 the chlorine, then the ring, whose bonds
    // come first. The chlorine is the first candidate for the charge but would need a double bond with it; of the
    // equal carbons the one with the lowest index takes it.
    Molecule mol;
    const int chlorine = mol.addAtom(ELEM_Cl);
    const int first = addCyclopentadienide(mol);
    mol.addBond(chlorine, first, BOND_SINGLE);
    mol.setImplicitH(chlorine, 0);
    mol.setImplicitH(first, 0);
    for (int atom_idx = first + 1; atom_idx < first + 5; atom_idx++)
        mol.setImplicitH(atom_idx, 1);
    addGroup(mol, {0, 1, 2, 3, 4, 5});
    ASSERT_EQ(1, delocalize(mol));

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {0, -1, 0, 0, 0, 0});
    expectOrders(mol, {BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_SINGLE});
}

TEST_F(IndigoCoreDelocalizerTest, radicalGoesBackOntoAnAtom)
{
    Molecule mol;
    addAromaticChain(mol, {2, 1, 2});
    const int group = addGroup(mol, {0, 1, 2});
    mol.attachment_groups.group(group).setRadical(RADICAL_DOUBLET);

    EXPECT_EQ(1, localize(mol));
    EXPECT_EQ(RADICAL_DOUBLET, mol.getAtomRadical(0));
    expectOrders(mol, {BOND_SINGLE, BOND_DOUBLE});
    EXPECT_EQ(0, groupOf(mol, group).radical());
}

TEST_F(IndigoCoreDelocalizerTest, chargeIsPlacedBeforeTheRadical)
{
    // Butadiene radical anion, CH2~CH~CH~CH2 with -1 and a radical: the charge on atom 0, the radical on atom 1.
    Molecule mol;
    addAromaticChain(mol, {2, 1, 1, 2});
    const int group = addChargedGroup(mol, {0, 1, 2, 3}, -1);
    mol.attachment_groups.group(group).setRadical(RADICAL_DOUBLET);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {-1, 0, 0, 0});
    EXPECT_EQ(RADICAL_DOUBLET, mol.getAtomRadical(1));
    expectOrders(mol, {BOND_SINGLE, BOND_SINGLE, BOND_DOUBLE});
}

TEST_F(IndigoCoreDelocalizerTest, neutralRingInAGroupGetsAKekuleStructure)
{
    Molecule mol;
    addAromaticRing(mol, 6);
    addGroup(mol, {0, 1, 2, 3, 4, 5});

    EXPECT_EQ(1, localize(mol));
    expectOrders(mol, {BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE});
}

TEST_F(IndigoCoreDelocalizerTest, aromaticAtomGetsTheHydrogensOfItsKekuleStructureWhenLocalised)
{
    // Pyridine drawn with aromatic bonds: the degree of the nitrogen does not tell its hydrogens.
    Molecule mol;
    const int nitrogen = addAromaticRing(mol, 6) + 5;
    mol.resetAtom(nitrogen, ELEM_N);
    ASSERT_EQ(-1, mol.getImplicitH_NoThrow(nitrogen, -1));
    addGroup(mol, {0, 1, 2, 3, 4, 5});

    EXPECT_EQ(1, localize(mol));
    expectOrders(mol, {BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE});
    EXPECT_EQ(0, mol.getImplicitH(nitrogen));
}

TEST_F(IndigoCoreDelocalizerTest, largeChargeOverManyAtomsGivesUpWithTheError)
{
    // Thirteen negative units on a ring of 28 aromatic CH: no placement works, and C(28, 13) placements are far too
    // many to try.
    const int ring_size = 28;
    Molecule mol;
    addAromaticRing(mol, ring_size);
    std::vector<int> ring;
    for (int atom_idx = 0; atom_idx < ring_size; atom_idx++)
        ring.push_back(atom_idx);
    const int group = addGroup(mol, ring);
    mol.attachment_groups.group(group).setCharge(-13);

    EXPECT_EQ(LOCALISATION_IMPOSSIBLE, errorOf([&mol] { localize(mol); }));
    EXPECT_EQ(-13, groupOf(mol, group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, atomKeepsItsOwnCharge)
{
    // Pyridinium with its NH+ as atom 5; the group has no charge.
    Molecule mol;
    for (int i = 0; i < 5; i++)
        mol.addAtom(ELEM_C);
    const int nitrogen = addCharged(mol, ELEM_N, 1);
    for (int i = 0; i < 6; i++)
        mol.addBond(i, (i + 1) % 6, BOND_AROMATIC);
    for (int i = 0; i < 6; i++)
        mol.setImplicitH(i, 1);
    addGroup(mol, {0, 1, 2, 3, 4, nitrogen});

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {0, 0, 0, 0, 0, 1});
    expectImplicitH(mol, {1, 1, 1, 1, 1, 1});
}

TEST_F(IndigoCoreDelocalizerTest, aromaticRingOutsideAnyGroupIsLeftUnchanged)
{
    Molecule mol;
    addAromaticRing(mol, 6);

    EXPECT_EQ(0, localize(mol));
    expectBondOrders(mol, {0, 1, 2, 3, 4, 5}, BOND_AROMATIC);
}

TEST_F(IndigoCoreDelocalizerTest, groupHoldingTwoAromaticSystemsIsLeftUnchanged)
{
    Molecule mol;
    addAromaticRing(mol, 6);
    addAromaticRing(mol, 6);
    addChargedGroup(mol, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}, -1);

    EXPECT_EQ(0, localize(mol));
    expectBondOrders(mol, {0, 5, 6, 11}, BOND_AROMATIC);
}

TEST_F(IndigoCoreDelocalizerTest, systemWithNoArrangementRaisesTheErrorAndChangesNothing)
{
    // Benzene with -1 on its group has no Lewis structure.
    Molecule mol;
    addAromaticRing(mol, 6);
    const int group = addChargedGroup(mol, {0, 1, 2, 3, 4, 5}, -1);

    EXPECT_EQ(LOCALISATION_IMPOSSIBLE, errorOf([&mol] { localize(mol); }));
    expectBondOrders(mol, {0, 1, 2, 3, 4, 5}, BOND_AROMATIC);
    EXPECT_EQ(-1, groupOf(mol, group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, oneSystemWithNoArrangementFailsTheWholeLocalisation)
{
    // A localisable cyclopentadienyl, atoms 0..4, before a benzene with -1, atoms 5..10.
    Molecule mol;
    addAromaticRing(mol, 5);
    const int ring_group = addChargedGroup(mol, {0, 1, 2, 3, 4}, -1);
    addAromaticRing(mol, 6);
    const int benzene_group = addChargedGroup(mol, {5, 6, 7, 8, 9, 10}, -1);

    EXPECT_EQ(LOCALISATION_IMPOSSIBLE, errorOf([&mol] { localize(mol); }));
    expectBondOrders(mol, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}, BOND_AROMATIC);
    expectCharges(mol, {0, 0, 0, 0, 0});
    EXPECT_EQ(-1, groupOf(mol, ring_group).charge());
    EXPECT_EQ(-1, groupOf(mol, benzene_group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, systemLeftOutOfTheSelectionDoesNotFailTheLocalisation)
{
    // The same two rings; only the cyclopentadienyl is selected.
    Molecule mol;
    addAromaticRing(mol, 5);
    const int ring_group = addChargedGroup(mol, {0, 1, 2, 3, 4}, -1);
    addAromaticRing(mol, 6);
    addChargedGroup(mol, {5, 6, 7, 8, 9, 10}, -1);

    EXPECT_EQ(1, localize(mol, {0, 1, 2, 3, 4}));
    EXPECT_EQ(0, groupOf(mol, ring_group).charge());
    expectBondOrders(mol, {5, 6, 7, 8, 9, 10}, BOND_AROMATIC);
}

TEST_F(IndigoCoreDelocalizerTest, radicalOfTheGroupAndOfAnAtomFailTheLocalisation)
{
    // CH2~CH~CH~C(CH3) with a radical on the last carbon of the chain and another on the group:
    // CH2*-CH=CH-C*(CH3) would be valid.
    Molecule mol;
    addAromaticChain(mol, {2, 1, 1, 0});
    mol.addBond(3, mol.addAtom(ELEM_C), BOND_SINGLE);
    mol.setImplicitH(3, 0);
    mol.setAtomRadical(3, RADICAL_DOUBLET);
    const int group = addGroup(mol, {0, 1, 2, 3});
    mol.attachment_groups.group(group).setRadical(RADICAL_DOUBLET);

    EXPECT_EQ(LOCALISATION_IMPOSSIBLE, errorOf([&mol] { localize(mol); }));
    expectBondOrders(mol, {0, 1, 2}, BOND_AROMATIC);
    EXPECT_EQ(RADICAL_DOUBLET, groupOf(mol, group).radical());
    EXPECT_EQ(0, mol.getAtomRadical(0));
}

TEST_F(IndigoCoreDelocalizerTest, twoAtomsWithARadicalFailTheLocalisation)
{
    // CH~CH~CH~CH with radicals on both ends and none on the group: CH*-CH=CH-CH* would be valid.
    Molecule mol;
    addAromaticChain(mol, {1, 1, 1, 1});
    mol.setAtomRadical(0, RADICAL_DOUBLET);
    mol.setAtomRadical(3, RADICAL_DOUBLET);
    addGroup(mol, {0, 1, 2, 3});

    EXPECT_EQ(LOCALISATION_IMPOSSIBLE, errorOf([&mol] { localize(mol); }));
    expectBondOrders(mol, {0, 1, 2}, BOND_AROMATIC);
}

TEST_F(IndigoCoreDelocalizerTest, radicalOfAnAtomSharedWithAnotherSystemIsNotCounted)
{
    // C=P=C-C with radicals on the phosphorus and on the last carbon. The system of atoms 0 and 1 counts the
    // radical of the phosphorus, so the system of atoms 1, 2 and 3 has one radical and comes back as it was.
    Molecule mol;
    mol.addAtom(ELEM_C);
    mol.addAtom(ELEM_P);
    mol.addAtom(ELEM_C);
    mol.addAtom(ELEM_C);
    mol.addBond(0, 1, BOND_DOUBLE);
    mol.addBond(1, 2, BOND_DOUBLE);
    mol.addBond(2, 3, BOND_SINGLE);
    mol.setAtomRadical(1, RADICAL_DOUBLET);
    mol.setAtomRadical(3, RADICAL_DOUBLET);
    const int group = addGroup(mol, {1, 2, 3});

    ASSERT_EQ(1, delocalize(mol));
    ASSERT_EQ(RADICAL_DOUBLET, groupOf(mol, group).radical());
    EXPECT_EQ(1, localize(mol));
    EXPECT_EQ(0, groupOf(mol, group).radical());
    EXPECT_EQ(RADICAL_DOUBLET, mol.getAtomRadical(1));
    EXPECT_EQ(RADICAL_DOUBLET, mol.getAtomRadical(3));
    expectOrders(mol, {BOND_DOUBLE, BOND_DOUBLE, BOND_SINGLE});
}

TEST_F(IndigoCoreDelocalizerTest, localisationIsLimitedToTheSelectedSystems)
{
    Molecule mol;
    addAromaticRing(mol, 5);
    const int first_group = addChargedGroup(mol, {0, 1, 2, 3, 4}, -1);
    addAromaticRing(mol, 5);
    const int second_group = addChargedGroup(mol, {5, 6, 7, 8, 9}, -1);

    EXPECT_EQ(1, localize(mol, {5, 6, 7, 8, 9}));
    expectBondOrders(mol, {0, 1, 2, 3, 4}, BOND_AROMATIC);
    EXPECT_EQ(-1, groupOf(mol, first_group).charge());
    EXPECT_EQ(0, groupOf(mol, second_group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, structureWithoutDelocalisedSystemsIsReturnedUnchanged)
{
    Molecule mol;
    addCyclopentadienide(mol);
    addGroup(mol, {0, 1, 2, 3, 4});

    EXPECT_EQ(0, localize(mol));
    expectBondOrders(mol, {0, 2}, BOND_DOUBLE);
    EXPECT_EQ(-1, mol.getAtomCharge(4));
}

TEST_F(IndigoCoreDelocalizerTest, radicalGoesToTheMostElectronegativeAtom)
{
    // CH2~CH~O with a radical on the group: the oxygen takes it, CH2=CH-O*.
    Molecule mol;
    addAromaticChain(mol, {2, 1});
    const int oxygen = mol.addAtom(ELEM_O);
    mol.addBond(1, oxygen, BOND_AROMATIC);
    mol.setImplicitH(oxygen, 0);
    const int group = addGroup(mol, {0, 1, oxygen});
    mol.attachment_groups.group(group).setRadical(RADICAL_DOUBLET);

    EXPECT_EQ(1, localize(mol));
    EXPECT_EQ(RADICAL_DOUBLET, mol.getAtomRadical(oxygen));
    expectOrders(mol, {BOND_DOUBLE, BOND_SINGLE});
}

TEST_F(IndigoCoreDelocalizerTest, radicalTakesAnAtomWithoutTheCharge)
{
    // HC~CH~CH2 with -1 and a radical: the charge on atom 0 and the radical on atom 2, HC(-)=CH-CH2*.
    // Atom 0 could hold both, which is not what the operation does.
    Molecule mol;
    addAromaticChain(mol, {1, 1, 2});
    const int group = addChargedGroup(mol, {0, 1, 2}, -1);
    mol.attachment_groups.group(group).setRadical(RADICAL_DOUBLET);

    EXPECT_EQ(1, localize(mol));
    expectCharges(mol, {-1, 0, 0});
    EXPECT_EQ(0, mol.getAtomRadical(0));
    EXPECT_EQ(RADICAL_DOUBLET, mol.getAtomRadical(2));
    expectOrders(mol, {BOND_DOUBLE, BOND_SINGLE});
}

TEST_F(IndigoCoreDelocalizerTest, atomKeepsItsOwnRadical)
{
    // CH2*~CH~CH2 drawn with the radical on atom 0; the group has neither charge nor radical.
    Molecule mol;
    addAromaticChain(mol, {2, 1, 2});
    mol.setAtomRadical(0, RADICAL_DOUBLET);
    addGroup(mol, {0, 1, 2});

    EXPECT_EQ(1, localize(mol));
    EXPECT_EQ(RADICAL_DOUBLET, mol.getAtomRadical(0));
    expectOrders(mol, {BOND_SINGLE, BOND_DOUBLE});
}

TEST_F(IndigoCoreDelocalizerTest, radicalKeepsItsTypeOnTheAtom)
{
    // Vinylcarbene, CH2~CH~CH with a singlet or a triplet on the group: the CH takes it, CH2=CH-CH:.
    for (int radical : {RADICAL_SINGLET, RADICAL_TRIPLET})
    {
        Molecule mol;
        addAromaticChain(mol, {2, 1, 1});
        const int group = addGroup(mol, {0, 1, 2});
        mol.attachment_groups.group(group).setRadical(radical);

        EXPECT_EQ(1, localize(mol)) << "radical " << radical;
        EXPECT_EQ(radical, mol.getAtomRadical(2)) << "radical " << radical;
        expectOrders(mol, {BOND_DOUBLE, BOND_SINGLE});
    }
}

TEST_F(IndigoCoreDelocalizerTest, delocalizedSystemsAreTheAromaticSystemsInTheirOwnGroup)
{
    // A delocalised cyclopentadienide, a benzene in no group and a delocalised allyl anion.
    Molecule mol;
    addAromaticRing(mol, 5);
    const int ring_group = addChargedGroup(mol, {0, 1, 2, 3, 4}, -1);
    addAromaticRing(mol, 6);
    const int allyl = addAromaticChain(mol, {2, 1, 2});
    const int allyl_group = addChargedGroup(mol, {allyl, allyl + 1, allyl + 2}, -1);

    const std::vector<MoleculeDelocalizer::AromaticSystem> systems = MoleculeDelocalizer::delocalizedSystems(mol);
    ASSERT_EQ(2u, systems.size());
    EXPECT_EQ((std::vector<int>{0, 1, 2, 3, 4}), systems[0].atoms);
    EXPECT_EQ((std::vector<int>{0, 1, 2, 3, 4}), systems[0].bonds);
    EXPECT_EQ(ring_group, systems[0].attachment_group);
    EXPECT_EQ((std::vector<int>{allyl, allyl + 1, allyl + 2}), systems[1].atoms);
    EXPECT_EQ((std::vector<int>{mol.findEdgeIndex(allyl, allyl + 1), mol.findEdgeIndex(allyl + 1, allyl + 2)}), systems[1].bonds);
    EXPECT_EQ(allyl_group, systems[1].attachment_group);
    EXPECT_EQ(-1, groupOf(mol, allyl_group).charge());
    expectBondOrders(mol, systems[1].bonds, BOND_AROMATIC);
}

TEST_F(IndigoCoreDelocalizerTest, aromaticSystemBeyondItsGroupIsNotDelocalized)
{
    Molecule mol;
    addAromaticRing(mol, 5);
    addChargedGroup(mol, {0, 1, 2, 3}, -1);

    EXPECT_TRUE(MoleculeDelocalizer::delocalizedSystems(mol).empty());
}

TEST_F(IndigoCoreDelocalizerTest, groupHoldingTwoAromaticSystemsHoldsNoDelocalizedSystem)
{
    // Two ethylenes with aromatic bonds, atoms 0-1 and 2-3, in one group.
    Molecule mol;
    addAromaticChain(mol, {2, 2});
    addAromaticChain(mol, {2, 2});
    addGroup(mol, {0, 1, 2, 3});

    EXPECT_TRUE(MoleculeDelocalizer::delocalizedSystems(mol).empty());
}

TEST_F(IndigoCoreDelocalizerTest, delocalizedSystemsAreTheOnesDelocalisationMakes)
{
    Molecule mol;
    addCyclopentadienide(mol);
    const int group = addGroup(mol, {0, 1, 2, 3, 4});
    EXPECT_TRUE(MoleculeDelocalizer::delocalizedSystems(mol).empty());

    ASSERT_EQ(1, delocalize(mol));
    const std::vector<MoleculeDelocalizer::AromaticSystem> systems = MoleculeDelocalizer::delocalizedSystems(mol);
    ASSERT_EQ(1u, systems.size());
    EXPECT_EQ(group, systems[0].attachment_group);

    ASSERT_EQ(1, localize(mol));
    EXPECT_TRUE(MoleculeDelocalizer::delocalizedSystems(mol).empty());
}

TEST_F(IndigoCoreDelocalizerTest, severalMoleculesAreCheckedBeforeAnyIsDelocalised)
{
    // The first molecule could be delocalised; the second has two radical atoms.
    Molecule first;
    addCyclopentadienide(first);
    const int ring_group = addGroup(first, {0, 1, 2, 3, 4});
    Molecule second;
    addChain(second, {BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE});
    second.setAtomRadical(0, RADICAL_DOUBLET);
    second.setAtomRadical(3, RADICAL_DOUBLET);
    addGroup(second, {0, 1, 2, 3});

    EXPECT_EQ(LOCALISATION_IMPOSSIBLE, errorOf([&] { MoleculeDelocalizer::delocalize(std::vector<Molecule*>{&first, &second}); }));
    expectBondOrders(first, {0, 2}, BOND_DOUBLE);
    EXPECT_EQ(0, groupOf(first, ring_group).charge());
}

TEST_F(IndigoCoreDelocalizerTest, severalMoleculesAreDelocalisedTogether)
{
    Molecule first;
    addCyclopentadienide(first);
    addGroup(first, {0, 1, 2, 3, 4});
    Molecule second;
    addChain(second, {BOND_DOUBLE, BOND_SINGLE});
    second.setAtomCharge(2, -1);
    addGroup(second, {0, 1, 2});

    EXPECT_EQ(2, MoleculeDelocalizer::delocalize(std::vector<Molecule*>{&first, &second}));
    expectBondOrders(first, {0, 1, 2, 3, 4}, BOND_AROMATIC);
    expectBondOrders(second, {0, 1}, BOND_AROMATIC);
}

TEST_F(IndigoCoreDelocalizerTest, severalMoleculesAreCheckedBeforeAnyIsLocalised)
{
    // A localisable cyclopentadienyl in the first molecule, a benzene with -1 in the second.
    Molecule ring;
    addAromaticRing(ring, 5);
    const int ring_group = addChargedGroup(ring, {0, 1, 2, 3, 4}, -1);
    Molecule benzene;
    addAromaticRing(benzene, 6);
    addChargedGroup(benzene, {0, 1, 2, 3, 4, 5}, -1);

    EXPECT_EQ(LOCALISATION_IMPOSSIBLE, errorOf([&] { MoleculeDelocalizer::localize(std::vector<Molecule*>{&ring, &benzene}); }));
    expectBondOrders(ring, {0, 1, 2, 3, 4}, BOND_AROMATIC);
    EXPECT_EQ(-1, groupOf(ring, ring_group).charge());
}
