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

    // Pseudoatoms, R-sites and template atoms have no entry in the electron table.
    bool hasElectronCount(Molecule& mol, int atom_idx)
    {
        return dative::valenceElectrons(mol.getAtomNumber(atom_idx)) > 0;
    }

    int radicalElectrons(Molecule& mol, int atom_idx)
    {
        return Element::radicalElectrons(mol.getAtomRadical_NoThrow(atom_idx, 0));
    }

    bool hasAromaticBond(Molecule& mol, int atom_idx)
    {
        const Vertex& vertex = mol.getVertex(atom_idx);
        for (int i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
            if (mol.getBondOrder(vertex.neiEdge(i)) == BOND_AROMATIC)
                return true;
        return false;
    }
}

MoleculePiSystems::MoleculePiSystems(Molecule& mol) : _mol(mol)
{
    // A ring the dearomatizer cannot kekulise keeps connectivity 0 for its atoms, and
    // _bondOrders reports such an atom as unknown instead of under-counting its bonds.
    try
    {
        AromaticityOptions options;
        MoleculeDearomatizer::calculateDearomatizedConnectivity(_mol, options, _kekule_connectivity);
    }
    catch (Exception&)
    {
        _kekule_connectivity.clear();
    }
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

    const int kekule_connectivity = atom_idx < _kekule_connectivity.size() ? _kekule_connectivity[atom_idx] : 0;
    const int implicit_h = _mol.getImplicitH_NoThrow(atom_idx, -1);
    if (kekule_connectivity == 0 || implicit_h < 0)
        return std::nullopt;
    return kekule_connectivity + implicit_h;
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
