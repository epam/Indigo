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
