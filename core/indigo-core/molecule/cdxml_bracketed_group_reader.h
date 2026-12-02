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

#include <optional>
#include <unordered_map>
#include <vector>

namespace indigo
{
    class BaseMolecule;
    class SGroup;
    struct CdxmlBracket;
    struct CdxmlBracketGraphic;

    // Makes the S-group of a bracketedgroup of CDX or CDXML that is a repeating unit, a copolymer, a component,
    // a mixture or a formulation. Its brackets and their style come from the bracket graphics of the group, and so do
    // the usage and the repeat pattern when the group itself has none.
    class CdxmlBracketedGroupReader
    {
    public:
        CdxmlBracketedGroupReader(BaseMolecule& molecule, const std::unordered_map<int, int>& atom_idx_by_id,
                                  const std::unordered_map<int, std::vector<int>>& atoms_by_abbreviation_id,
                                  const std::unordered_map<int, int>& edge_idx_by_bond_id, const std::unordered_map<int, CdxmlBracketGraphic>& graphic_by_id);

        bool reads(const CdxmlBracket& group) const;
        // The index of the new S-group; none for a group that names no atom of the molecule
        std::optional<int> read(const CdxmlBracket& group);

    private:
        std::vector<const CdxmlBracketGraphic*> _graphics(const CdxmlBracket& group) const;
        std::optional<int> _usage(const CdxmlBracket& group) const;
        int _repeatPattern(const CdxmlBracket& group) const;

        std::vector<int> _atoms(const CdxmlBracket& group) const;
        void _addCrossingBonds(SGroup& sgroup, const CdxmlBracket& group) const;
        void _addBrackets(SGroup& sgroup, const CdxmlBracket& group) const;
        static void _addBracketPlaceholders(SGroup& sgroup);
        void _setProperties(SGroup& sgroup, const CdxmlBracket& group) const;

        static bool _isPair(const CdxmlBracketGraphic& graphic);
        static int _style(const CdxmlBracketGraphic& graphic);

        BaseMolecule& _molecule;
        const std::unordered_map<int, int>& _atom_idx_by_id;
        const std::unordered_map<int, std::vector<int>>& _atoms_by_abbreviation_id;
        const std::unordered_map<int, int>& _edge_idx_by_bond_id;
        const std::unordered_map<int, CdxmlBracketGraphic>& _graphic_by_id;
    };
} // namespace indigo

#endif
