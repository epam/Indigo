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

// Return codes and error texts of indigoDelocalize and indigoLocalize on a molecule, a submolecule
// and a reaction; structures are built through the C API.

#include <vector>

#include <gtest/gtest.h>

#include <indigo.h>
#include <molecule/base_molecule.h>

#include "common.h"

using namespace indigo;

class IndigoApiDelocalisationTest : public IndigoApiTest
{
protected:
    static constexpr int RING_SIZE = 5;

    // A cyclopentadienide ring with the charge on its fifth carbon, held by an attachment group;
    // returns the group.
    static int addCyclopentadienideGroup(int mol)
    {
        std::vector<int> atoms;
        for (int i = 0; i < RING_SIZE; i++)
            atoms.push_back(indigoAddAtom(mol, "C"));
        const int orders[RING_SIZE] = {BOND_DOUBLE, BOND_SINGLE, BOND_DOUBLE, BOND_SINGLE, BOND_SINGLE};
        for (int i = 0; i < RING_SIZE; i++)
            indigoAddBond(atoms[i], atoms[(i + 1) % RING_SIZE], orders[i]);
        indigoSetCharge(atoms[RING_SIZE - 1], -1);

        std::vector<int> indices;
        for (int atom : atoms)
            indices.push_back(indigoIndex(atom));
        return indigoAddAttachmentGroup(mol, RING_SIZE, indices.data());
    }

    static int chargeOf(int item)
    {
        int charge = 0;
        EXPECT_EQ(1, indigoGetCharge(item, &charge));
        return charge;
    }
};

TEST_F(IndigoApiDelocalisationTest, moleculeIsDelocalisedAndLocalisedBack)
{
    const int mol = indigoCreateMolecule();
    const int group = addCyclopentadienideGroup(mol);

    EXPECT_EQ(1, indigoDelocalize(mol));
    EXPECT_EQ(-1, chargeOf(group));
    EXPECT_EQ(1, indigoLocalize(mol));
    EXPECT_EQ(0, chargeOf(group));
    EXPECT_EQ(-1, chargeOf(indigoGetAtom(mol, 0)));
}

TEST_F(IndigoApiDelocalisationTest, submoleculeIsTheSelection)
{
    const int mol = indigoCreateMolecule();
    const int first_group = addCyclopentadienideGroup(mol);
    const int second_group = addCyclopentadienideGroup(mol);
    int second_ring[RING_SIZE] = {5, 6, 7, 8, 9};
    const int submolecule = indigoGetSubmolecule(mol, RING_SIZE, second_ring);

    EXPECT_EQ(1, indigoDelocalize(submolecule));
    EXPECT_EQ(0, chargeOf(first_group));
    EXPECT_EQ(-1, chargeOf(second_group));
    EXPECT_EQ(1, indigoLocalize(submolecule));
    EXPECT_EQ(0, chargeOf(second_group));
}

TEST_F(IndigoApiDelocalisationTest, reactionIsProcessedAsOneStructure)
{
    const int reactant = indigoCreateMolecule();
    addCyclopentadienideGroup(reactant);
    const int product = indigoCreateMolecule();
    addCyclopentadienideGroup(product);
    const int reaction = indigoCreateReaction();
    indigoAddReactant(reaction, reactant);
    indigoAddProduct(reaction, product);

    EXPECT_EQ(2, indigoDelocalize(reaction));
    EXPECT_EQ(2, indigoLocalize(reaction));
}

TEST_F(IndigoApiDelocalisationTest, failureReturnsMinusOneWithTheMessage)
{
    indigoSetErrorHandler(nullptr, nullptr);

    // A ring without delocalised systems to localise is not an error: nothing is done.
    const int plain = indigoCreateMolecule();
    addCyclopentadienideGroup(plain);
    EXPECT_EQ(0, indigoLocalize(plain));

    // Benzene with -1 on its group has no Lewis structure.
    const int benzene = indigoLoadMoleculeFromString("c1ccccc1");
    int ring[6] = {0, 1, 2, 3, 4, 5};
    const int group = indigoAddAttachmentGroup(benzene, 6, ring);
    indigoSetCharge(group, -1);
    EXPECT_EQ(-1, indigoLocalize(benzene));
    EXPECT_STREQ("molecule delocalizer: Electron localisation is not possible for this structure.", indigoGetLastError());

    EXPECT_EQ(-1, indigoDelocalize(indigoGetAtom(plain, 0)));
    EXPECT_STREQ("core: Only molecules and reactions can be delocalized", indigoGetLastError());
    EXPECT_EQ(-1, indigoLocalize(indigoGetAtom(plain, 0)));
    EXPECT_STREQ("core: Only molecules and reactions can be localized", indigoGetLastError());

    const int query_molecule = indigoLoadQueryMoleculeFromString("C=C");
    int query_atoms[2] = {0, 1};
    for (int query : {query_molecule, indigoGetSubmolecule(query_molecule, 2, query_atoms), indigoLoadQueryReactionFromString("C=C>>CC")})
    {
        EXPECT_EQ(-1, indigoDelocalize(query));
        EXPECT_STREQ("core: Query structures cannot be delocalized", indigoGetLastError());
        EXPECT_EQ(-1, indigoLocalize(query));
        EXPECT_STREQ("core: Query structures cannot be localized", indigoGetLastError());
    }
}
