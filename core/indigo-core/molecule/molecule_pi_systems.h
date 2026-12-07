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

#include "base_c/defs.h"
#include "base_cpp/array.h"

#ifdef _WIN32
#pragma warning(push)
#pragma warning(disable : 4251)
#endif

namespace indigo
{
    class Molecule;

    // Electron counts that decide whether an atom takes part in a pi system.
    // A snapshot of the molecule taken at construction: an edit invalidates it.
    class DLLEXPORT MoleculePiSystems
    {
    public:
        explicit MoleculePiSystems(Molecule& mol);

        // Valence electrons less the charge, the bond orders with implicit hydrogens, the radical electrons and the donated
        // pairs. Empty for a pseudoatom, an R-site, a template atom and an aromatic atom of a ring with no Kekule structure.
        std::optional<int> remainingElectrons(int atom_idx) const;

        bool hasLonePair(int atom_idx) const;

        // A valence orbital of a main-group atom left free by its bonds, lone pairs, unpaired
        // electrons and accepted dative bonds. A d- or f-block atom never has one here.
        bool hasEmptyOrbital(int atom_idx) const;

    private:
        // Including implicit hydrogens, an aromatic bond at its Kekule order; empty when unknown.
        std::optional<int> _bondOrders(int atom_idx) const;

        Molecule& _mol;
        Array<int> _kekule_connectivity;
    };
}

#ifdef _WIN32
#pragma warning(pop)
#endif

#endif
