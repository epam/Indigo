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

#ifndef __sgroup_layout_h__
#define __sgroup_layout_h__

#include <map>
#include <optional>
#include <set>
#include <vector>

#include "layout/metalayout.h"
#include "math/algebra.h"
#include "molecule/elements.h"

#ifdef _WIN32
#pragma warning(push)
#pragma warning(disable : 4251)
#endif

namespace indigo
{
    class BaseMolecule;
    class DataSGroup;
    class SGroup;
    class SGroupNesting;

    // Keeps what is drawn on S-groups in place when the atoms move. The two vertical brackets it places stand a margin
    // outside the boxes of the atom labels of the group and a space outside the brackets of the groups nested in it,
    // whichever reaches further. The value of a data S-group moves the way its atoms moved, or, for an absolute value of
    // a group without atoms, the way the atoms of its parent moved.
    class DLLEXPORT SGroupLayout
    {
    public:
        // In bond lengths
        static constexpr float HORIZONTAL_MARGIN = 0.1f;
        static constexpr float VERTICAL_MARGIN = 0.3f;
        static constexpr float HORIZONTAL_SPACE = 0.4f;
        static constexpr float VERTICAL_SPACE = 0.3f;
        static constexpr float DEFAULT_FONT_SIZE =
            LayoutOptions::DEFAULT_FONT_SIZE_PX / LayoutOptions::DEFAULT_BOND_LENGTH_PX * LayoutOptions::DEFAULT_BOND_LENGTH;

        // Measures by the length of the bonds and by labels of the default size at that length
        explicit SGroupLayout(BaseMolecule& molecule);
        // font_size and bond_length are in the units of the coordinates of the molecule. With std::nullopt the bond length is
        // the mean one at the moment the brackets are placed, the copies in multiple groups left out, and font_size is the
        // size of labels at DEFAULT_BOND_LENGTH
        SGroupLayout(BaseMolecule& molecule, float font_size, LABEL_MODE label_mode = LABEL_MODE_TERMINAL_HETERO,
                     std::optional<float> bond_length = LayoutOptions::DEFAULT_BOND_LENGTH);
        static float labelFontSizeInAngstroms(const LayoutOptions& options);

        // Places brackets for the groups that have none, for those whose atoms moved since construction and for those
        // that gained or lost atoms since then. The brackets of the other groups stay as they are, even when they no longer
        // enclose those of their children. Moves the values whose reference atoms moved since construction, unless a
        // whole-molecule move has carried them.
        void update();

        // Places a pair for every bracketed group with atoms, replacing the brackets it has, and moves no value: for a
        // whole-molecule move that turned, mirrored or scaled the brackets it carried.
        void placeBracketsAnew();

        // For a structure just loaded: places a pair for every bracketed group with atoms that has no brackets or whose
        // brackets do not fit it, and moves no value. A pair fits when both brackets are vertical, stand at the height of the
        // atoms, one on each side of them and of the brackets nested in the group, and cross no label of its atoms. The atoms
        // of a contracted superatom count as one point, where a picture shows its label.
        void replaceUnfitBrackets();

        // Replaces the brackets of the group with a pair on the left and right sides of the box.
        static void setBrackets(SGroup& sgroup, const Rect2f& box);

    private:
        // In heights of the bracket
        static constexpr float SLANT_TOLERANCE = 0.01f;

        enum class Placing
        {
            NEEDED,
            UNFIT,
            ALL
        };

        void _placeBrackets(Placing placing);
        void _moveValues();
        void _moveValue(DataSGroup& value, const SGroup& reference) const;

        static bool _isBracketedWithAtoms(const SGroup& sgroup);
        bool _needsBrackets(int sgroup_idx) const;
        bool _hasFittingBrackets(const SGroupNesting& nesting, const std::map<int, int>& contracted, int sgroup_idx) const;
        bool _hasMoved(const SGroup& sgroup) const;
        bool _hasGainedAtoms(const SGroup& sgroup) const;
        bool _hasLostAtoms(int sgroup_idx) const;
        static bool _standApart(const Vec2f& first, const Vec2f& second);
        float _meanBondLength() const;
        std::set<int> _copiesInMultipleGroups() const;
        std::map<int, int> _contractedSuperatomsByAtom() const;
        std::map<int, Vec2f> _labelPositionsByAtom(const SGroup& sgroup, const std::map<int, int>& contracted) const;
        Vec2f _position(int atom) const;
        std::optional<Vec2f> _initialPosition(int atom) const;

        const SGroup* _referenceGroup(const DataSGroup& value, int parent) const;
        Transform3f _fitOfAtoms(const SGroup& sgroup) const;

        bool _allAtomsAtOnePoint() const;
        Rect2f _bracketsBox(const SGroupNesting& nesting, int sgroup_idx) const;
        Rect2f _atomsBox(const SGroup& sgroup) const;
        Rect2f _atomBox(int atom) const;

        static bool _isVertical(const SGroup& sgroup, int bracket_idx);
        static std::optional<Rect2f> _spannedByBrackets(const SGroup& sgroup);
        static Rect2f _enlarged(const Rect2f& box, float horizontal, float vertical);

        BaseMolecule& _molecule;
        // Empty for an index that held no atom: the pool gives the index of a removed atom to the next one added
        std::vector<std::optional<Vec2f>> _initialAtoms;
        std::vector<int> _initialAtomCounts;
        std::map<int, Vec2f> _initialValues;
        float _fontSize;
        LABEL_MODE _labelMode;
        float _bondLength;
        bool _measuresByBonds;
    };
} // namespace indigo

#ifdef _WIN32
#pragma warning(pop)
#endif

#endif
