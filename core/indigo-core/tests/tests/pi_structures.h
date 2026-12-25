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

// Small structures for the tests of pi systems, built through the molecule API. Each builder
// appends to the molecule and returns its first atom; atoms and bonds are numbered on from there.

#ifndef __pi_structures_h__
#define __pi_structures_h__

#include <numeric>
#include <vector>

#include <molecule/elements.h>
#include <molecule/molecule.h>
#include <molecule/molecule_attachment_groups.h>

namespace pi_structures
{
    using indigo::Molecule;

    inline int addCharged(Molecule& mol, int element, int charge)
    {
        const int atom = mol.addAtom(element);
        mol.setAtomCharge(atom, charge);
        return atom;
    }

    // Carbons joined in a chain; bond i joins its atoms i and i + 1 with orders[i].
    inline int addChain(Molecule& mol, const std::vector<int>& orders)
    {
        const int first = mol.addAtom(indigo::ELEM_C);
        int previous = first;
        for (int order : orders)
        {
            const int next = mol.addAtom(indigo::ELEM_C);
            mol.addBond(previous, next, order);
            previous = next;
        }
        return first;
    }

    // Carbons joined in a ring; bond i joins its atoms i and (i + 1) % size with orders[i].
    inline int addRing(Molecule& mol, const std::vector<int>& orders)
    {
        std::vector<int> atoms;
        for (size_t i = 0; i < orders.size(); i++)
            atoms.push_back(mol.addAtom(indigo::ELEM_C));
        for (size_t i = 0; i < orders.size(); i++)
            mol.addBond(atoms[i], atoms[(i + 1) % atoms.size()], orders[i]);
        return atoms.front();
    }

    // Carbons joined in a chain by aromatic bonds, with implicit_h[i] hydrogens on atom i.
    inline int addAromaticChain(Molecule& mol, const std::vector<int>& implicit_h)
    {
        const int first = addChain(mol, std::vector<int>(implicit_h.size() - 1, indigo::BOND_AROMATIC));
        for (size_t i = 0; i < implicit_h.size(); i++)
            mol.setImplicitH(first + static_cast<int>(i), implicit_h[i]);
        return first;
    }

    // CH carbons joined in a ring by aromatic bonds.
    inline int addAromaticRing(Molecule& mol, int size)
    {
        const int first = addRing(mol, std::vector<int>(size, indigo::BOND_AROMATIC));
        for (int i = 0; i < size; i++)
            mol.setImplicitH(first + i, 1);
        return first;
    }

    // Cyclopentadienide: five ring atoms with the charge on the fifth.
    inline int addCyclopentadienide(Molecule& mol)
    {
        const int first = addRing(mol, {indigo::BOND_DOUBLE, indigo::BOND_SINGLE, indigo::BOND_DOUBLE, indigo::BOND_SINGLE, indigo::BOND_SINGLE});
        mol.setAtomCharge(first + 4, -1);
        return first;
    }

    // Three atoms joined by two double bonds, as a ketene, carbon dioxide or diazomethane.
    inline int addHeterocumulene(Molecule& mol, int first_element, int central_element, int last_element)
    {
        const int first = mol.addAtom(first_element);
        const int central = mol.addAtom(central_element);
        const int last = mol.addAtom(last_element);
        mol.addBond(first, central, indigo::BOND_DOUBLE);
        mol.addBond(central, last, indigo::BOND_DOUBLE);
        return first;
    }

    inline void place(Molecule& mol, int atom_idx, float x, float y)
    {
        mol.setAtomXyz(atom_idx, x, y, 0);
        mol.have_xyz = true;
    }

    inline int addGroup(Molecule& mol, const std::vector<int>& atoms)
    {
        const int group_idx = mol.attachment_groups.addGroup();
        mol.attachment_groups.group(group_idx).setAtoms(atoms);
        return group_idx;
    }

    inline int addChargedGroup(Molecule& mol, const std::vector<int>& atoms, int charge)
    {
        const int group_idx = addGroup(mol, atoms);
        mol.attachment_groups.group(group_idx).setCharge(charge);
        return group_idx;
    }

    // A cyclopentadienide delocalised onto its attachment group: CH carbons joined by aromatic bonds, the -1 on
    // the group. Returns the group, whose atoms are numbered on from the first atom added.
    inline int addDelocalisedCyclopentadienide(Molecule& mol)
    {
        const int ring_size = 5;
        const int first = addAromaticRing(mol, ring_size);
        std::vector<int> atoms(ring_size);
        std::iota(atoms.begin(), atoms.end(), first);
        return addChargedGroup(mol, atoms, -1);
    }
}

#endif
