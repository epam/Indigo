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
#include <optional>
#include <vector>

#include "molecule/molecule.h"
#include "molecule/molecule_attachment_groups.h"
#include "molecule/molecule_pi_systems.h"

using namespace indigo;

IMPL_ERROR(MoleculeDelocalizer, "molecule delocalizer");

namespace
{
    using PiSystem = MoleculePiSystems::PiSystem;

    // The user reads this text after the prefix of MoleculeDelocalizer::Error.
    constexpr const char* ELECTRON_LOCALISATION_IMPOSSIBLE = "Electron localisation is not possible for this structure.";

    struct AtomHydrogens
    {
        int atom_idx;
        int implicit_h;
    };

    struct AtomState
    {
        int atom_idx;
        int charge;
        int radical;
        int implicit_h;
    };

    struct Delocalisation
    {
        const PiSystem* system;
        std::vector<AtomHydrogens> atoms; // the hydrogen count each atom of the system keeps
        int radical = 0;                  // of the one radical atom the system counts, or 0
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

    bool hasAtom(const std::vector<int>& ascending_atoms, int atom_idx)
    {
        return std::binary_search(ascending_atoms.begin(), ascending_atoms.end(), atom_idx);
    }

    // How many atoms of pi systems each attachment group holds, by group index.
    std::vector<size_t> systemAtomsOfGroups(Molecule& mol, const std::vector<PiSystem>& systems)
    {
        std::vector<bool> is_in_a_system(mol.vertexEnd(), false);
        for (const PiSystem& system : systems)
            for (int atom_idx : system.atoms)
                is_in_a_system[atom_idx] = true;

        const MoleculeAttachmentGroups& groups = mol.attachment_groups;
        std::vector<size_t> system_atoms_of_group(groups.end(), 0);
        for (int group_idx = groups.begin(); group_idx != groups.end(); group_idx = groups.next(group_idx))
        {
            const std::vector<int>& atoms = groups.group(group_idx).atoms();
            system_atoms_of_group[group_idx] =
                static_cast<size_t>(std::count_if(atoms.begin(), atoms.end(), [&is_in_a_system](int atom_idx) { return is_in_a_system[atom_idx]; }));
        }
        return system_atoms_of_group;
    }

    // One group holds one pi system: of another system it may hold only an atom the two share. The group holds every atom
    // of the system, each once, so it holds an atom of another system exactly when it holds more atoms of systems.
    bool groupHoldsOnlyThisSystem(size_t system_atoms_of_group, const PiSystem& system)
    {
        return system_atoms_of_group == system.atoms.size();
    }

    // False when the hydrogens of an atom are unknown, as on an atom of invalid valence.
    bool planDelocalisation(Molecule& mol, const MoleculePiSystems& pi_systems, const PiSystem& system, Delocalisation& plan)
    {
        plan.system = &system;
        for (int atom_idx : system.atoms)
        {
            const std::optional<int> implicit_h = pi_systems.implicitHydrogens(atom_idx);
            if (!implicit_h)
                return false;
            plan.atoms.push_back({atom_idx, *implicit_h});

            // The radical of a foreign atom is the other system's.
            const int radical = mol.getAtomRadical_NoThrow(atom_idx, 0);
            if (radical != 0 && !hasAtom(system.foreign_atoms, atom_idx))
                plan.radical = radical;
        }
        return true;
    }

    void moveOntoGroup(Molecule& mol, const Delocalisation& plan)
    {
        const PiSystem& system = *plan.system;

        // A foreign atom keeps the charge and the radical it has when the plan is applied, not when it was made: when both
        // systems of the atom are delocalised, the one that counts them may have moved them onto its group already.
        std::vector<AtomState> atoms;
        for (const AtomHydrogens& atom : plan.atoms)
        {
            const bool is_foreign = hasAtom(system.foreign_atoms, atom.atom_idx);
            const int charge = is_foreign ? mol.getAtomCharge(atom.atom_idx) : 0;
            const int radical = is_foreign ? mol.getAtomRadical_NoThrow(atom.atom_idx, 0) : 0;
            atoms.push_back({atom.atom_idx, charge, radical, atom.implicit_h});
        }

        // Changing a bond order or a charge drops the cached hydrogens and radical of the atom,
        // so the atoms get their own values last.
        for (int bond_idx : system.bonds)
            mol.setBondOrder(bond_idx, BOND_AROMATIC);
        for (const AtomState& atom : atoms)
        {
            mol.setAtomCharge(atom.atom_idx, atom.charge);
            mol.setAtomRadical(atom.atom_idx, atom.radical);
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

    const std::vector<size_t> system_atoms_of_group = systemAtomsOfGroups(mol, systems);
    std::vector<Delocalisation> plans;
    for (const PiSystem& system : systems)
    {
        if (system.attachment_group < 0 || !isWhollySelected(system, is_selected))
            continue;

        const AttachmentGroup& group = mol.attachment_groups.group(system.attachment_group);
        if (group.radical() != 0 || !groupHoldsOnlyThisSystem(system_atoms_of_group[system.attachment_group], system))
            continue;

        if (system.radical_atoms > 1)
            throw Error("%s", ELECTRON_LOCALISATION_IMPOSSIBLE);

        Delocalisation plan;
        if (planDelocalisation(mol, pi_systems, system, plan))
            plans.push_back(std::move(plan));
    }

    for (const Delocalisation& plan : plans)
        moveOntoGroup(mol, plan);
    return static_cast<int>(plans.size());
}
