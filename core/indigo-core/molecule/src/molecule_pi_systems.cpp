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

#include "molecule/molecule_pi_systems.h"

#include <algorithm>

#include "base_cpp/exception.h"
#include "molecule/dative_model.h"
#include "molecule/elements.h"
#include "molecule/molecule.h"
#include "molecule/molecule_arom.h"
#include "molecule/molecule_dearom.h"

using namespace indigo;

namespace
{
    constexpr int ELECTRONS_PER_PAIR = 2;

    // An atom with this many double bonds belongs to a pi system on each of them.
    constexpr int DOUBLE_BONDS_OF_A_SHARED_ATOM = 2;

    // Pseudoatoms, R-sites and template atoms have no entry in the electron table.
    bool hasElectronCount(Molecule& mol, int atom_idx)
    {
        return dative::valenceElectrons(mol.getAtomNumber(atom_idx)) > 0;
    }

    int radicalElectrons(Molecule& mol, int atom_idx)
    {
        return Element::radicalElectrons(mol.getAtomRadical_NoThrow(atom_idx, 0));
    }

    bool hasRadical(Molecule& mol, int atom_idx)
    {
        return radicalElectrons(mol, atom_idx) > 0;
    }

    bool isPiBond(int order)
    {
        return order == BOND_DOUBLE || order == BOND_TRIPLE || order == BOND_AROMATIC;
    }

    // Dative, hydrogen and zero-order bonds share no electron pair and connect no pi system.
    bool isSharedPairBond(int order)
    {
        return order > BOND_ZERO && !isNonValenceBond(order);
    }

    // Whether `accepts(bond order, neighbour index)` holds for some bond of the atom.
    template <typename Predicate>
    bool hasBond(Molecule& mol, int atom_idx, Predicate accepts)
    {
        const Vertex& vertex = mol.getVertex(atom_idx);
        for (int i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
            if (accepts(mol.getBondOrder(vertex.neiEdge(i)), vertex.neiVertex(i)))
                return true;
        return false;
    }

    bool hasAromaticBond(Molecule& mol, int atom_idx)
    {
        return hasBond(mol, atom_idx, [](int order, int) { return order == BOND_AROMATIC; });
    }

    bool hasPiBondToCountedAtom(Molecule& mol, int atom_idx)
    {
        return hasBond(mol, atom_idx, [&mol](int order, int neighbour) { return isPiBond(order) && hasElectronCount(mol, neighbour); });
    }

    bool isSharedAtom(Molecule& mol, int atom_idx)
    {
        int double_bonds = 0;
        const Vertex& vertex = mol.getVertex(atom_idx);
        for (int i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
            if (mol.getBondOrder(vertex.neiEdge(i)) == BOND_DOUBLE)
                double_bonds++;
        return double_bonds >= DOUBLE_BONDS_OF_A_SHARED_ATOM;
    }

    size_t countBondsOfOrder(Molecule& mol, const std::vector<int>& bonds, int order)
    {
        return std::count_if(bonds.begin(), bonds.end(), [&mol, order](int bond_idx) { return mol.getBondOrder(bond_idx) == order; });
    }

    // The attachment groups of each atom, ascending: the groups are iterated in index order.
    std::vector<std::vector<int>> groupsOfAtoms(Molecule& mol)
    {
        std::vector<std::vector<int>> groups_of_atom(mol.vertexEnd());
        const MoleculeAttachmentGroups& groups = mol.attachment_groups;
        for (int group_idx = groups.begin(); group_idx != groups.end(); group_idx = groups.next(group_idx))
            for (int atom_idx : groups.group(group_idx).atoms())
                groups_of_atom[atom_idx].push_back(group_idx);
        return groups_of_atom;
    }

    // The first group, in index order, that holds every one of the atoms; -1 when none does. Only the groups of the first
    // atom can, so a system costs its atoms times the groups of its first atom times the logarithm of the groups of an atom.
    int groupHoldingAll(const std::vector<int>& atoms, const std::vector<std::vector<int>>& groups_of_atom)
    {
        const auto is_in_group = [&groups_of_atom](int atom_idx, int group_idx) {
            const std::vector<int>& groups = groups_of_atom[atom_idx];
            return std::binary_search(groups.begin(), groups.end(), group_idx);
        };
        for (int group_idx : groups_of_atom[atoms.front()])
            if (std::all_of(atoms.begin(), atoms.end(), [&](int atom_idx) { return is_in_group(atom_idx, group_idx); }))
                return group_idx;
        return -1;
    }
}

MoleculePiSystems::MoleculePiSystems(Molecule& mol) : _mol(mol)
{
    // A ring the dearomatizer cannot kekulise keeps connectivity 0 for its atoms, and
    // _bondOrders reports such an atom as unknown instead of under-counting its bonds.
    // The generic model, unlike the basic one, also kekulises a ring with an exocyclic double bond, as an aromatic
    // 2-pyridone or caffeine.
    try
    {
        const AromaticityOptions options(AromaticityOptions::GENERIC);
        MoleculeDearomatizer::calculateDearomatizedConnectivity(_mol, options, _kekule_connectivity);
    }
    catch (Exception&)
    {
        _kekule_connectivity.clear();
    }

    _findSystems();
}

const std::vector<MoleculePiSystems::PiSystem>& MoleculePiSystems::systems() const
{
    return _systems;
}

bool MoleculePiSystems::_bringsElectronsOrOrbital(int atom_idx) const
{
    return hasRadical(_mol, atom_idx) || hasLonePair(atom_idx) || hasEmptyOrbital(atom_idx);
}

void MoleculePiSystems::_findSystems()
{
    std::vector<bool> is_core(_mol.vertexEnd(), false);
    for (int i = _mol.vertexBegin(); i != _mol.vertexEnd(); i = _mol.vertexNext(i))
        is_core[i] = hasElectronCount(_mol, i) && hasPiBondToCountedAtom(_mol, i);

    std::vector<bool> is_shared(_mol.vertexEnd(), false);
    for (int i = _mol.vertexBegin(); i != _mol.vertexEnd(); i = _mol.vertexNext(i))
        is_shared[i] = is_core[i] && isSharedAtom(_mol, i);

    // A neighbour joins through a core atom that a system continues through, which a shared atom is not.
    const auto joins_the_core = [&](int order, int neighbour) { return isSharedPairBond(order) && is_core[neighbour] && !is_shared[neighbour]; };
    std::vector<bool> is_member(is_core);
    for (int i = _mol.vertexBegin(); i != _mol.vertexEnd(); i = _mol.vertexNext(i))
        if (!is_core[i] && hasElectronCount(_mol, i) && hasBond(_mol, i, joins_the_core) && _bringsElectronsOrOrbital(i))
            is_member[i] = true;

    std::vector<bool> is_collected(_mol.vertexEnd(), false);
    for (int i = _mol.vertexBegin(); i != _mol.vertexEnd(); i = _mol.vertexNext(i))
        if (is_member[i] && !is_shared[i] && !is_collected[i])
            _systems.push_back(_collectSystem(i, is_member, is_shared, is_collected));

    _collectSystemsOfTwoSharedAtoms(is_shared);

    std::sort(_systems.begin(), _systems.end(), [](const PiSystem& first, const PiSystem& second) { return first.atoms < second.atoms; });
    _assignSharedAtoms(is_shared);
    const std::vector<std::vector<int>> groups_of_atom = groupsOfAtoms(_mol);
    for (PiSystem& system : _systems)
        _describeSystem(system, groups_of_atom);
}

// No walk starts from a shared atom, so a double bond between two of them is a system of its own.
void MoleculePiSystems::_collectSystemsOfTwoSharedAtoms(const std::vector<bool>& is_shared)
{
    for (int bond_idx = _mol.edgeBegin(); bond_idx != _mol.edgeEnd(); bond_idx = _mol.edgeNext(bond_idx))
    {
        const Edge& edge = _mol.getEdge(bond_idx);
        if (_mol.getBondOrder(bond_idx) == BOND_DOUBLE && is_shared[edge.beg] && is_shared[edge.end])
        {
            PiSystem system;
            system.atoms = {std::min(edge.beg, edge.end), std::max(edge.beg, edge.end)};
            system.bonds = {bond_idx};
            _systems.push_back(std::move(system));
        }
    }
}

// Of the systems of a shared atom, all but one hold it as a foreign atom.
void MoleculePiSystems::_assignSharedAtoms(const std::vector<bool>& is_shared)
{
    // The first atom of a system on the canvas other than a given one is its first atom or, when that
    // is the given one, its second: found once per system, so the pass stays linear in the atoms.
    std::vector<FirstAtoms> first_atoms;
    for (const PiSystem& system : _systems)
        first_atoms.push_back(_firstAtomsOnCanvas(system));
    const auto first_other_atom = [&first_atoms](size_t system_idx, int atom_idx) {
        const FirstAtoms& atoms = first_atoms[system_idx];
        return atoms.first != atom_idx ? atoms.first : atoms.second;
    };

    std::vector<int> owner_of_atom(_mol.vertexEnd(), -1);
    for (size_t system_idx = 0; system_idx < _systems.size(); system_idx++)
        for (int atom_idx : _systems[system_idx].atoms)
        {
            if (!is_shared[atom_idx])
                continue;

            int& owner = owner_of_atom[atom_idx];
            if (owner == -1 || _mol.isAtomBeforeOnCanvas(first_other_atom(system_idx, atom_idx), first_other_atom(owner, atom_idx)))
                owner = static_cast<int>(system_idx);
        }

    for (size_t system_idx = 0; system_idx < _systems.size(); system_idx++)
        for (int atom_idx : _systems[system_idx].atoms)
            if (is_shared[atom_idx] && owner_of_atom[atom_idx] != static_cast<int>(system_idx))
                _systems[system_idx].foreign_atoms.push_back(atom_idx);
}

MoleculePiSystems::FirstAtoms MoleculePiSystems::_firstAtomsOnCanvas(const PiSystem& system) const
{
    FirstAtoms atoms;
    for (int atom_idx : system.atoms)
    {
        if (atoms.first == -1 || _mol.isAtomBeforeOnCanvas(atom_idx, atoms.first))
        {
            atoms.second = atoms.first;
            atoms.first = atom_idx;
        }
        else if (atoms.second == -1 || _mol.isAtomBeforeOnCanvas(atom_idx, atoms.second))
            atoms.second = atom_idx;
    }
    return atoms;
}

MoleculePiSystems::PiSystem MoleculePiSystems::_collectSystem(int start_atom, const std::vector<bool>& is_member, const std::vector<bool>& is_shared,
                                                              std::vector<bool>& is_collected) const
{
    PiSystem system;
    system.atoms.push_back(start_atom);
    is_collected[start_atom] = true;

    for (size_t next = 0; next < system.atoms.size(); next++)
    {
        const int atom_idx = system.atoms[next];
        if (is_shared[atom_idx])
            continue;

        const Vertex& vertex = _mol.getVertex(atom_idx);
        for (int i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
        {
            const int neighbour = vertex.neiVertex(i);
            const int order = _mol.getBondOrder(vertex.neiEdge(i));
            if (!is_member[neighbour] || !isSharedPairBond(order))
                continue;

            // A shared atom is entered by a double bond only, and that bond is met from this end alone.
            if (is_shared[neighbour])
            {
                if (order == BOND_DOUBLE)
                {
                    system.bonds.push_back(vertex.neiEdge(i));
                    system.atoms.push_back(neighbour);
                }
                continue;
            }

            // Each bond is met from both ends; it is taken from the end with the lower index.
            if (atom_idx < neighbour)
                system.bonds.push_back(vertex.neiEdge(i));
            if (!is_collected[neighbour])
            {
                is_collected[neighbour] = true;
                system.atoms.push_back(neighbour);
            }
        }
    }

    // A shared atom that closes a ring of the system is entered by both of its double bonds.
    std::sort(system.atoms.begin(), system.atoms.end());
    system.atoms.erase(std::unique(system.atoms.begin(), system.atoms.end()), system.atoms.end());
    std::sort(system.bonds.begin(), system.bonds.end());
    return system;
}

void MoleculePiSystems::_describeSystem(PiSystem& system, const std::vector<std::vector<int>>& groups_of_atom) const
{
    for (int atom_idx : system.atoms)
    {
        if (std::binary_search(system.foreign_atoms.begin(), system.foreign_atoms.end(), atom_idx))
            continue;

        system.charge += _mol.getAtomCharge(atom_idx);
        if (hasRadical(_mol, atom_idx))
            system.radical_atoms++;
    }

    system.has_triple_bond = countBondsOfOrder(_mol, system.bonds, BOND_TRIPLE) > 0;
    system.delocalised = !system.bonds.empty() && countBondsOfOrder(_mol, system.bonds, BOND_AROMATIC) == system.bonds.size();
    system.attachment_group = groupHoldingAll(system.atoms, groups_of_atom);
}

std::optional<int> MoleculePiSystems::_bondOrders(int atom_idx) const
{
    if (!hasAromaticBond(_mol, atom_idx))
    {
        const int connectivity = _mol.getAtomConnectivity_NoThrow(atom_idx, -1);
        if (connectivity < 0)
            return std::nullopt;
        return connectivity;
    }

    const int kekule_connectivity = _kekuleConnectivity(atom_idx);
    if (kekule_connectivity == 0)
        return std::nullopt;

    const std::optional<int> implicit_h = implicitHydrogens(atom_idx);
    if (!implicit_h)
        return std::nullopt;
    return kekule_connectivity + *implicit_h;
}

int MoleculePiSystems::_kekuleConnectivity(int atom_idx) const
{
    return atom_idx < _kekule_connectivity.size() ? _kekule_connectivity[atom_idx] : 0;
}

std::optional<int> MoleculePiSystems::implicitHydrogens(int atom_idx) const
{
    int implicit_h = _mol.getImplicitH_NoThrow(atom_idx, -1);
    const int kekule_connectivity = _kekuleConnectivity(atom_idx);
    if (implicit_h < 0 && kekule_connectivity > 0)
        implicit_h = _mol.calcImplicitHForConnectivity(atom_idx, kekule_connectivity);
    if (implicit_h < 0)
        return std::nullopt;
    return implicit_h;
}

std::optional<int> MoleculePiSystems::remainingElectrons(int atom_idx) const
{
    if (!hasElectronCount(_mol, atom_idx))
        return std::nullopt;

    const std::optional<int> bond_orders = _bondOrders(atom_idx);
    if (!bond_orders)
        return std::nullopt;

    const int donor_bonds = dative::bondBalance(_mol, atom_idx).donor;
    return dative::valenceElectrons(_mol.getAtomNumber(atom_idx)) - _mol.getAtomCharge(atom_idx) - *bond_orders - radicalElectrons(_mol, atom_idx) -
           ELECTRONS_PER_PAIR * donor_bonds;
}

bool MoleculePiSystems::hasLonePair(int atom_idx) const
{
    const std::optional<int> electrons = remainingElectrons(atom_idx);
    return electrons && *electrons >= ELECTRONS_PER_PAIR;
}

bool MoleculePiSystems::hasEmptyOrbital(int atom_idx) const
{
    const int element = _mol.getAtomNumber(atom_idx);
    if (!hasElectronCount(_mol, atom_idx) || isTransitionMetal(element))
        return false;

    const std::optional<int> bond_orders = _bondOrders(atom_idx);
    if (!bond_orders)
        return false;

    // A donated lone pair is still counted among the lone pairs of the donor, so only the
    // orbitals taken by accepted pairs are subtracted on top.
    const int vacant =
        BaseMolecule::getVacantPiOrbitals(Element::group(element), _mol.getAtomCharge(atom_idx), radicalElectrons(_mol, atom_idx), *bond_orders, nullptr);
    return vacant - dative::bondBalance(_mol, atom_idx).acceptor > 0;
}
