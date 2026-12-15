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
#include <cstdlib>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

#include "graph/filter.h"
#include "graph/graph_decomposer.h"
#include "molecule/elements.h"
#include "molecule/molecule.h"
#include "molecule/molecule_attachment_groups.h"
#include "molecule/molecule_electronegativity_order.h"
#include "molecule/molecule_pi_systems.h"

using namespace indigo;

IMPL_ERROR(MoleculeDelocalizer, "molecule delocalizer");

namespace
{
    using PiSystem = MoleculePiSystems::PiSystem;

    // The user reads this text after the prefix of MoleculeDelocalizer::Error.
    constexpr const char* ELECTRON_LOCALISATION_IMPOSSIBLE = "Electron localisation is not possible for this structure.";

    // A triple bond: a single bond and two pi bonds.
    constexpr int MAX_PI_BONDS = 2;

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

    struct BondOrder
    {
        int bond_idx;
        int order;
    };

    // Changing a bond order or a charge drops the cached hydrogens and radical of the atom, so the
    // bonds are written first and every atom gets its own hydrogen count last.
    void rewrite(Molecule& mol, const std::vector<BondOrder>& bonds, const std::vector<AtomState>& atoms)
    {
        for (const BondOrder& bond : bonds)
            mol.setBondOrder(bond.bond_idx, bond.order);
        for (const AtomState& atom : atoms)
        {
            mol.setAtomCharge(atom.atom_idx, atom.charge);
            mol.setAtomRadical(atom.atom_idx, atom.radical);
            mol.setImplicitH(atom.atom_idx, atom.implicit_h);
        }
    }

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

    bool isWhollySelected(const std::vector<int>& atoms, const std::vector<bool>& is_selected)
    {
        return std::all_of(atoms.begin(), atoms.end(), [&is_selected](int atom_idx) { return is_selected[atom_idx]; });
    }

    bool hasAtom(const std::vector<int>& ascending_atoms, int atom_idx)
    {
        return std::binary_search(ascending_atoms.begin(), ascending_atoms.end(), atom_idx);
    }

    // How many atoms of the systems each attachment group holds, by group index.
    template <typename System>
    std::vector<size_t> systemAtomsOfGroups(Molecule& mol, const std::vector<System>& systems)
    {
        std::vector<bool> is_in_a_system(mol.vertexEnd(), false);
        for (const System& system : systems)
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

    // One group holds one system: of another system it may hold only an atom the two share. The group holds every atom
    // of the system, each once, so it holds an atom of another system exactly when it holds more atoms of systems.
    template <typename System>
    bool groupHoldsOnlyThisSystem(size_t system_atoms_of_group, const System& system)
    {
        return system_atoms_of_group == system.atoms.size();
    }

    // The systems that are wholly selected and lie in an attachment group holding no other system.
    template <typename System>
    std::vector<size_t> systemsInTheirOwnGroup(Molecule& mol, const std::vector<System>& systems, const std::vector<bool>& is_selected)
    {
        const std::vector<size_t> system_atoms_of_group = systemAtomsOfGroups(mol, systems);
        std::vector<size_t> found;
        for (size_t system_idx = 0; system_idx < systems.size(); system_idx++)
        {
            const System& system = systems[system_idx];
            if (system.attachment_group >= 0 && isWhollySelected(system.atoms, is_selected) &&
                groupHoldsOnlyThisSystem(system_atoms_of_group[system.attachment_group], system))
                found.push_back(system_idx);
        }
        return found;
    }

    struct Delocalisation
    {
        const PiSystem* system;
        std::vector<AtomHydrogens> atoms; // the hydrogen count each atom of the system keeps
        int radical = 0;                  // of the one radical atom the system counts, or 0
    };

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

        std::vector<BondOrder> bonds;
        for (int bond_idx : system.bonds)
            bonds.push_back({bond_idx, BOND_AROMATIC});
        rewrite(mol, bonds, atoms);

        AttachmentGroup& group = mol.attachment_groups.group(system.attachment_group);
        group.setCharge(group.charge() + system.charge);
        if (plan.radical != 0)
            group.setRadical(plan.radical);
    }

    // Atoms joined by aromatic bonds, with the attachment group that holds all of them, or -1.
    struct AromaticSystem
    {
        std::vector<int> atoms; // ascending
        std::vector<int> bonds; // ascending
        int attachment_group = -1;
    };

    std::vector<AromaticSystem> findAromaticSystems(Molecule& mol)
    {
        Array<int> is_aromatic_atom, is_aromatic_bond;
        is_aromatic_atom.clear_resize(mol.vertexEnd());
        is_aromatic_atom.zerofill();
        is_aromatic_bond.clear_resize(mol.edgeEnd());
        is_aromatic_bond.zerofill();
        for (int bond_idx = mol.edgeBegin(); bond_idx != mol.edgeEnd(); bond_idx = mol.edgeNext(bond_idx))
            if (mol.getBondOrder(bond_idx) == BOND_AROMATIC)
            {
                is_aromatic_bond[bond_idx] = 1;
                is_aromatic_atom[mol.getEdge(bond_idx).beg] = 1;
                is_aromatic_atom[mol.getEdge(bond_idx).end] = 1;
            }

        GraphDecomposer decomposer(mol);
        const Filter atom_filter(is_aromatic_atom.ptr(), Filter::EQ, 1);
        const Filter bond_filter(is_aromatic_bond.ptr(), Filter::EQ, 1);
        std::vector<AromaticSystem> systems(decomposer.decompose(&atom_filter, &bond_filter));

        for (int atom_idx = mol.vertexBegin(); atom_idx != mol.vertexEnd(); atom_idx = mol.vertexNext(atom_idx))
            if (is_aromatic_atom[atom_idx])
                systems[decomposer.getComponent(atom_idx)].atoms.push_back(atom_idx);
        for (int bond_idx = mol.edgeBegin(); bond_idx != mol.edgeEnd(); bond_idx = mol.edgeNext(bond_idx))
            if (is_aromatic_bond[bond_idx])
                systems[decomposer.getComponent(mol.getEdge(bond_idx).beg)].bonds.push_back(bond_idx);
        const AttachmentGroupsOfAtoms groups_of_atoms(mol.attachment_groups, mol.vertexEnd());
        for (AromaticSystem& system : systems)
            system.attachment_group = groups_of_atoms.groupHoldingAll(system.atoms);
        return systems;
    }

    // Bit k is set when the atom, with this charge and radical and its hydrogens fixed, takes k pi bonds.
    int allowedPiBonds(Molecule& mol, int atom_idx, int charge, int radical, int sigma_connectivity, int implicit_h)
    {
        int allowed = 0;
        for (int pi_bonds = 0; pi_bonds <= MAX_PI_BONDS; pi_bonds++)
        {
            int valence = 0, hydrogens = 0;
            if (Element::calcValence(mol.getAtomNumber(atom_idx), charge, radical, sigma_connectivity + pi_bonds, valence, hydrogens, false, nullptr,
                                     mol.getValenceMode()) &&
                hydrogens == implicit_h)
                allowed |= 1 << pi_bonds;
        }
        return allowed;
    }

    // Pi bonds (0 to MAX_PI_BONDS) for every bond between the atoms of a system, so that each atom
    // takes a number of them it allows; a depth-first search over the bonds.
    class PiBondSearch
    {
    public:
        PiBondSearch(const std::vector<std::pair<int, int>>& bond_atoms, const std::vector<int>& allowed)
            : _bond_atoms(bond_atoms), _allowed(allowed), _taken(allowed.size(), 0), _bonds_left(allowed.size(), 0), _pi_bonds(bond_atoms.size(), 0)
        {
            for (const auto& [first, second] : _bond_atoms)
            {
                _bonds_left[first]++;
                _bonds_left[second]++;
            }
        }

        // Pi bonds per bond in the order of bond_atoms, or empty when no arrangement exists.
        std::optional<std::vector<int>> run()
        {
            if (_assign(0))
                return _pi_bonds;
            return std::nullopt;
        }

    private:
        bool _canStillFit(int atom) const
        {
            if (_bonds_left[atom] == 0)
                return (_allowed[atom] >> _taken[atom]) & 1;
            const int reachable_max = _taken[atom] + MAX_PI_BONDS * _bonds_left[atom];
            for (int pi_bonds = _taken[atom]; pi_bonds <= std::min(reachable_max, MAX_PI_BONDS); pi_bonds++)
                if ((_allowed[atom] >> pi_bonds) & 1)
                    return true;
            return false;
        }

        bool _assign(size_t bond)
        {
            if (bond == _bond_atoms.size())
                return true;

            const auto [first, second] = _bond_atoms[bond];
            _bonds_left[first]--;
            _bonds_left[second]--;
            for (int pi_bonds = 0; pi_bonds <= MAX_PI_BONDS; pi_bonds++)
            {
                _taken[first] += pi_bonds;
                _taken[second] += pi_bonds;
                if (_canStillFit(first) && _canStillFit(second) && _assign(bond + 1))
                {
                    _pi_bonds[bond] = pi_bonds;
                    return true;
                }
                _taken[first] -= pi_bonds;
                _taken[second] -= pi_bonds;
            }
            _bonds_left[first]++;
            _bonds_left[second]++;
            return false;
        }

        const std::vector<std::pair<int, int>>& _bond_atoms;
        const std::vector<int>& _allowed;
        std::vector<int> _taken;
        std::vector<int> _bonds_left;
        std::vector<int> _pi_bonds;
    };

    struct Localisation
    {
        const AromaticSystem* system;
        std::vector<BondOrder> bonds;
        std::vector<AtomState> atoms;
    };

    // Places the charge units and the radical of the group on atoms and looks for bond orders that suit them.
    class LocalisationSearch
    {
    public:
        LocalisationSearch(Molecule& mol, const AromaticSystem& system) : _mol(mol), _system(system)
        {
            std::vector<bool> is_system_bond(mol.edgeEnd(), false);
            for (int bond_idx : system.bonds)
                is_system_bond[bond_idx] = true;

            for (size_t local = 0; local < system.atoms.size(); local++)
            {
                const int atom_idx = system.atoms[local];
                _local_of_atom[atom_idx] = static_cast<int>(local);
                _implicit_h.push_back(mol.getImplicitH_NoThrow(atom_idx, -1));
                _own_charge.push_back(mol.getAtomCharge(atom_idx));
                _own_radical.push_back(mol.getAtomRadical_NoThrow(atom_idx, 0));
                _sigma_connectivity.push_back(_sigmaConnectivity(atom_idx, is_system_bond));
            }
            for (int bond_idx : system.bonds)
            {
                const Edge& edge = mol.getEdge(bond_idx);
                _bond_atoms.emplace_back(_local_of_atom[edge.beg], _local_of_atom[edge.end]);
            }
        }

        bool run(Localisation& plan)
        {
            if (std::any_of(_implicit_h.begin(), _implicit_h.end(), [](int implicit_h) { return implicit_h < 0; }))
                return false;

            const AttachmentGroup& group = _mol.attachment_groups.group(_system.attachment_group);
            const int charge_units = std::abs(group.charge());
            const int charge_unit = group.charge() < 0 ? -1 : 1;
            if (charge_units > static_cast<int>(_system.atoms.size()))
                return false;

            // A negative charge and a radical go to the most electronegative atom first, a positive charge to the least.
            const std::vector<int> charge_candidates = orderByElectronegativity(_mol, _system.atoms, charge_unit < 0);
            const std::vector<int> radical_candidates = orderByElectronegativity(_mol, _system.atoms, true);

            // Combinations of charge_units candidates, in candidate order.
            std::vector<int> chosen(charge_units);
            for (int i = 0; i < charge_units; i++)
                chosen[i] = i;
            while (true)
            {
                std::vector<int> charges(_own_charge);
                std::vector<bool> takes_a_charge(_system.atoms.size(), false);
                for (int position : chosen)
                {
                    const int local = _local_of_atom.at(charge_candidates[position]);
                    charges[local] += charge_unit;
                    takes_a_charge[local] = true;
                }

                if (_tryRadicals(charges, takes_a_charge, group.radical(), radical_candidates, plan))
                    return true;
                if (!_nextCombination(chosen, static_cast<int>(charge_candidates.size())))
                    return false;
            }
        }

    private:
        int _sigmaConnectivity(int atom_idx, const std::vector<bool>& is_system_bond) const
        {
            int connectivity = 0;
            const Vertex& vertex = _mol.getVertex(atom_idx);
            for (int i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
            {
                const int bond_idx = vertex.neiEdge(i);
                const int order = _mol.getBondOrder(bond_idx);
                if (is_system_bond[bond_idx])
                    connectivity += BOND_SINGLE;
                else if (order > BOND_ZERO && !isNonValenceBond(order))
                    connectivity += order;
            }
            return connectivity;
        }

        static bool _nextCombination(std::vector<int>& chosen, int candidates)
        {
            const int size = static_cast<int>(chosen.size());
            for (int i = size - 1; i >= 0; i--)
                if (chosen[i] < candidates - size + i)
                {
                    chosen[i]++;
                    for (int j = i + 1; j < size; j++)
                        chosen[j] = chosen[j - 1] + 1;
                    return true;
                }
            return false;
        }

        // The radical goes to an atom that takes no charge unit of the group.
        bool _tryRadicals(const std::vector<int>& charges, const std::vector<bool>& takes_a_charge, int radical, const std::vector<int>& radical_candidates,
                          Localisation& plan) const
        {
            if (radical == 0)
                return _tryArrangement(charges, -1, 0, plan);
            for (int atom_idx : radical_candidates)
            {
                const int local = _local_of_atom.at(atom_idx);
                if (!takes_a_charge[local] && _tryArrangement(charges, local, radical, plan))
                    return true;
            }
            return false;
        }

        int _radicalOf(int local, int radical_local, int radical) const
        {
            return local == radical_local ? radical : _own_radical[local];
        }

        bool _tryArrangement(const std::vector<int>& charges, int radical_local, int radical, Localisation& plan) const
        {
            std::vector<int> allowed;
            for (size_t local = 0; local < _system.atoms.size(); local++)
            {
                allowed.push_back(allowedPiBonds(_mol, _system.atoms[local], charges[local], _radicalOf(static_cast<int>(local), radical_local, radical),
                                                 _sigma_connectivity[local], _implicit_h[local]));
                if (allowed.back() == 0)
                    return false;
            }

            const std::optional<std::vector<int>> pi_bonds = PiBondSearch(_bond_atoms, allowed).run();
            if (!pi_bonds)
                return false;

            plan.system = &_system;
            plan.bonds.clear();
            for (size_t i = 0; i < _system.bonds.size(); i++)
                plan.bonds.push_back({_system.bonds[i], BOND_SINGLE + (*pi_bonds)[i]});
            plan.atoms.clear();
            for (size_t local = 0; local < _system.atoms.size(); local++)
                plan.atoms.push_back({_system.atoms[local], charges[local], _radicalOf(static_cast<int>(local), radical_local, radical), _implicit_h[local]});
            return true;
        }

        Molecule& _mol;
        const AromaticSystem& _system;
        std::unordered_map<int, int> _local_of_atom;
        std::vector<int> _implicit_h;
        std::vector<int> _own_charge;
        std::vector<int> _own_radical;
        std::vector<int> _sigma_connectivity;
        std::vector<std::pair<int, int>> _bond_atoms;
    };

    void moveOntoAtoms(Molecule& mol, const Localisation& plan)
    {
        rewrite(mol, plan.bonds, plan.atoms);
        AttachmentGroup& group = mol.attachment_groups.group(plan.system->attachment_group);
        group.setCharge(0);
        group.setRadical(0);
    }
}

int MoleculeDelocalizer::delocalize(Molecule& mol, const Array<int>& selected_atoms)
{
    const std::vector<bool> is_selected = selectionMask(mol, selected_atoms);
    MoleculePiSystems pi_systems(mol);
    const std::vector<PiSystem>& systems = pi_systems.systems();

    std::vector<Delocalisation> plans;
    for (size_t system_idx : systemsInTheirOwnGroup(mol, systems, is_selected))
    {
        const PiSystem& system = systems[system_idx];
        if (mol.attachment_groups.group(system.attachment_group).radical() != 0)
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

int MoleculeDelocalizer::localize(Molecule& mol, const Array<int>& selected_atoms)
{
    const std::vector<bool> is_selected = selectionMask(mol, selected_atoms);
    const std::vector<AromaticSystem> systems = findAromaticSystems(mol);
    const std::vector<size_t> delocalised = systemsInTheirOwnGroup(mol, systems, is_selected);

    std::vector<Localisation> plans;
    for (size_t system_idx : delocalised)
    {
        Localisation plan;
        if (LocalisationSearch(mol, systems[system_idx]).run(plan))
            plans.push_back(std::move(plan));
    }

    if (!delocalised.empty() && plans.empty())
        throw Error("%s", ELECTRON_LOCALISATION_IMPOSSIBLE);

    for (const Localisation& plan : plans)
        moveOntoAtoms(mol, plan);
    return static_cast<int>(plans.size());
}
