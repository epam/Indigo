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

#ifndef __molecule_delocalizer__
#define __molecule_delocalizer__

#include <vector>

#include "base_c/defs.h"
#include "base_cpp/array.h"
#include "base_cpp/exception.h"

#ifdef _WIN32
#pragma warning(push)
#pragma warning(disable : 4251)
#endif

namespace indigo
{
    class Molecule;

    // Moves the charge and the radical of a pi system between its atoms and the attachment group that holds it.
    class DLLEXPORT MoleculeDelocalizer
    {
    public:
        // Atoms joined by aromatic bonds, with the attachment group that holds all of them, or -1.
        struct AromaticSystem
        {
            std::vector<int> atoms; // ascending
            std::vector<int> bonds; // ascending
            int attachment_group = -1;
        };

        // The systems localize() works on when nothing is selected: atoms joined by aromatic bonds that lie in one
        // attachment group holding no other such system. Changes nothing.
        static std::vector<AromaticSystem> delocalizedSystems(Molecule& mol);

        // Delocalises each wholly selected pi system (an empty selection selects every atom) that lies in one attachment
        // group holding no other pi system and no radical, and returns how many. Throws, changing nothing, on such a
        // system with more than one radical atom or on a selected atom that does not exist.
        static int delocalize(Molecule& mol, const Array<int>& selected_atoms);

        // Localises each wholly selected pi system of aromatic bonds that lies in one attachment group holding no other
        // such system: the charge and the radical of the group go onto its atoms, and the bonds get single, double or
        // triple orders that suit them. Returns how many; throws, changing nothing, when one of them has more than one
        // radical or no such orders.
        static int localize(Molecule& mol, const Array<int>& selected_atoms);

        // The molecules of a reaction as one structure: an error changes nothing in any of them.
        static int delocalize(const std::vector<Molecule*>& molecules);
        static int localize(const std::vector<Molecule*>& molecules);

        DECL_ERROR;
    };
}

#ifdef _WIN32
#pragma warning(pop)
#endif

#endif
