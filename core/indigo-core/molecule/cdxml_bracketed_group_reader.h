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

#ifndef __cdxml_bracketed_group_reader_h__
#define __cdxml_bracketed_group_reader_h__

#include <unordered_map>

namespace indigo
{
    class BaseMolecule;
    class SGroup;
    struct CdxmlBracket;

    // Makes the S-group of a bracketedgroup of CDX or CDXML that is a repeating unit, a copolymer, a component,
    // a mixture or a formulation
    class CdxmlBracketedGroupReader
    {
    public:
        CdxmlBracketedGroupReader(BaseMolecule& molecule, const std::unordered_map<int, int>& atom_idx_by_id,
                                  const std::unordered_map<int, int>& edge_idx_by_bond_id);

        static bool reads(const CdxmlBracket& group);
        int read(const CdxmlBracket& group);

    private:
        void _addAtoms(SGroup& sgroup, const CdxmlBracket& group) const;
        void _addCrossingBonds(SGroup& sgroup, const CdxmlBracket& group) const;
        static void _addBracketPlaceholders(SGroup& sgroup);
        static void _setProperties(SGroup& sgroup, const CdxmlBracket& group);

        BaseMolecule& _molecule;
        const std::unordered_map<int, int>& _atom_idx_by_id;
        const std::unordered_map<int, int>& _edge_idx_by_bond_id;
    };
} // namespace indigo

#endif
