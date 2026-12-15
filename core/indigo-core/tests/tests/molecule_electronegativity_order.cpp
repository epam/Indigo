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

// Tests for orderByElectronegativity: the order in which atoms receive a charge.

#include <vector>

#include <gtest/gtest.h>

#include <molecule/elements.h>
#include <molecule/molecule.h>
#include <molecule/molecule_electronegativity_order.h>

#include "common.h"

using namespace indigo;

class IndigoCoreElectronegativityOrderTest : public IndigoCoreTest
{
protected:
    static int addAtomAt(Molecule& mol, int element, float x, float y)
    {
        const int atom = mol.addAtom(element);
        mol.setAtomXyz(atom, x, y, 0);
        mol.have_xyz = true;
        return atom;
    }
};

TEST_F(IndigoCoreElectronegativityOrderTest, MostElectronegativeFirst)
{
    Molecule mol;
    const int carbon = mol.addAtom(ELEM_C);
    const int fluorine = mol.addAtom(ELEM_F);
    const int oxygen = mol.addAtom(ELEM_O);

    EXPECT_EQ((std::vector<int>{fluorine, oxygen, carbon}), orderByElectronegativity(mol, {carbon, fluorine, oxygen}, true));
}

TEST_F(IndigoCoreElectronegativityOrderTest, LeastElectronegativeFirst)
{
    Molecule mol;
    const int iron = mol.addAtom(ELEM_Fe);
    const int nitrogen = mol.addAtom(ELEM_N);
    const int carbon = mol.addAtom(ELEM_C);

    EXPECT_EQ((std::vector<int>{iron, carbon, nitrogen}), orderByElectronegativity(mol, {nitrogen, iron, carbon}, false));
}

TEST_F(IndigoCoreElectronegativityOrderTest, ATieGoesToTheTopmostAtom)
{
    Molecule mol;
    const int lower = addAtomAt(mol, ELEM_O, 0, 0);
    const int upper = addAtomAt(mol, ELEM_O, 5, 1);

    EXPECT_EQ((std::vector<int>{upper, lower}), orderByElectronegativity(mol, {lower, upper}, true));
}

TEST_F(IndigoCoreElectronegativityOrderTest, AtTheSameHeightATieGoesToTheLeftmostAtom)
{
    Molecule mol;
    const int right = addAtomAt(mol, ELEM_O, 1, 2);
    const int left = addAtomAt(mol, ELEM_O, -1, 2);

    EXPECT_EQ((std::vector<int>{left, right}), orderByElectronegativity(mol, {right, left}, true));
}

TEST_F(IndigoCoreElectronegativityOrderTest, AtTheSamePlaceATieGoesToTheLowerIndex)
{
    Molecule mol;
    const int first = addAtomAt(mol, ELEM_O, 0, 0);
    const int second = addAtomAt(mol, ELEM_O, 0, 0);

    EXPECT_EQ((std::vector<int>{first, second}), orderByElectronegativity(mol, {second, first}, true));
}

// A molecule without coordinates, as one from SMILES, may still hold values in them; they
// are not compared.
TEST_F(IndigoCoreElectronegativityOrderTest, WithoutCoordinatesATieGoesToTheLowerIndex)
{
    Molecule mol;
    const int first = mol.addAtom(ELEM_O);
    const int second = mol.addAtom(ELEM_O);
    mol.setAtomXyz(second, 0, 1, 0);

    ASSERT_FALSE(mol.have_xyz);
    EXPECT_EQ((std::vector<int>{first, second}), orderByElectronegativity(mol, {second, first}, true));
}

TEST_F(IndigoCoreElectronegativityOrderTest, AnElementWithoutAValueComesLastEitherWay)
{
    Molecule mol;
    const int helium = mol.addAtom(ELEM_He);
    const int carbon = mol.addAtom(ELEM_C);
    const int oxygen = mol.addAtom(ELEM_O);
    ASSERT_FALSE(Element::electronegativity(ELEM_He).has_value());

    EXPECT_EQ((std::vector<int>{oxygen, carbon, helium}), orderByElectronegativity(mol, {helium, carbon, oxygen}, true));
    EXPECT_EQ((std::vector<int>{carbon, oxygen, helium}), orderByElectronegativity(mol, {helium, carbon, oxygen}, false));
}
