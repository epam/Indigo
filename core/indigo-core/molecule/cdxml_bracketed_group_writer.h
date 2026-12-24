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

#ifndef __cdxml_bracketed_group_writer_h__
#define __cdxml_bracketed_group_writer_h__

#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "math/algebra.h"
#include "molecule/sgroup_brackets.h"

namespace tinyxml2
{
    class XMLElement;
}

namespace indigo
{
    class BaseMolecule;
    class SGroup;

    // Writes the repeating units, copolymers, components, mixtures and formulations of one molecule to CDXML: a bracket
    // graphic for every bracket, then a bracketedgroup for every group. A group holds the groups nested in it and
    // a bracketattachment with the crossing bonds for each of its brackets; its closing bracket carries its label.
    class CdxmlBracketedGroupWriter
    {
    public:
        // `atom_ids` and `bond_ids` are the ids the atoms and the bonds are written under. A point p of the molecule
        // stands on the page at ((p.x + offset.x) * scale, -(p.y + offset.y) * scale). `last_id` is the last id
        // used in the document and is moved on.
        CdxmlBracketedGroupWriter(BaseMolecule& molecule, const std::map<int, int>& atom_ids, const std::map<int, int>& bond_ids, const Vec2f& offset,
                                  float scale, int& last_id);

        void write(tinyxml2::XMLElement& parent);

        static bool hasGroupWithoutBrackets(BaseMolecule& molecule);

    private:
        struct Bracket
        {
            BracketLine line;
            int graphic_id;
        };

        static const int ON_THE_PAGE = -1;
        static bool _isWritten(const SGroup& sgroup);
        void _findHolders();
        // Parents read from a file can form a loop, also through groups that are not written: the groups in it are
        // written on the page, the groups under it stay where they are
        void _cutLoops(const std::vector<int>& written, const std::vector<int>& parents);
        const std::vector<int>& _heldBy(int holder) const;

        void _writeGraphics(tinyxml2::XMLElement& parent, int sgroup_idx);
        void _writeLabel(tinyxml2::XMLElement& graphic, const SGroup& sgroup, const Vec2f& lower_end);
        void _writeGroup(tinyxml2::XMLElement& parent, int sgroup_idx);
        void _writeAttachments(tinyxml2::XMLElement& group, const SGroup& sgroup, const std::vector<Bracket>& brackets);
        void _writeCrossingBond(tinyxml2::XMLElement& attachment, const SGroup& sgroup, int edge_idx);
        int _innerAtom(const SGroup& sgroup, int edge_idx) const;
        // The crossing bonds of each bracket: one each for two bonds and two brackets, unless the bonds of two atoms cross
        // the same bracket, otherwise every bond goes to the bracket nearest to it
        std::vector<std::vector<int>> _crossingBonds(const SGroup& sgroup, const std::vector<Bracket>& brackets) const;
        // From the middle of the bond, zero to a bracket the bond crosses
        float _distance(int edge_idx, const Bracket& bracket) const;

        static void _setUsageAndRepeatPattern(tinyxml2::XMLElement& element, const SGroup& sgroup);
        static const char* _bracketType(const SGroup& sgroup);
        tinyxml2::XMLElement& _addElement(tinyxml2::XMLElement& parent, const char* name);
        std::string _atomIds(const SGroup& sgroup) const;
        Vec2f _onPage(const Vec2f& point) const;
        Vec2f _atomOnPage(int atom_idx) const;
        // ChemDraw writes a bracket so that the inside of the group lies on the right of the way from the first end to
        // the second
        static void _faceInside(std::vector<BracketLine>& brackets);

        BaseMolecule& _molecule;
        const std::map<int, int>& _atom_ids;
        const std::map<int, int>& _bond_ids;
        Vec2f _offset;
        float _scale;
        int& _last_id;
        // For every group that is written, the group it is written in: its parent when that one is written too
        std::unordered_map<int, int> _holder_by_sgroup;
        // The groups written in each holder, the page included, in the order of their indices
        std::unordered_map<int, std::vector<int>> _held_by_holder;
        std::unordered_map<int, std::vector<Bracket>> _brackets_by_sgroup;
    };
} // namespace indigo

#endif
