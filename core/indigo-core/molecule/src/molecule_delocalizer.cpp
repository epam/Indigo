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

#include "molecule/molecule_delocalizer.h"

#include <algorithm>
#include <vector>

#include "molecule/molecule.h"
#include "molecule/molecule_attachment_groups.h"
#include "molecule/molecule_pi_systems.h"

using namespace indigo;

IMPL_ERROR(MoleculeDelocalizer, "molecule delocalizer");

namespace
{
    using PiSystem = MoleculePiSystems::PiSystem;

    // Shown to the user as is.
    constexpr const char* ELECTRON_LOCALISATION_IMPOSSIBLE = "Electron localisation is not possible for this structure.";

    struct AtomHydrogens
    {
        int atom_idx;
        int implicit_h;
    };

    struct Delocalisation
    {
        const PiSystem* system;
        std::vector<AtomHydrogens> hydrogens;
        int radical = 0; // of the one radical atom, or 0
    };

    std::vector<bool> selectionMask(Molecule& mol, const Array<int>& selected_atoms)
    {
        std::vector<bool> is_selected(mol.vertexEnd(), selected_atoms.size() == 0);
        for (int i = 0; i < selected_atoms.size(); i++)
        {
            const int atom_idx = selected_atoms[i];
            if (atom_idx < 0 || atom_idx >= mol.vertexEnd() || !mol.hasVertex(atom_idx))
                throw MoleculeDelocalizer::Error("selected atom %d does not exist", atom_idx);
            is_selected[atom_idx] = true;
        }
        return is_selected;
    }

    bool isWhollySelected(const PiSystem& system, const std::vector<bool>& is_selected)
    {
        return std::all_of(system.atoms.begin(), system.atoms.end(), [&is_selected](int atom_idx) { return is_selected[atom_idx]; });
    }

    bool groupHoldsOnlyThisSystem(const AttachmentGroup& group, int system_idx, const std::vector<int>& system_of_atom)
    {
        return std::all_of(group.atoms().begin(), group.atoms().end(), [&](int atom_idx) {
            const int other_system = system_of_atom[atom_idx];
            return other_system == -1 || other_system == system_idx;
        });
    }

    // False when the hydrogens of an atom are unknown, as on an atom of invalid valence.
    bool planDelocalisation(Molecule& mol, const PiSystem& system, Delocalisation& plan)
    {
        plan.system = &system;
        for (int atom_idx : system.atoms)
        {
            const int implicit_h = mol.getImplicitH_NoThrow(atom_idx, -1);
            if (implicit_h < 0)
                return false;
            plan.hydrogens.push_back({atom_idx, implicit_h});

            const int radical = mol.getAtomRadical_NoThrow(atom_idx, 0);
            if (radical != 0)
                plan.radical = radical;
        }
        return true;
    }

    void moveOntoGroup(Molecule& mol, const Delocalisation& plan)
    {
        const PiSystem& system = *plan.system;

        // Changing a bond order or a charge drops the cached hydrogens and radical of the atom,
        // so the atoms get their own values last.
        for (int bond_idx : system.bonds)
            mol.setBondOrder(bond_idx, BOND_AROMATIC);
        for (const AtomHydrogens& atom : plan.hydrogens)
        {
            mol.setAtomCharge(atom.atom_idx, 0);
            mol.setAtomRadical(atom.atom_idx, 0);
            mol.setImplicitH(atom.atom_idx, atom.implicit_h);
        }

        AttachmentGroup& group = mol.attachment_groups.group(system.attachment_group);
        group.setCharge(group.charge() + system.charge);
        if (plan.radical != 0)
            group.setRadical(plan.radical);
    }
}

int MoleculeDelocalizer::delocalize(Molecule& mol, const Array<int>& selected_atoms)
{
    const std::vector<bool> is_selected = selectionMask(mol, selected_atoms);
    MoleculePiSystems pi_systems(mol);
    const std::vector<PiSystem>& systems = pi_systems.systems();

    std::vector<int> system_of_atom(mol.vertexEnd(), -1);
    for (size_t system_idx = 0; system_idx < systems.size(); system_idx++)
        for (int atom_idx : systems[system_idx].atoms)
            system_of_atom[atom_idx] = static_cast<int>(system_idx);

    std::vector<Delocalisation> plans;
    for (size_t system_idx = 0; system_idx < systems.size(); system_idx++)
    {
        const PiSystem& system = systems[system_idx];
        if (system.attachment_group < 0 || !isWhollySelected(system, is_selected))
            continue;

        const AttachmentGroup& group = mol.attachment_groups.group(system.attachment_group);
        if (group.radical() != 0 || !groupHoldsOnlyThisSystem(group, static_cast<int>(system_idx), system_of_atom))
            continue;

        if (system.radical_atoms > 1)
            throw Error("%s", ELECTRON_LOCALISATION_IMPOSSIBLE);

        Delocalisation plan;
        if (planDelocalisation(mol, system, plan))
            plans.push_back(std::move(plan));
    }

    for (const Delocalisation& plan : plans)
        moveOntoGroup(mol, plan);
    return static_cast<int>(plans.size());
}
