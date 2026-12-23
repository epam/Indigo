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

#ifndef __render_internal_h__
#define __render_internal_h__

#include <optional>

#include "base_cpp/tree.h"
#include "molecule/meta_commons.h"

#include "render_common.h"

namespace indigo
{

    // Marker value used to render bold stereo bonds (distinct from existing stereochemistry codes).
    const int BOND_STEREO_BOLD = 10001;

    class RenderContext;

    class MoleculeRenderInternal
    {
        friend class SGroupCanvas;

    public:
        MoleculeRenderInternal(const RenderOptions& opt, const RenderSettings& settings, RenderContext& cw, bool idle);
        ~MoleculeRenderInternal();
        void setMolecule(BaseMolecule* mol);
        void setIsRFragment(bool isRFragment);
        void setScaleFactor(const float scaleFactor, const Vec2f& min, const Vec2f& max);
        float getScaleFactor(Vec2f& min, Vec2f& max);

        void render();

        void setReactionComponentProperties(const Array<int>* aam, const Array<int>* reactingCenters, const Array<int>* inversions);
        void setQueryReactionComponentProperties(const Array<int>* exactChanges);

        DECL_ERROR;

    private:
        static constexpr float LABEL_RIGHT_PREFERENCE = 0.3f;
        static constexpr float LABEL_LEFT_PREFERENCE = 0.2f;
        static constexpr float LABEL_UP_PREFERENCE = 0.1f;
        static constexpr float LABEL_DOWN_PREFERENCE = 0.0f;

        // A radical dot stands above the symbol, and at its upper right when a bond points up. The sector ends
        // between the usual bond angles, which are 18 and 30 degrees from the vertical
        static constexpr float STRAIGHT_UP = 90.f;
        static constexpr float RADICAL_ABOVE_HALF_SECTOR = 24.f;

        bool _idle = false;

        enum STEREOGROUPS_MODE
        {
            STEREOGROUPS_SHOW,
            STEREOGROUPS_HIDE
        };
        struct LocalOptions
        {
            STEREOGROUPS_MODE stereoMode;
        };

        BondEnd& _be(int beid);
        const BondEnd& _be(int beid) const;
        BondDescr& _bd(int bid);
        const BondDescr& _bd(int bid) const;
        AtomDesc& _ad(int aid);
        const AtomDesc& _ad(int aid) const;
        void _checkSettings();
        void _extendRenderItem(RenderItem& item, const float extent);
        bool _clipRaySegment(float& offset, const Vec2f& p, const Vec2f& d, const Vec2f& n0, const Vec2f& a, const Vec2f& b, const float w);
        bool _clipRayBox(float& offset, const Vec2f& p, const Vec2f& d, const Vec2f& rp, const Vec2f& sz, const float w);
        void _findMinMax();
        void _objCoordTransform(Vec2f& p, const Vec2f& v) const;
        void _objDistTransform(Vec2f& p, const Vec2f& v) const;
        void _initCoordinates();
        void _determineDoubleBondShift();
        void _determineStereoGroupsMode();
        static const char* _getStereoGroupText(int type);
        bool _ringHasSelfIntersectionsSimple(const Ring& ring);
        bool _ringHasSelfIntersections(const Ring& ring);
        void _findRings();
        // The delocalised pi systems drawn with an arc: chains that bend one way at every atom with a bond angle
        // narrower than the widest one an arc follows. A chain wholly in one ring is drawn with the circle of the ring.
        void _findDelocalisedChains();
        // The ring whose bonds include all of `bonds`, or -1.
        int _ringHolding(const std::vector<int>& bonds);
        void _prepareLabels();
        void _rotateHalfCenteredBonds();
        bool _isSingleHighlighted(int aid);
        bool _vertexIsHighlighted(int aid);
        bool _edgeIsHighlighted(int bid);
        bool _hasQueryModifiers(int aid);
        bool _labelExtendsLeft(int aid);
        void _initAtomData();
        void _initRGroups();
        void _prepareSGroups(bool collapseAtLeastOneSuperatom = false);
        static bool _lacksBracketPair(const SGroup& sgroup);
        bool _hasMissingBrackets() const;
        void _placeMissingBrackets();
        bool _colorAtomsFrom(const SGroup& sgroup);
        void _initSGroups(Tree& sgroups, const std::vector<int>& parents, std::optional<Rect2f> frame, bool goes_with_molecule_data);
        void _initSGroups();

        void _findAnglesOverPi();
        void _renderBondIds();
        void _renderAtomIds();
        void _renderEmptyRFragment();
        void _renderLabels();
        void _renderRings();
        // The part of the circle of `ring` over its bond end k.
        void _drawRingBondArc(const Ring& ring, int k);
        // The bond ends of its ring, as indices in Ring::bondEnds, over which a chain that is a part of a ring is drawn.
        std::vector<int> _bondEndsOfRingPart(const DelocalisedChain& chain);
        void _renderDelocalisedArcs();
        // The second line of a double bond drawn along the whole chain on its concave side, ending where a double
        // bond's would, its corners rounded from the middle of one bond to the middle of the next.
        void _delocalisedArc(const DelocalisedChain& chain, Vec2f& start, std::vector<CubicPiece>& pieces);
        void _renderSGroups();
        void _setHighlightOpt();
        void _resetHighlightOpt();
        void _renderBonds();
        void _renderHapticBonds();
        // The atom itself, or the centre of the group acting as one endpoint.
        // False when the endpoint has no atoms left to draw from.
        // `label_atom` receives the atom whose label the line has to clear, or -1
        // for a group, which draws no label.
        bool _hapticEndpointPos(const HapticBond::Endpoint& endpoint, Vec2f& pos, int& label_atom);
        void _clipHapticEndToLabel(int label_atom, Vec2f& pos, const Vec2f& other);
        // The line of a haptic bond, clipped to the label of its atom end; false when nothing is drawn.
        bool _hapticLine(const HapticBond& bond, Vec2f& begin, Vec2f& end);
        // The charge and the radical of each attachment group with a haptic bond, beside the line of its first haptic
        // bond, moved along the line only as far as the drawn bonds and labels require. Prepared after everything
        // else is drawn, which they never move.
        void _prepareAttachmentGroupLabels();
        // `obstacles`: the convex outlines, a margin wider than drawn, of everything the label must not touch;
        // `own_line`: the index in it of the line of `bond`, or none.
        void _prepareAttachmentGroupLabel(const HapticBond& bond, std::vector<std::vector<Vec2f>>& obstacles, size_t own_line);
        void _renderAttachmentGroupLabels();
        void _applyBondOffset();
        void _setBondCenter();
        float _getBondOffset(int aid, const Vec2f& pos, const Vec2f& dir, const float bondWidth);
        void _calculateBondOffset();
        void _findNeighbors();
        void _findCenteredCase();
        void _initBondData();
        void _initBondEndData();
        void _initBoldStereoBonds();
        void _extendRenderItems();
        BondEnd& _getBondEnd(int aid, int nei);
        int _getBondEndIdx(int aid, int nei);
        int _getOpposite(int beid) const;
        void _drawAtom(const AtomDesc& desc);
        void _writeQueryAtomToString(Output& output, int aid);
        bool _writeDelimiter(bool needDelimiter, Output& output);
        void _writeQueryModifier(Output& output, int aid);
        int _findClosestCircle(Vec2f& p, int aid, float radius, int skip = -1);
        int _findClosestBox(Vec2f& p, int aid, const Vec2f& sz, float mrg, int skip = -1);
        void _preparePseudoAtom(int aid, int color, bool highlighted);
        bool _hasBondWithin(int aid, float axisDegrees, float halfSectorDegrees);
        void _prepareChargeLabel(int aid, int color, bool highlighted);
        // A charge is written as its magnitude, unless that is 1, followed by the sign; `value` is -1 when the
        // magnitude is not written. Sized `size_factor` times an atom's, positioned by the caller.
        struct ChargeItems
        {
            int value = -1;
            int sign = -1;
        };
        template <class Owner>
        ChargeItems _pushChargeItems(Owner& owner, int charge, float size_factor, int color, bool highlighted);
        // A radical is one dot for a doublet, two dots for a singlet, two carets for a triplet, `spacing` apart;
        // `second` is -1 for a doublet. Sized `size_factor` times an atom's, positioned by the caller.
        struct RadicalItems
        {
            int first = -1;
            int second = -1;
            float spacing = 0;
        };
        template <class Owner>
        RadicalItems _pushRadicalItems(Owner& owner, int radical, float size_factor, int color, bool highlighted);
        void _prepareCIPLabel(const int aid, int& skip);
        void _prepareLabelText(int aid);
        void _reverseLabelText(const int aid);
        std::vector<std::string> _splitLabelText(const std::string& label) const;
        void _prepareAAM();
        int _pushTextItem(RenderItem::TYPE type, int color, bool highlighted);
        int _pushTextItem(AtomDesc& ad, RenderItem::TYPE type, int color, bool highlighted);
        int _pushTextItem(Sgroup& sg, RenderItem::TYPE ritype, int color = CWC_BASE);
        int _pushTextItem(AttachmentGroupLabel& label, RenderItem::TYPE type, int color, bool highlighted);
        int _pushGraphItem(RenderItem::TYPE type, int color, bool highlighted);
        int _pushGraphItem(AtomDesc& ad, RenderItem::TYPE type, int color, bool highlighted);
        int _pushGraphItem(Sgroup& ad, RenderItem::TYPE type, int color = CWC_BASE);
        int _pushGraphItem(AttachmentGroupLabel& label, RenderItem::TYPE type, int color, bool highlighted);
        const char* _valenceText(const int valence);
        float _ctghalf(float cs);
        void _drawBond(int b);
        void _drawTopology(BondDescr& bd);
        void _drawReactingCenter(BondDescr& bd, int rc);
        float _doubleBondShiftValue(const BondEnd& be, bool right, bool centered);
        void _prepareDoubleBondCoords(Vec2f* coord, BondDescr& bd, const BondEnd& be1, const BondEnd& be2, bool allowCentered);
        // How far the second line of a double bond runs from the first.
        float _doubleBondLineSpacing() const;
        // The second line of a double bond shifted by `shift` from the bond `from` -> `to`, pulled in at an end without
        // a label where the neighbour bond on that side meets the bond at a sharp angle; `on_the_right` as
        // BondDescr::lineOnTheRight, the side of the right neighbour of `from` and of the left one of `to`.
        void _innerLineOfDoubleBond(const BondEnd& from, const BondEnd& to, const Vec2f& shift, bool on_the_right, Vec2f& begin, Vec2f& end);
        void _drawStereoCareBox(BondDescr& bd, const BondEnd& be1, const BondEnd& be2);
        double _getAdjustmentFactor(const int aid, const int anei, const double acos, const double asin, const double tgb, const double csb, const double snb,
                                    const double len, const double w, double& csg, double& sng);
        void _adjustAngle(Vec2f& l, const BondEnd& be1, const BondEnd& be2, bool left);
        void _bondBoldStereo(BondDescr& bd, const BondEnd& be1, const BondEnd& be2);
        void _bondSingle(BondDescr& bd, const BondEnd& be1, const BondEnd& be2);
        void _bondHydrogen(BondDescr& bd, const BondEnd& be1, const BondEnd& be2);
        void _bondCoordination(BondDescr& bd, const BondEnd& be1, const BondEnd& be2);
        void _bondDouble(BondDescr& bd, const BondEnd& be1, const BondEnd& be2);
        void _bondSingleOrAromatic(BondDescr& bd, const BondEnd& be1, const BondEnd& be2);
        void _bondDoubleOrAromatic(BondDescr& bd, const BondEnd& be1, const BondEnd& be2);
        void _bondSingleOrDouble(BondDescr& bd, const BondEnd& be1, const BondEnd& be2);
        void _bondAromatic(BondDescr& bd, const BondEnd& be1, const BondEnd& be2);
        void _bondTriple(BondDescr& bd, const BondEnd& be1, const BondEnd& be2);
        void _bondAny(BondDescr& bd, const BondEnd& be1, const BondEnd& be2);
        int _parseColorString(Scanner& str, float& r, float& g, float& b);

        void _cloneAndFillMappings();
        int _originalAtom(int atom) const;
        int _originalBond(int bond) const;
        void _precalcScale();

        // local
        void* _hdc;
        BaseMolecule* _mol;
        bool _own_mol = false;
        bool _copy_only_renumbers = false;
        RenderContext& _cw;
        float _scale;
        Vec2f _min, _max;
        LocalOptions _lopt;
        bool isRFragment;
        const RenderSettings& _settings;
        const RenderOptions& _opt;
        CP_DECL;
        TL_CP_DECL(MoleculeRenderData, _data);
        TL_CP_DECL(Array<int>, _atomMapping);
        TL_CP_DECL(Array<int>, _atomMappingInv);
        TL_CP_DECL(BaseMolecule::Mapping, _bondMappingInv);
    };

} // namespace indigo

#endif //__render_internal_h__
