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

#ifndef __molecule_pi_systems__
#define __molecule_pi_systems__

#include <optional>
#include <vector>

#include "base_c/defs.h"
#include "base_cpp/array.h"

#ifdef _WIN32
#pragma warning(push)
#pragma warning(disable : 4251)
#endif

namespace indigo
{
    class AttachmentGroupsOfAtoms;
    class Molecule;

    // Pi systems of a molecule and the electron counts of its atoms that decide membership.
    // A snapshot of the molecule taken at construction: an edit invalidates it.
    class DLLEXPORT MoleculePiSystems
    {
    public:
        // Atoms with a double, triple or aromatic bond, joined by their neighbours that bring a
        // radical, a lone pair or an empty orbital, and connected through one another. An atom with two
        // double bonds interrupts a system: it belongs to the system on each of its double bonds, no
        // system continues through it, and its other neighbours are not joined through it.
        struct PiSystem
        {
            std::vector<int> atoms; // ascending
            std::vector<int> bonds; // ascending, the bonds that connect the atoms of the system
            // Atoms shared with another system that counts their charge and radical: of the systems of
            // such an atom the one whose first other atom on the canvas (BaseMolecule::isAtomBeforeOnCanvas) comes first.
            std::vector<int> foreign_atoms; // ascending
            int attachment_group = -1;      // the first group that holds every atom of the system, or -1
            int charge = 0;                 // without the foreign atoms
            int radical_atoms = 0;          // without the foreign atoms
            bool has_triple_bond = false;
            bool delocalised = false; // the system has bonds, and every one is aromatic
        };

        explicit MoleculePiSystems(Molecule& mol);

        // Ordered by their atoms: by the lowest atom index, then the next one.
        const std::vector<PiSystem>& systems() const;

        // Valence electrons less the charge, the bond orders with implicit hydrogens, the radical electrons and the donated
        // pairs. Empty for a pseudoatom, an R-site, a template atom and an aromatic atom of a ring with no Kekule structure.
        std::optional<int> remainingElectrons(int atom_idx) const;

        // The same count before the bonds are taken off, for an atom given another charge and radical than it has:
        // the remaining electrons are these less the bond orders.
        static int electronsBeforeBonds(Molecule& mol, int atom_idx, int charge, int radical);

        bool hasLonePair(int atom_idx) const;

        // A valence orbital of a main-group atom left free by its bonds, lone pairs, unpaired
        // electrons and accepted dative bonds. A d- or f-block atom never has one here.
        bool hasEmptyOrbital(int atom_idx) const;

        // Implicit hydrogens; those of an aromatic atom whose degree does not tell them, as the nitrogen of pyridine, follow
        // from the Kekule structure of its ring. Empty when unknown: an invalid valence, or such an atom in a ring with no
        // Kekule structure.
        std::optional<int> implicitHydrogens(int atom_idx) const;

    private:
        // The first two atoms of a system in the order of BaseMolecule::isAtomBeforeOnCanvas; -1 for an atom it has not.
        struct FirstAtoms
        {
            int first = -1;
            int second = -1;
        };

        // Including implicit hydrogens, an aromatic bond at its Kekule order; empty when unknown.
        std::optional<int> _bondOrders(int atom_idx) const;
        // Connectivity of an aromatic atom in the Kekule structure of its ring; 0 for any other atom and when the ring has none.
        int _kekuleConnectivity(int atom_idx) const;

        bool _bringsElectronsOrOrbital(int atom_idx) const;
        void _findSystems();
        PiSystem _collectSystem(int start_atom, const std::vector<bool>& is_member, const std::vector<bool>& is_shared, std::vector<bool>& is_collected) const;
        void _collectSystemsOfTwoSharedAtoms(const std::vector<bool>& is_shared);
        void _assignSharedAtoms(const std::vector<bool>& is_shared);
        FirstAtoms _firstAtomsOnCanvas(const PiSystem& system) const;
        void _describeSystem(PiSystem& system, const AttachmentGroupsOfAtoms& groups_of_atoms) const;

        Molecule& _mol;
        Array<int> _kekule_connectivity;
        std::vector<PiSystem> _systems;
    };
}

#ifdef _WIN32
#pragma warning(pop)
#endif

#endif
