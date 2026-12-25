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

#ifndef __render_sgroups_h__
#define __render_sgroups_h__

#include <memory>
#include <optional>
#include <string>

#include "molecule/sgroup_brackets.h"
#include "render_common.h"

namespace indigo
{
    class MoleculeRenderInternal;
    class SGroup;

    // What a drawer of S-groups gets from the drawing of the molecule: where the atoms are on the page and which of
    // them are bonded, and a place for brackets and text. The items added belong to the S-group being drawn.
    class SGroupCanvas
    {
    public:
        SGroupCanvas(MoleculeRenderInternal& render, Sgroup& items);

        Vec2f atomPosition(int atom) const;
        Rect2f atomBox(int atom) const;
        Vec2f atomsCentre(const Array<int>& atoms) const;
        bool joinedByBond(int atom1, int atom2) const;
        std::optional<Rect2f> positionsBox(const Array<int>& atoms) const;
        Vec2f toDrawing(const Vec2f& point) const;
        Vec2f toDrawingOffset(const Vec2f& offset) const;
        float lineWidth() const;
        float tripleBondHalfWidth() const;

        void addBracket(const BracketLine& bracket, const Vec2f& hook_direction, float hook_length, int style);
        void hideBrackets();
        // Measured, not placed: the caller sets bbp, the top left corner
        TextItem& addText(const std::string& text, FONT_SIZE font_size, RenderItem::TYPE type);

    private:
        MoleculeRenderInternal& _render;
        Sgroup& _items;
    };

    // Draws an S-group: its brackets with hooks towards its atoms, its label at the lower end of the closing bracket
    // and its repeat pattern at the upper end. Subclasses change what differs for their type.
    class SGroupRenderer
    {
    public:
        // In bond lengths of the drawing
        static constexpr float LABEL_OFFSET = 0.05f;
        static constexpr float BRACKET_HOOK = 0.15f;

        static constexpr float HOOK_SHARE_OF_BRACKET = 0.15f;
        // The hooks of a narrow pair leave a third of the gap free
        static constexpr float LONGEST_HOOK_SHARE_OF_GAP = 1.0f / 3.0f;

        // nullptr for a value that is no S-group type
        static std::unique_ptr<SGroupRenderer> create(const SGroup& sgroup);
        virtual ~SGroupRenderer() = default;

        // `frame` is what a relative data value without atoms is drawn from
        virtual void draw(const SGroup& sgroup, const std::optional<Rect2f>& frame, SGroupCanvas& canvas) const;
        virtual std::optional<Rect2f> frameForChildren(const SGroup& sgroup, const std::optional<Rect2f>& frame, const SGroupCanvas& canvas) const;

    protected:
        virtual SGroupBrackets _brackets(const SGroup& sgroup, const SGroupCanvas& canvas) const;
        virtual float _hookLength(const BracketLine& bracket, std::optional<float> pair_gap) const;
        virtual float _labelOffset(const SGroupCanvas& canvas) const;
        virtual void _placeLabel(TextItem& label, const Vec2f& lower_end, float offset) const;
        virtual std::string _label(const SGroup& sgroup) const;
        virtual std::string _repeatPattern(const SGroup& sgroup) const;

        static std::string _connectivityText(const SGroup& sgroup);
        static float _hookOfBracketLength(const BracketLine& bracket);
        static SGroupBrackets _storedBrackets(const SGroup& sgroup, const SGroupCanvas& canvas);
        static SGroupBrackets _pairAroundAtoms(const SGroup& sgroup, const SGroupCanvas& canvas);
        static SGroupBrackets _storedOrPairAroundAtoms(const SGroup& sgroup, const SGroupCanvas& canvas);
    };

    // SGroupRenderer keeps its own empty label: an empty std::string made by the core and destroyed here aborts the
    // process on Linux (invariant A21)
    class BracketedGroupRenderer : public SGroupRenderer
    {
    protected:
        std::string _label(const SGroup& sgroup) const override;
    };

    class PatternedGroupRenderer : public BracketedGroupRenderer
    {
    protected:
        std::string _repeatPattern(const SGroup& sgroup) const override;
    };

    class RepeatingUnitRenderer : public PatternedGroupRenderer
    {
    public:
        std::optional<Rect2f> frameForChildren(const SGroup& sgroup, const std::optional<Rect2f>& frame, const SGroupCanvas& canvas) const override;
    };

    class CopolymerRenderer : public PatternedGroupRenderer
    {
    };

    class ComponentRenderer : public BracketedGroupRenderer
    {
    };

    class MixtureRenderer : public BracketedGroupRenderer
    {
    };

    class FormulationRenderer : public BracketedGroupRenderer
    {
    };

    class MonomerRenderer : public BracketedGroupRenderer
    {
    };

    class MerRenderer : public PatternedGroupRenderer
    {
    };

    class CrosslinkRenderer : public PatternedGroupRenderer
    {
    };

    class ModificationRenderer : public PatternedGroupRenderer
    {
    };

    class GraftRenderer : public PatternedGroupRenderer
    {
    };

    class AnyPolymerRenderer : public PatternedGroupRenderer
    {
    };

    class MultipleGroupRenderer : public SGroupRenderer
    {
    public:
        std::optional<Rect2f> frameForChildren(const SGroup& sgroup, const std::optional<Rect2f>& frame, const SGroupCanvas& canvas) const override;

    protected:
        SGroupBrackets _brackets(const SGroup& sgroup, const SGroupCanvas& canvas) const override;
        std::string _label(const SGroup& sgroup) const override;
    };

    class GenericGroupRenderer : public SGroupRenderer
    {
    public:
        std::optional<Rect2f> frameForChildren(const SGroup& sgroup, const std::optional<Rect2f>& frame, const SGroupCanvas& canvas) const override;

    protected:
        SGroupBrackets _brackets(const SGroup& sgroup, const SGroupCanvas& canvas) const override;
        float _hookLength(const BracketLine& bracket, std::optional<float> pair_gap) const override;
    };

    class SuperatomRenderer : public SGroupRenderer
    {
    public:
        void draw(const SGroup& sgroup, const std::optional<Rect2f>& frame, SGroupCanvas& canvas) const override;
        std::optional<Rect2f> frameForChildren(const SGroup& sgroup, const std::optional<Rect2f>& frame, const SGroupCanvas& canvas) const override;

    protected:
        SGroupBrackets _brackets(const SGroup& sgroup, const SGroupCanvas& canvas) const override;
        float _hookLength(const BracketLine& bracket, std::optional<float> pair_gap) const override;
        float _labelOffset(const SGroupCanvas& canvas) const override;
        // Kept as it was: the label ends at the lower end instead of starting there
        void _placeLabel(TextItem& label, const Vec2f& lower_end, float offset) const override;
        std::string _label(const SGroup& sgroup) const override;
    };

    class DataSGroupRenderer : public SGroupRenderer
    {
    public:
        void draw(const SGroup& sgroup, const std::optional<Rect2f>& frame, SGroupCanvas& canvas) const override;
        std::optional<Rect2f> frameForChildren(const SGroup& sgroup, const std::optional<Rect2f>& frame, const SGroupCanvas& canvas) const override;

    private:
        // In line widths
        static constexpr float GAP_TO_ATOM = 2.0f;
        // About 50 degrees, between the 45 and the 54 of regular rings
        static constexpr float STEEP_BOND_SLOPE = 1.2f;

        static bool _placeOnBond(TextItem& value, const Array<int>& atoms, const SGroupCanvas& canvas);
    };
} // namespace indigo

#endif //__render_sgroups_h__
