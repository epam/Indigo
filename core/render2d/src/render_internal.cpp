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

#include "render_internal.h"
#include "base_cpp/output.h"
#include "base_cpp/scanner.h"
#include "base_cpp/tree.h"
#include "layout/sgroup_layout.h"
#include "layout/sgroup_nesting.h"
#include "molecule/molecule.h"
#include "molecule/molecule_delocalizer.h"
#include "molecule/molecule_sgroups.h"
#include "molecule/query_molecule.h"
#include "reaction/query_reaction.h"
#include "reaction/reaction.h"
#include "render_context.h"
#include "render_sgroups.h"
#include <algorithm>
#include <regex>

#ifdef _WIN32
#pragma warning(push, 4)
#endif

using namespace indigo;

namespace
{
    // The fewest atoms of a chain that bends, and so the fewest an arc is drawn for.
    constexpr size_t ARC_MIN_ATOMS = 3;
    // The widest bond angle at which an arc follows a chain; a straighter chain keeps the second lines of its
    // aromatic bonds.
    constexpr double ARC_MAX_BOND_ANGLE = 165;
    // The furthest a bond may be from the centre of its ring, in distances of the nearest bond, to be drawn with a part
    // of the circle. The circle stands inside the nearest bond, so a much further one would be out of touch with it.
    constexpr float RING_ARC_MAX_DISTANCE_RATIO = 1.3f;

    // The bonds of `system` at an atom.
    std::vector<int> bondsOfSystemAt(BaseMolecule& mol, const MoleculeDelocalizer::AromaticSystem& system, int atom_idx)
    {
        std::vector<int> bonds;
        const Vertex& vertex = mol.getVertex(atom_idx);
        for (int nei = vertex.neiBegin(); nei != vertex.neiEnd(); nei = vertex.neiNext(nei))
            if (std::binary_search(system.bonds.begin(), system.bonds.end(), vertex.neiEdge(nei)))
                bonds.push_back(vertex.neiEdge(nei));
        return bonds;
    }

    // The atoms and bonds of a system that is a chain, from its end with the lower index; empty when the system
    // branches, closes a ring or is too short to bend.
    DelocalisedChain chainOf(BaseMolecule& mol, const MoleculeDelocalizer::AromaticSystem& system)
    {
        if (system.atoms.size() < ARC_MIN_ATOMS || system.bonds.size() + 1 != system.atoms.size())
            return {};

        int first = -1;
        for (int atom_idx : system.atoms)
        {
            const size_t bond_count = bondsOfSystemAt(mol, system, atom_idx).size();
            if (bond_count > 2)
                return {};
            if (bond_count == 1 && first < 0)
                first = atom_idx;
        }

        DelocalisedChain chain;
        chain.atoms.push_back(first);
        while (chain.atoms.size() < system.atoms.size())
        {
            const int atom_idx = chain.atoms.back();
            const std::vector<int> bonds = bondsOfSystemAt(mol, system, atom_idx);
            const int bond_idx = (chain.bonds.empty() || bonds[0] != chain.bonds.back()) ? bonds[0] : bonds[1];
            chain.bonds.push_back(bond_idx);
            chain.atoms.push_back(mol.getEdgeEnd(atom_idx, bond_idx));
        }
        return chain;
    }

    // Whether a chain through `points` turns the same way at every inner point, with a bond angle narrower than the
    // widest one an arc follows.
    bool bendsOneWay(const std::vector<Vec2f>& points)
    {
        static const float max_angle_cos = COS(DEG2RAD(ARC_MAX_BOND_ANGLE));
        float first_turn = 0;
        for (size_t k = 1; k + 1 < points.size(); k++)
        {
            Vec2f back, ahead;
            back.diff(points[k - 1], points[k]);
            ahead.diff(points[k + 1], points[k]);
            const float turn = Vec2f::cross(back, ahead);
            if (turn == 0 || (first_turn != 0 && (turn > 0) != (first_turn > 0)))
                return false;
            first_turn = turn;
            if (Vec2f::dot(back, ahead) <= max_angle_cos * back.length() * ahead.length())
                return false;
        }
        return true;
    }
}

static bool _isBondWide(const BondDescr& bd)
{
    return bd.type == BOND_DOUBLE || bd.type == BOND_TRIPLE || bd.queryType == _BOND_DOUBLE_OR_AROMATIC || bd.queryType == _BOND_SINGLE_OR_AROMATIC ||
           _BOND_SINGLE_OR_DOUBLE;
}

RenderOptions::RenderOptions()
{
    clearRenderOptions();
}

void RenderOptions::clearRenderOptions()
{
    baseColor.set(0, 0, 0);
    backgroundColor.set(-1, -1, -1);
    highlightThicknessEnable = false;
    highlightThicknessFactor = 1.8f;
    highlightColorEnable = true;
    highlightColor.set(1, 0, 0);
    aamColor.set(0, 0, 0);
    commentFontFactor = 20;
    commentSpacing = 0.5;
    titleFontFactor = 20;
    titleSpacing = 0.5;
    labelMode = LABEL_MODE_TERMINAL_HETERO;
    highlightedLabelsVisible = false;
    boldBondDetection = true;
    implHVisible = true;
    commentColor.set(0, 0, 0);
    titleColor.set(0, 0, 0);
    dataGroupColor.set(0, 0, 0);
    mode = MODE_NONE;
    hdc = 0;
    output = NULL;
    showAtomIds = false;
    showBondIds = false;
    atomBondIdsFromOne = false;
    showBondEndIds = false;
    showNeighborArcs = false;
    showValences = true;
    showCIPLabels = true;
    atomColoring = false;
    stereoMode = STEREO_STYLE_OLD;
    showReactingCenterUnchanged = false;
    centerDoubleBondWhenStereoAdjacent = false;
    showCycles = false;
    agentsBelowArrow = true;
    atomColorProp.clear();
    svgUniqueId = true;
    ppi = LayoutOptions::DEFAULT_PPI;
    fontSize = -1;
    fontSizeUnit = UnitsOfMeasure::PT;
    fontSizeSub = -1;
    fontSizeSubUnit = UnitsOfMeasure::PT;
    bondThickness = -1;
    bondThicknessUnit = UnitsOfMeasure::PT;
    bondSpacing = -1;
    stereoBondWidth = -1;
    stereoBondWidthUnit = UnitsOfMeasure::PT;
    hashSpacing = -1;
    hashSpacingUnit = UnitsOfMeasure::PT;
}

AcsOptions::AcsOptions()
{
    clear();
}

void AcsOptions::clear()
{
    bondSpacing = -1;
    fontSizeAngstrom = -1;
    fontSizeSubAngstrom = -1;
    bondThicknessAngstrom = -1;
    stereoBondWidthAngstrom = -1;
    hashSpacingAngstrom = -1;
}

IMPL_ERROR(MoleculeRenderInternal, "molecule render internal");

CP_DEF(MoleculeRenderInternal);

MoleculeRenderInternal::MoleculeRenderInternal(const RenderOptions& opt, const RenderSettings& settings, RenderContext& cw, bool idle)
    : _mol(NULL), _cw(cw), _settings(settings), _opt(opt), CP_INIT, TL_CP_GET(_data), TL_CP_GET(_atomMapping), TL_CP_GET(_atomMappingInv),
      TL_CP_GET(_bondMappingInv), isRFragment(false), _idle(idle)
{
    _data.clear();
    _atomMapping.clear();
    _atomMappingInv.clear();
    _bondMappingInv.clear();
}

MoleculeRenderInternal::~MoleculeRenderInternal()
{
    if (_own_mol)
    {
        delete _mol;
    }
}

void MoleculeRenderInternal::setMolecule(BaseMolecule* mol)
{
    _mol = mol;
    _data.clear();
    _atomMapping.clear();

    bool superatoms = _mol->sgroups.getSGroupCount(SGroup::SG_TYPE_SUP) > 0;
    bool mulsgroups = _mol->sgroups.getSGroupCount(SGroup::SG_TYPE_MUL) > 0;
    auto isThereAtLeastOneContracted = false;
    if (superatoms || mulsgroups)
    {
        // auto count = _mol->sgroups.getSGroupCount(SGroup::SG_TYPE_SUP);
        BaseMolecule& bmol = *_mol;
        for (int i = bmol.sgroups.begin(); i != bmol.sgroups.end(); i = bmol.sgroups.next(i))
        {
            SGroup& sgroup = bmol.sgroups.getSGroup(i);
            const auto contracted = sgroup.contracted.value_or(DisplayOption::Undefined);
            if (contracted == DisplayOption::Contracted || contracted == DisplayOption::Undefined)
            {
                isThereAtLeastOneContracted = true;
                break;
            }
        }
    }
    if (mulsgroups || isThereAtLeastOneContracted && superatoms)
    {
        _prepareSGroups(isThereAtLeastOneContracted);
    }
    if (!_own_mol && _hasMissingBrackets())
    {
        _cloneAndFillMappings();
        _copy_only_renumbers = true;
    }

    _data.atoms.resize(_mol->vertexEnd());
    for (auto i = _mol->vertexBegin(); i != _mol->vertexEnd(); i = _mol->vertexNext(i))
    {
        _ad(i).clear();
    }

    _data.bonds.resize(_mol->edgeEnd());
    for (auto i = _mol->edgeBegin(); i != _mol->edgeEnd(); i = _mol->edgeNext(i))
    {
        _bd(i).clear();
    }
}

void MoleculeRenderInternal::setIsRFragment(bool new_isRFragment)
{
    this->isRFragment = new_isRFragment;
}

void MoleculeRenderInternal::setScaleFactor(const float scaleFactor, const Vec2f& min, const Vec2f& max)
{
    _scale = scaleFactor;
    _min.copy(min);
    _max.copy(max);
}

float MoleculeRenderInternal::getScaleFactor(Vec2f& min, Vec2f& max)
{
    min.copy(_min);
    max.copy(_max);
    return _scale;
}

void mapArray(Array<int>& dst, const Array<int>& src, const int* mapping)
{
    for (int i = 0; i < src.size(); ++i)
    {
        int j = mapping == NULL ? i : mapping[i];
        dst[j] = src[i];
    }
}

void MoleculeRenderInternal::setReactionComponentProperties(const Array<int>* aam, const Array<int>* reactingCenters, const Array<int>* inversions)
{
    if (aam != NULL)
        _data.aam.copy(*aam);
    if (reactingCenters != NULL)
        _data.reactingCenters.copy(*reactingCenters);
    if (inversions != NULL)
        _data.inversions.copy(*inversions);
}

void MoleculeRenderInternal::setQueryReactionComponentProperties(const Array<int>* exactChanges)
{
    if (exactChanges != NULL)
        _data.exactChanges.copy(*exactChanges);
}

void MoleculeRenderInternal::render()
{
    _precalcScale();

    _placeMissingBrackets();

    _initCoordinates();

    _initBondData();

    _initBondEndData();

    _findNeighbors();

    _initBoldStereoBonds();

    _findRings();

    _findDelocalisedChains();

    _determineDoubleBondShift();

    _determineStereoGroupsMode();

    _initAtomData();

    _initRGroups();

    _findCenteredCase();

    _prepareLabels();

    _initSGroups();

    _extendRenderItems();

    _findAnglesOverPi();

    _calculateBondOffset();

    _applyBondOffset();

    _setBondCenter();

    _renderBonds();

    _renderHapticBonds();

    _renderRings();

    _renderDelocalisedArcs();

    _renderSGroups();

    _renderLabels();

    _prepareAttachmentGroupLabels();

    _renderAttachmentGroupLabels();

    _renderBondIds();

    _renderAtomIds();

    _renderEmptyRFragment();
}

BondEnd& MoleculeRenderInternal::_be(int beid)
{
    return _data.bondends[beid];
}

const BondEnd& MoleculeRenderInternal::_be(int beid) const
{
    return _data.bondends[beid];
}

BondDescr& MoleculeRenderInternal::_bd(int bid)
{
    return _data.bonds[bid];
}

const BondDescr& MoleculeRenderInternal::_bd(int bid) const
{
    return _data.bonds[bid];
}

AtomDesc& MoleculeRenderInternal::_ad(int aid)
{
    return _data.atoms[aid];
}

const AtomDesc& MoleculeRenderInternal::_ad(int aid) const
{
    return _data.atoms[aid];
}

int MoleculeRenderInternal::_getOpposite(int beid) const
{
    int bid = _be(beid).bid;
    const BondDescr& bd = _bd(bid);
    if (bd.be1 == beid)
        return bd.be2;
    if (bd.be2 == beid)
        return bd.be1;
    throw Error("The bond end given is not adjacent to this bond");
}

void MoleculeRenderInternal::_determineDoubleBondShift()
{
    // determine double bond shift direction, if any
    // (the bond may not be double or appear to be centered later on - so far we don't care)
    for (int i = _mol->edgeBegin(); i < _mol->edgeEnd(); i = _mol->edgeNext(i))
    {
        BondDescr& bd = _bd(i);
        const BondEnd& be1 = _be(bd.be1);
        const BondEnd& be2 = _be(bd.be2);

        if (bd.inRing)
            if (be1.lRing < 0)
                bd.lineOnTheRight = true;
            else if (be2.lRing < 0)
                bd.lineOnTheRight = false;
            else
            {
                const Ring& r1 = _data.rings[be1.lRing];
                const Ring& r2 = _data.rings[be2.lRing];
                // compare the ratios of double bonds in the two rings
                bd.lineOnTheRight = r1.dblBondCount * r2.bondEnds.size() < r2.dblBondCount * r1.bondEnds.size();
            }
        else
        {
            const BondEnd& bel1 = _be(be1.lnei);
            const BondEnd& ber1 = _be(be1.rnei);
            // right neighbor for the second bond end is on the left of the bond!
            const BondEnd& bel2 = _be(be2.rnei);
            const BondEnd& ber2 = _be(be2.lnei);

            // angles adjacent to the bond
            float al1 = be1.lang, ar1 = ber1.lang, al2 = bel2.lang, ar2 = be2.lang;
            int neiBalance = (al1 < M_PI ? 1 : 0) + (al2 < M_PI ? 1 : 0) + (ar1 < M_PI ? -1 : 0) + (ar2 < M_PI ? -1 : 0);
            if (neiBalance > 0)
                bd.lineOnTheRight = false;
            else if (neiBalance < 0)
                bd.lineOnTheRight = true;
            else
            {
                // compare the number of wide (double, triple, etc.) bonds on both sides
                int wideNeiBalance = (al1 < M_PI && _isBondWide(_bd(bel1.bid)) ? 1 : 0) + (al2 < M_PI && _isBondWide(_bd(bel2.bid)) ? 1 : 0) +
                                     (ar1 < M_PI && _isBondWide(_bd(ber1.bid)) ? -1 : 0) + (ar2 < M_PI && _isBondWide(_bd(ber2.bid)) ? -1 : 0);
                if (wideNeiBalance > 0)
                    bd.lineOnTheRight = false;
                else if (wideNeiBalance < 0)
                    bd.lineOnTheRight = true;
                else
                {
                    // compare the number of wide (double, triple, etc.) bonds on both sides
                    int stereoBalance = (al1 < M_PI && _bd(bel1.bid).stereodir != 0 ? 1 : 0) + (al2 < M_PI && _bd(bel2.bid).stereodir != 0 ? 1 : 0) +
                                        (ar1 < M_PI && _bd(ber1.bid).stereodir != 0 ? -1 : 0) + (ar2 < M_PI && _bd(ber2.bid).stereodir != 0 ? -1 : 0);
                    if (stereoBalance > 0)
                        bd.lineOnTheRight = true;
                    else if (stereoBalance < 0)
                        bd.lineOnTheRight = false;
                    else
                        bd.lineOnTheRight = (al1 + al2 < ar1 + ar2);
                }
            }
        }
    }
}

void MoleculeRenderInternal::_extendRenderItem(RenderItem& item, const float extent)
{
    Vec2f exv(extent, extent);
    item.bbsz.addScaled(exv, 2);
    item.bbp.sub(exv);
    item.relpos.add(exv);
}

#define __minmax(inv, t1, t2) (inv ? std::min(t1, t2) : std::max(t1, t2))
bool MoleculeRenderInternal::_clipRaySegment(float& offset, const Vec2f& p, const Vec2f& d, const Vec2f& n0, const Vec2f& a, const Vec2f& b, const float w)
{
    Vec2f ab, pa, pb;
    ab.diff(b, a);
    ab.normalize();
    Vec2f n(n0);
    float dot = Vec2f::dot(ab, n);
    if (fabs(dot) < 1e-4)
        return 0;
    if (dot < 0)
        n.negate();
    pa.diff(a, p);
    pb.diff(b, p);
    float ta = Vec2f::dot(pa, n);
    float tb = Vec2f::dot(pb, n);
    float tl = -w / 2;
    float tr = w / 2;
    float t = 0;
    bool f = false;
    bool inv = Vec2f::dot(ab, d) < 0;
    if (ta < tl + 1e-8 && tl < tb + 1e-8)
    {
        t = f ? __minmax(inv, t, tl) : tl;
        f = true;
    }
    if (ta < tr + 1e-8 && tr < tb + 1e-8)
    {
        t = f ? __minmax(inv, t, tr) : tr;
        f = true;
    }
    if (tl < ta + 1e-8 && ta < tr + 1e-8)
    {
        t = f ? __minmax(inv, t, ta) : ta;
        f = true;
    }
    if (tl < tb + 1e-8 && tb < tr + 1e-8)
    {
        t = f ? __minmax(inv, t, tb) : tb;
        f = true;
    }

    if (!f)
        return false;
    pa.addScaled(ab, (t - ta) / fabs(dot));
    offset = Vec2f::dot(d, pa);
    return true;
}

bool MoleculeRenderInternal::_clipRayBox(float& offset, const Vec2f& p, const Vec2f& d, const Vec2f& rp, const Vec2f& sz, const float w)
{
    Vec2f n(-d.y, d.x);
    Vec2f a, b;
    bool f = false;
    float t = 0, tt = 0;

    a.set(rp.x, rp.y);
    b.set(rp.x + sz.x, rp.y);
    if (_clipRaySegment(tt, p, d, n, a, b, w))
    {
        f = true;
        t = std::max(t, tt);
    }

    a.set(rp.x, rp.y);
    b.set(rp.x, rp.y + sz.y);
    if (_clipRaySegment(tt, p, d, n, a, b, w))
    {
        f = true;
        t = std::max(t, tt);
    }

    a.set(rp.x + sz.x, rp.y);
    b.set(rp.x + sz.x, rp.y + sz.y);
    if (_clipRaySegment(tt, p, d, n, a, b, w))
    {
        f = true;
        t = std::max(t, tt);
    }

    a.set(rp.x, rp.y + sz.y);
    b.set(rp.x + sz.x, rp.y + sz.y);
    if (_clipRaySegment(tt, p, d, n, a, b, w))
    {
        f = true;
        t = std::max(t, tt);
    }

    if (f)
        offset = t;
    return f;
}

const char* MoleculeRenderInternal::_getStereoGroupText(int type)
{
    switch (type)
    {
    case MoleculeStereocenters::ATOM_ABS:
        return "abs";
    case MoleculeStereocenters::ATOM_AND:
        return "and";
    case MoleculeStereocenters::ATOM_OR:
        return "or";
    case MoleculeStereocenters::ATOM_ANY:
        return "any";
    default:
        throw Error("Unknown stereocenter type");
    }
}

int MoleculeRenderInternal::_parseColorString(Scanner& scanner, float& r, float& g, float& b)
{
    if (!scanner.tryReadFloat(r))
        return -1;
    scanner.skipSpace();
    if (scanner.isEOF())
        return -1;
    if (scanner.readChar() != ',')
        return -1;
    scanner.skipSpace();
    if (!scanner.tryReadFloat(g))
        return -1;
    scanner.skipSpace();
    if (scanner.isEOF())
        return -1;
    if (scanner.readChar() != ',')
        return -1;
    scanner.skipSpace();
    if (!scanner.tryReadFloat(b))
        return -1;
    return 1;
}

void MoleculeRenderInternal::_initRGroups()
{
    if (_mol->attachmentPointCount() > 0)
    {
        for (int i = 1; i <= _mol->attachmentPointCount(); ++i)
            for (int j = 0, k; (k = _mol->getAttachmentPoint(i, j)) >= 0; ++j)
                _ad(k).isRGroupAttachmentPoint = true;
    }
}

bool MoleculeRenderInternal::_lacksBracketPair(const SGroup& sgroup)
{
    return SGroupNesting::isBracketed(sgroup.sgroup_type) && (sgroup.brackets.size() < 2 || !sgroup.hasBrackets());
}

bool MoleculeRenderInternal::_hasMissingBrackets() const
{
    for (int i = _mol->sgroups.begin(); i != _mol->sgroups.end(); i = _mol->sgroups.next(i))
        if (_lacksBracketPair(_mol->sgroups.getSGroup(i)))
            return true;
    return false;
}

void MoleculeRenderInternal::_placeMissingBrackets()
{
    if (!_own_mol || !_hasMissingBrackets())
        return;
    for (int i = _mol->sgroups.begin(); i != _mol->sgroups.end(); i = _mol->sgroups.next(i))
    {
        SGroup& sgroup = _mol->sgroups.getSGroup(i);
        if (_lacksBracketPair(sgroup))
            sgroup.brackets.clear();
    }
    const float drawing_unit_in_molecule = 1.0f / _scale;
    SGroupLayout(*_mol, _settings.fzz[FONT_SIZE_LABEL] * drawing_unit_in_molecule, _opt.labelMode, drawing_unit_in_molecule).update();
}

bool MoleculeRenderInternal::_colorAtomsFrom(const SGroup& sgroup)
{
    if (sgroup.sgroup_type != SGroup::SG_TYPE_DAT || _opt.atomColorProp.size() == 0)
        return false;
    const DataSGroup& group = static_cast<const DataSGroup&>(sgroup);
    if (strcmp(_opt.atomColorProp.ptr(), DataSGroup::textOf(group.name)) != 0)
        return false;

    Vec3f color;
    BufferScanner scanner(group.data);
    if (_parseColorString(scanner, color.x, color.y, color.z) < 0)
        throw Error("Color value format invalid");
    for (int j = 0; j < group.atoms.size(); ++j)
    {
        AtomDesc& ad = _ad(group.atoms[j]);
        if (ad.hcolorSet)
            throw Error("An atom belongs to more then one color group");
        ad.hcolor.copy(color);
        ad.hcolorSet = true;
    }
    return true;
}

void MoleculeRenderInternal::_initSGroups(Tree& sgroups, const std::vector<int>& parents, std::optional<Rect2f> frame, bool goes_with_molecule_data)
{
    if (sgroups.label != -1)
    {
        const SGroup& sgroup = _mol->sgroups.getSGroup(sgroups.label);
        // The data of the whole molecule has no place on the picture, nor have the groups without atoms or bonds that go
        // with it in a copy
        goes_with_molecule_data = sgroup.holdsMoleculeData(parents[sgroups.label]) || (goes_with_molecule_data && !sgroup.holdsAtomsOrBonds());
        if (!goes_with_molecule_data)
        {
            if (_colorAtomsFrom(sgroup))
                return;
            if (const std::unique_ptr<SGroupRenderer> renderer = SGroupRenderer::create(sgroup))
            {
                SGroupCanvas canvas(*this, _data.sgroups.push());
                renderer->draw(sgroup, frame, canvas);
                frame = renderer->frameForChildren(sgroup, frame, canvas);
            }
        }
    }

    PtrArray<Tree>& children = sgroups.children();
    for (int i = 0; i < children.size(); i++)
    {
        _initSGroups(children[i], parents, frame, goes_with_molecule_data);
    }
}

void MoleculeRenderInternal::_initSGroups()
{
    Tree sgroups;
    _mol->sgroups.buildTree(sgroups);
    _initSGroups(sgroups, _mol->sgroups.resolveParents(), Rect2f(_min, _max), false);
}

void MoleculeRenderInternal::_cloneAndFillMappings()
{
    BaseMolecule* clone = _mol->neu();
    clone->clone(*_mol, &_atomMapping, &_atomMappingInv);

    _bondMappingInv.clear();
    for (int i = clone->edgeBegin(); i < clone->edgeEnd(); i = clone->edgeNext(i))
    {
        _bondMappingInv.emplace(i, BaseMolecule::findMappedEdge(*clone, *_mol, i, _atomMapping.ptr()));
    }
    _mol = clone;
    _own_mol = true;
}

int MoleculeRenderInternal::_originalAtom(int atom) const
{
    return _copy_only_renumbers ? _atomMapping[atom] : atom;
}

int MoleculeRenderInternal::_originalBond(int bond) const
{
    return _copy_only_renumbers ? _bondMappingInv.at(bond) : bond;
}

void MoleculeRenderInternal::_prepareSGroups(bool collapseAtLeastOneSuperatom)
{
    _cloneAndFillMappings();

    BaseMolecule& mol = *_mol;
    if (collapseAtLeastOneSuperatom)
    {
        for (int i = mol.sgroups.begin(); i != mol.sgroups.end(); i = mol.sgroups.next(i))
        {
            SGroup& sgroup = mol.sgroups.getSGroup(i);
            const auto contracted = sgroup.contracted.value_or(DisplayOption::Undefined);
            if (contracted == DisplayOption::Contracted || contracted == DisplayOption::Undefined)
            {
                if (sgroup.sgroup_type == SGroup::SG_TYPE_SUP)
                {
                    const Superatom& group = (Superatom&)sgroup;
                    Vec3f displayPosition = group.display_position.value_or(Vec3f(0, 0, 0));
                    bool useDisplayPosition = false;
                    if (fabs(displayPosition.x) > EPSILON || fabs(displayPosition.y) > EPSILON || fabs(displayPosition.z) > EPSILON)
                    {
                        useDisplayPosition = true;
                    }

                    Vec3f centre;
                    if (!useDisplayPosition)
                    {
                        for (int j = 0; j < group.atoms.size(); ++j)
                        {
                            int atomID = group.atoms[j];
                            centre.add(mol.getAtomXyz(atomID));
                        }
                        centre.scale(1.0f / group.atoms.size());
                    }
                    int superAtomID = -1;
                    const char* label = DataSGroup::textOf(group.label);

                    if (mol.isQueryMolecule())
                    {
                        superAtomID = mol.asQueryMolecule().addAtom(new QueryMolecule::Atom(QueryMolecule::ATOM_PSEUDO, label));
                    }
                    else
                    {
                        Molecule& amol = mol.asMolecule();
                        superAtomID = amol.addAtom(ELEM_PSEUDO);
                        amol.setPseudoAtom(superAtomID, label);
                    }
                    QS_DEF(RedBlackSet<int>, groupAtoms);
                    groupAtoms.clear();
                    for (int j = 0; j < group.atoms.size(); ++j)
                    {
                        groupAtoms.insert(group.atoms[j]);
                    }
                    Vec3f pos;
                    int posCnt = 0;
                    while (mol.sgroups.hasSGroup(i) && group.atoms.size() > 0)
                    {
                        int atomID = group.atoms[0];
                        const Vertex& v = mol.getVertex(atomID);
                        for (int j = v.neiBegin(); j < v.neiEnd(); j = v.neiNext(j))
                        {
                            int neighboringAtomID = v.neiVertex(j);
                            if (!groupAtoms.find(neighboringAtomID))
                            {
                                if (!useDisplayPosition)
                                {
                                    pos.add(mol.getAtomXyz(atomID));
                                    posCnt++;
                                }
                                int neighboringBondID = v.neiEdge(j), bondID = -1;
                                if (mol.findEdgeIndex(neighboringAtomID, superAtomID) < 0)
                                {
                                    int oldBondMappingInvPosition = _bondMappingInv.at(neighboringBondID);
                                    bool restoreStereocenter = !mol.isQueryMolecule() && mol.stereocenters.exists(neighboringAtomID);
                                    int savedStereoType = 0, savedStereoGroup = 0;
                                    if (restoreStereocenter)
                                    {
                                        savedStereoType = mol.stereocenters.getType(neighboringAtomID);
                                        savedStereoGroup = mol.stereocenters.getGroup(neighboringAtomID);
                                    }
                                    if (mol.isQueryMolecule())
                                    {
                                        QueryMolecule& qm = mol.asQueryMolecule();
                                        bondID = qm.addBond(superAtomID, neighboringAtomID, qm.getBond(neighboringBondID).clone());
                                    }
                                    else
                                    {
                                        Molecule& amol = mol.asMolecule();
                                        int oldBondTopology = amol.getBondTopology(neighboringBondID);
                                        int oldBondDirection = amol.getBondDirection(neighboringBondID);
                                        amol.removeBond(neighboringBondID);
                                        bondID = amol.addBond(neighboringAtomID, superAtomID, amol.getBondOrder(neighboringBondID));
                                        amol.setEdgeTopology(bondID, oldBondTopology);
                                        amol.setBondDirection(bondID, oldBondDirection);
                                    }
                                    if (restoreStereocenter && !mol.stereocenters.exists(neighboringAtomID))
                                        mol.addStereocentersIgnoreBad(neighboringAtomID, savedStereoType, savedStereoGroup, false);
                                    if (_bondMappingInv.find(bondID) != _bondMappingInv.end())
                                        _bondMappingInv.erase(bondID);
                                    _bondMappingInv.emplace(bondID, oldBondMappingInvPosition);
                                }
                            }
                        }
                        mol.removeAtom(atomID);
                    }

                    if (useDisplayPosition)
                    {
                        mol.setAtomXyz(superAtomID, displayPosition.x, displayPosition.y, displayPosition.z);
                    }
                    else
                    {
                        if (posCnt == 0)
                        {
                            pos.copy(centre);
                        }
                        else
                        {
                            pos.scale(1.f / posCnt);
                        }
                        mol.setAtomXyz(superAtomID, pos.x, pos.y, pos.z);
                    }
                }
            }
        }
    }

    QS_DEF(BaseMolecule::Mapping, mapAtom);
    mapAtom.clear();
    for (int i = mol.sgroups.begin(); i != mol.sgroups.end(); i = mol.sgroups.next(i))
    {
        SGroup& sgroup = mol.sgroups.getSGroup(i);
        if (sgroup.sgroup_type == SGroup::SG_TYPE_MUL)
        {
            BaseMolecule::collapse(mol, i, mapAtom, _bondMappingInv);
        }
    }
}

int dblcmp(double a, double b, void* /*context*/)
{
    return a > b ? 1 : (a < b ? -1 : 0);
}

struct Segment
{
    int id;
    Vec2f p0, p1;
    int beg, end;
    int pos;
};

struct Event
{
    int id;
    Vec2f p;
    bool begin;
};

int evcmp(const Event& a, const Event& b, void* /*context*/)
{
    if (a.p.x > b.p.x)
        return 1;
    if (a.p.x < b.p.x)
        return -1;
    if (a.p.y > b.p.y)
        return 1;
    if (a.p.y < b.p.y)
        return -1;
    if (a.begin && !b.begin)
        return 1;
    if (!a.begin && b.begin)
        return -1;
    return 0;
}

float getFreeAngle(const PtrArray<Vec2f>& pp)
{
    QS_DEF(Array<float>, angle);
    angle.clear();
    int len = pp.size();
    for (int j = 0; j < len; ++j)
    {
        Vec2f d;
        d.diff(pp[(j + 1) % len], pp[j]);
        angle.push(atan2f(d.y, d.x));
    }
    angle.qsort(dblcmp, NULL);
    int j0 = -1;
    float maxAngle = -1;
    for (int j = 0; j < angle.size() - 1; ++j)
    {
        float a = angle[j + 1] - angle[j];
        if (a > maxAngle)
        {
            maxAngle = a;
            j0 = j;
        }
    }
    return angle[j0] + maxAngle / 4;
}

int loopDist(int i, int j, int len)
{
    if (i > j)
    {

        std::swap(i, j);
    }
    int d1 = j - i;
    int d2 = i + len - j;
    return std::min(d1, d2);
}

class SegmentList : protected RedBlackSet<int>
{
public:
    SegmentList(PtrArray<Segment>& ss) : segments(ss)
    {
        xPos = 0;
    }

    // returns true if no intersection was detected upon this insertion
    bool insertSegment(double pos, int seg)
    {
        xPos = pos;
        if (find(seg))
            return false;
        int curId = insert(seg);
        int nextId = next(curId);
        int prevId = nextPost(curId);
        Segment& segmentCurrent = segments[seg];
        segmentCurrent.pos = curId;
        if (nextId < end())
        {
            int nextSeg = key(nextId);
            if (loopDist(seg, nextSeg, segments.size()) > 1)
            {
                const Segment& segmentNext = segments[nextSeg];
                bool intersectNext = Vec2f::segmentsIntersect(segmentCurrent.p0, segmentCurrent.p1, segmentNext.p0, segmentNext.p1);
                if (intersectNext)
                    return false;
            }
        }
        if (prevId < end())
        {
            int prevSeg = key(prevId);
            if (loopDist(seg, prevSeg, segments.size()) > 1)
            {
                const Segment& segmentPrev = segments[prevSeg];
                bool intersectPrev = Vec2f::segmentsIntersect(segmentCurrent.p0, segmentCurrent.p1, segmentPrev.p0, segmentPrev.p1);
                if (intersectPrev)
                    return false;
            }
        }
        return true;
    }

    void removeSegment(int segmentId)
    {
        _removeNode(segments[segmentId].pos);
    }

    double xPos;

protected:
    int _compare(int key, const Node& node) const override
    {
        const Segment& a = segments[key];
        const Segment& b = segments[node.key];
        double ya = a.p0.y + (xPos - a.p0.x) * (a.p1.y - a.p0.y) / (a.p1.x - a.p0.x);
        double yb = b.p0.y + (xPos - b.p0.x) * (b.p1.y - b.p0.y) / (b.p1.x - b.p0.x);
        return ya > yb ? 1 : (ya < yb ? -1 : 0);
    }

private:
    PtrArray<Segment>& segments;

    SegmentList(const SegmentList& other);
};

float getMinDotProduct(const PtrArray<Vec2f>& pp, float tilt)
{
    float minDot = 1.0;
    for (int j = 0; j < pp.size(); ++j)
    {
        Vec2f a, b, d;
        a.copy(pp[j]);
        b.copy(pp[(j + 1) % pp.size()]);
        a.rotate(tilt);
        b.rotate(tilt);
        d.diff(b, a);
        float dot = fabs(d.x / d.length());
        if (dot < minDot)
            minDot = dot;
    }
    return minDot;
}

bool MoleculeRenderInternal::_ringHasSelfIntersectionsSimple(const Ring& ring)
{
    for (int j = 0; j < ring.bondEnds.size(); ++j)
    {
        for (int k = j + 2; k < std::min(ring.bondEnds.size(), ring.bondEnds.size() + j - 1); ++k)
        {
            const BondEnd& be1 = _be(ring.bondEnds[j]);
            const BondEnd& be2 = _be(ring.bondEnds[k]);
            const BondDescr& b1 = _bd(be1.bid);
            const BondDescr& b2 = _bd(be2.bid);
            const Vec2f& a00 = _ad(b1.beg).pos;
            const Vec2f& a01 = _ad(b1.end).pos;
            const Vec2f& a10 = _ad(b2.beg).pos;
            const Vec2f& a11 = _ad(b2.end).pos;
            if (Vec2f::segmentsIntersect(a00, a01, a10, a11))
                return true;
        }
    }
    return false;
}

bool MoleculeRenderInternal::_ringHasSelfIntersections(const Ring& ring)
{
    QS_DEF(PtrArray<Vec2f>, pp);
    pp.clear();
    int len = ring.bondEnds.size();
    for (int j = 0; j < len; ++j)
    {
        pp.push().copy(_ad(_be(ring.bondEnds[j]).aid).pos);
    }

    float tilt = getFreeAngle(pp) + (float)(M_PI / 2);

    QS_DEF(PtrArray<Event>, events);
    events.clear();
    events.reserve(2 * len);
    QS_DEF(PtrArray<Segment>, segments);
    segments.clear();
    segments.reserve(len);
    for (int j = 0; j < len; ++j)
    {
        Vec2f p1, p2;
        p1.copy(pp[j]);
        p2.copy(pp[(j + 1) % len]);
        p1.rotate(tilt);
        p2.rotate(tilt);
        bool revOrder = (p1.x > p2.x) || (p1.x == p2.x && p1.y > p2.y);
        Segment& segment = segments.push();
        segment.id = j;
        segment.p0.copy(revOrder ? p2 : p1);
        segment.p1.copy(revOrder ? p1 : p2);
        Event& ev1 = events.push();
        ev1.id = j;
        ev1.begin = true;
        ev1.p.copy(segment.p0);
        Event& ev2 = events.push();
        ev2.id = j;
        ev2.begin = false;
        ev2.p.copy(segment.p1);
    }

    // order the events
    events.qsort(evcmp, NULL);

    // sweep line pass
    SegmentList sl(segments);
    for (int i = 0; i < events.size(); ++i)
    {
        Event& ev = events[i];
        if (ev.begin)
        {
            if (!sl.insertSegment(ev.p.x + 1e-4, ev.id))
                return true; // intersection detected
        }
        else
        {
            sl.removeSegment(ev.id);
        }
    }

    return false;
}

int MoleculeRenderInternal::_ringWithCircleAlong(const DelocalisedChain& chain)
{
    int ring_idx = -1;
    for (size_t k = 0; k < chain.bonds.size(); k++)
    {
        const BondDescr& bd = _bd(chain.bonds[k]);
        const BondEnd& from = _be(bd.getBondEnd(chain.atoms[k]));
        const BondEnd& to = _be(bd.getBondEnd(chain.atoms[k + 1]));
        // The ring on the right of a bond is the one on its left seen from the other end.
        const int ring_beside = chain.concave_on_the_right ? to.lRing : from.lRing;
        if (ring_beside < 0 || (k > 0 && ring_beside != ring_idx))
            return -1;
        ring_idx = ring_beside;

        const Ring& ring = _data.rings[ring_idx];
        Vec2f to_ring_centre;
        to_ring_centre.diff(ring.center, _ad(from.aid).pos);
        if (fabs(Vec2f::dot(to_ring_centre, from.lnorm)) > RING_ARC_MAX_DISTANCE_RATIO * ring.radius)
            return -1;
    }
    return ring_idx;
}

void MoleculeRenderInternal::_findDelocalisedChains()
{
    if (_mol->isQueryMolecule())
        return;

    for (const MoleculeDelocalizer::AromaticSystem& system : MoleculeDelocalizer::delocalizedSystems(_mol->asMolecule()))
    {
        DelocalisedChain chain = chainOf(*_mol, system);
        if (chain.atoms.empty())
            continue;

        std::vector<Vec2f> points;
        for (int atom_idx : chain.atoms)
            points.push_back(_ad(atom_idx).pos);
        if (!bendsOneWay(points))
            continue;
        chain.concave_on_the_right = Vec2f::cross(points[0] - points[1], points[2] - points[1]) < 0;
        chain.ring = _ringWithCircleAlong(chain);

        for (int bond_idx : chain.bonds)
            _bd(bond_idx).inDelocalisedChain = true;
        _data.delocalisedChains.push_back(std::move(chain));
    }
}

void MoleculeRenderInternal::_findRings()
{
    QS_DEF(RedBlackSet<int>, mask);
    for (int i = 0; i < _data.bondends.size(); ++i)
    {
        BondEnd& be = _be(i);
        if (be.lRing != -1)
            continue;
        mask.clear();
        int rid = _data.rings.size();
        _data.rings.push();
        Ring& ring = _data.rings[rid];
        ring.bondEnds.push(i);

        int j = be.next;
        mask.insert(be.aid);
        for (int c = 0; j != i; j = _be(j).next, ++c)
        {
            if (c > _data.bondends.size() || j < 0 || _be(j).lRing != -1)
                break;
            int aid = _be(j).aid;
            if (mask.find(aid))
            {
                while (ring.bondEnds.size() > 1 && _be(ring.bondEnds.top()).aid != aid)
                {
                    _be(ring.bondEnds.top()).lRing = -2;
                    ring.bondEnds.pop();
                }
                ring.bondEnds.pop();
            }
            else
            {
                mask.insert(aid);
            }
            ring.bondEnds.push(j);
        }
        if (i != j || ring.bondEnds.size() < 3)
        {
            for (int k = 0; k < ring.bondEnds.size(); ++k)
                _be(ring.bondEnds[k]).lRing = -2;
            _data.rings.removeLast();
            continue;
        }

        bool selfIntersection = _ringHasSelfIntersections(ring);
        if (selfIntersection)
        {
            for (int k = 0; k < ring.bondEnds.size(); ++k)
                _be(ring.bondEnds[k]).lRing = -2;
            _data.rings.removeLast();
            continue;
        }

        // for the inner loops, sum of the angles should be (n-2)*pi,
        // for the outer ones (n+2)*pi
        float angleSum = 0;
        for (int k = 0; k < ring.bondEnds.size(); ++k)
        {
            int j1 = (k + 1) % ring.bondEnds.size();
            const Vec2f& da = _be(ring.bondEnds[k]).dir;
            const Vec2f& db = _be(ring.bondEnds[j1]).dir;
            float angle = (float)M_PI - atan2(-Vec2f::cross(da, db), Vec2f::dot(da, db));
            angleSum += angle;
        }

        // sum of all angles for inner loop is (n - 2) Pi and (n + 2) Pi for the outer one
        bool inner = (angleSum < ring.bondEnds.size() * M_PI);

        if (!inner)
        {
            for (int k = 0; k < ring.bondEnds.size(); ++k)
                _be(ring.bondEnds[k]).lRing = -2;
            _data.rings.removeLast();
            continue;
        }

        for (int k = 0; k < ring.bondEnds.size(); ++k)
            _be(ring.bondEnds[k]).lRing = rid;

        if (_opt.showCycles)
        {
            float cycleLineOffset = _settings.unit * 9;
            QS_DEF(Array<Vec2f>, vv);
            vv.clear();
            for (int k = 0; k < ring.bondEnds.size() + 1; ++k)
            {
                const BondEnd& be1 = _be(ring.bondEnds[k % ring.bondEnds.size()]);
                Vec2f v = be1.dir;
                v.rotateL(be1.lang / 2);
                v.scale(cycleLineOffset);
                v.add(_ad(be1.aid).pos);
                vv.push(v);
            }
            _cw.setSingleSource(CWC_BLUE);
            _cw.setLineWidth(_settings.unit);
            _cw.drawPoly(vv);
        }
    }

    for (int i = 0; i < _data.rings.size(); ++i)
    {
        Ring& ring = _data.rings[i];

        Array<Vec2f> pp;
        for (int j = 0; j < ring.bondEnds.size(); ++j)
            pp.push().copy(_ad(_be(ring.bondEnds[j]).aid).pos);

        for (int j = 0; j < ring.bondEnds.size(); ++j)
            ring.center.add(pp[j]);
        ring.center.scale(1.0f / ring.bondEnds.size());

        //{
        //   TextItem ti;
        //   bprintf(ti.text, "%.2f", angleSum);
        //   ti.color = CWC_BLUE;
        //   ti.fontsize = _settings.labelFont;
        //   _cw.setTextItemSize(ti, ring.center);
        //   _cw.drawTextItemText(ti);
        //}

        float r = -1;
        for (int j = 0; j < ring.bondEnds.size(); ++j)
        {
            Vec2f df;
            BondEnd& be = _be(ring.bondEnds[j]);
            df.diff(pp[j], ring.center);
            float l = fabs(Vec2f::dot(df, be.lnorm));
            if (r < 0 || l < r)
                r = l;
            ring.angles.push(atan2(df.y, df.x));
        }
        ring.radius = r;

        ring.aromatic = true;
        int dblBondCount = 0;
        for (int j = 0; j < ring.bondEnds.size(); ++j)
        {
            int type = _bd(_be(ring.bondEnds[j]).bid).type;
            if (type != BOND_AROMATIC)
                ring.aromatic = false;
            if (type == BOND_DOUBLE)
                dblBondCount++;
        }
        ring.dblBondCount = dblBondCount;
    }

    for (int i = _mol->edgeBegin(); i < _mol->edgeEnd(); i = _mol->edgeNext(i))
    {
        BondDescr& bd = _bd(i);
        BondEnd& be1 = _be(bd.be1);
        BondEnd& be2 = _be(bd.be2);
        bd.inRing = (be1.lRing >= 0 || be2.lRing >= 0);
        bd.aromRing = ((be1.lRing >= 0) ? _data.rings[be1.lRing].aromatic : false) || ((be2.lRing >= 0) ? _data.rings[be2.lRing].aromatic : false);
    }
}

void MoleculeRenderInternal::_prepareLabels()
{
    for (int i = _mol->vertexBegin(); i < _mol->vertexEnd(); i = _mol->vertexNext(i))
        _prepareLabelText(i);
}

void MoleculeRenderInternal::_objCoordTransform(Vec2f& p, const Vec2f& v) const
{
    // shift, mirror of Y axis, scale
    p.set((v.x - _min.x) * _scale, (_max.y - v.y) * _scale);
}

void MoleculeRenderInternal::_objDistTransform(Vec2f& p, const Vec2f& v) const
{
    p.set(v.x * _scale, -v.y * _scale);
}

void MoleculeRenderInternal::_initCoordinates()
{
    Vec2f v;
    for (int i = _mol->vertexBegin(); i < _mol->vertexEnd(); i = _mol->vertexNext(i))
    {
        Vec2f::projectZ(v, _mol->getAtomXyz(i));
        _objCoordTransform(_ad(i).pos, v);
    }
}

void MoleculeRenderInternal::_determineStereoGroupsMode()
{
    const MoleculeStereocenters& sc = _mol->stereocenters;

    _lopt.stereoMode = STEREOGROUPS_HIDE;
    if (_opt.stereoMode == STEREO_STYLE_NONE)
        return;
    bool allAbs = true, singleAndGroup = true, none = true;
    int andGid = -1;
    for (int i = sc.begin(); i < sc.end(); i = sc.next(i))
    {
        int aid, type, gid, pyramid[4];
        sc.get(i, aid, type, gid, pyramid);

        if (type != MoleculeStereocenters::ATOM_ANY)
            none = false;
        if (type != MoleculeStereocenters::ATOM_ABS)
            allAbs = false;
        if (type != MoleculeStereocenters::ATOM_AND || (andGid > 0 && andGid != gid))
            singleAndGroup = false;
        else
            andGid = gid;

        if (!allAbs && !singleAndGroup)
            break;
    }

    if (_opt.stereoMode == STEREO_STYLE_OLD)
    {
        if (singleAndGroup)
            return;

        if (allAbs && !none)
        {

            TextItem& tiChiral = _data.textitems[_pushTextItem(RenderItem::RIT_CHIRAL, CWC_BASE, false)];
            bprintf(tiChiral.text, "Chiral");
            tiChiral.fontsize = FONT_SIZE_LABEL;
            _cw.setTextItemSize(tiChiral);
            Rect2f bbox;
            Vec2f pos;
            _mol->getBoundingBox(bbox);
            _objCoordTransform(pos, Vec2f(bbox.left(), bbox.top()));
            tiChiral.bbp.set(pos.x + (_max.x - _min.x) * _scale - tiChiral.bbsz.x, pos.y - tiChiral.bbsz.y * 2);
            _cw.setSingleSource(CWC_BASE);
            _cw.drawTextItemText(tiChiral, _idle);
            return;
        }
    }

    _lopt.stereoMode = STEREOGROUPS_SHOW;
    int aid, type, groupId, pyramid[4];
    for (int i = sc.begin(); i < sc.end(); i = sc.next(i))
    {
        sc.get(i, aid, type, groupId, pyramid);
        AtomDesc& ad = _ad(aid);

        ad.stereoGroupType = type;
        if (type == MoleculeStereocenters::ATOM_AND || type == MoleculeStereocenters::ATOM_OR)
            ad.stereoGroupNumber = groupId;
    }
}

bool MoleculeRenderInternal::_isSingleHighlighted(int aid)
{
    const Vertex& vertex = _mol->getVertex(aid);
    if (!_vertexIsHighlighted(aid))
        return false;
    if (_opt.highlightedLabelsVisible)
        return true;
    for (int j = vertex.neiBegin(); j < vertex.neiEnd(); j = vertex.neiNext(j))
        if (_edgeIsHighlighted(vertex.neiEdge(j)))
            return false;
    return true;
}

bool MoleculeRenderInternal::_vertexIsHighlighted(int aid)
{
    return _mol->isAtomHighlighted(aid);
}

bool MoleculeRenderInternal::_edgeIsHighlighted(int bid)
{
    return _mol->isBondHighlighted(bid);
}

bool MoleculeRenderInternal::_hasQueryModifiers(int aid)
{
    bool hasConstraints = false;
    QUERY_MOL_BEGIN(_mol);
    QueryMolecule::Atom& qa = qmol.getAtom(aid);
    hasConstraints = qa.hasConstraint(QueryMolecule::ATOM_RING_BONDS) || qa.hasConstraint(QueryMolecule::ATOM_RING_BONDS_AS_DRAWN) ||
                     qa.hasConstraint(QueryMolecule::ATOM_SUBSTITUENTS) || qa.hasConstraint(QueryMolecule::ATOM_SUBSTITUENTS_AS_DRAWN) ||
                     qa.hasConstraint(QueryMolecule::ATOM_UNSATURATION) || qa.hasConstraint(QueryMolecule::ATOM_TOTAL_H);
    QUERY_MOL_END;
    return hasConstraints || _ad(aid).fixed || _ad(aid).exactChange;
}

float _sqr(float a)
{
    return a * a;
}

bool MoleculeRenderInternal::_labelExtendsLeft(int aid)
{
    const AtomDesc& ad = _ad(aid);
    const Vertex& vertex = _mol->getVertex(aid);
    float rightSin = 0, leftSin = 0, upperSin = 0, lowerSin = 0;
    for (int j = vertex.neiBegin(); j < vertex.neiEnd(); j = vertex.neiNext(j))
    {
        Vec2f d(_ad(vertex.neiVertex(j)).pos);
        d.sub(ad.pos);
        d.normalize();
        if (d.x > 0)
            rightSin = std::max(rightSin, d.x);
        else
            leftSin = std::max(leftSin, -d.x);
        if (d.y > 0)
            lowerSin = std::max(lowerSin, d.y);
        else
            upperSin = std::max(upperSin, -d.y);
    }
    const auto weight = [this](float preference, float bondSin) { return preference - (bondSin > _settings.minSin ? bondSin : 0); };
    const float left = weight(LABEL_LEFT_PREFERENCE, leftSin);
    return left > weight(LABEL_RIGHT_PREFERENCE, rightSin) && left > weight(LABEL_UP_PREFERENCE, upperSin) && left > weight(LABEL_DOWN_PREFERENCE, lowerSin);
}

void MoleculeRenderInternal::_initAtomData()
{
    QUERY_MOL_BEGIN(_mol);
    for (int i = 0; i < qmol.fixed_atoms.size(); ++i)
        _ad(i).fixed = true;
    QUERY_MOL_END;
    for (int i = 0; i < _data.exactChanges.size(); ++i)
        if (_data.exactChanges[i])
            _ad(i).exactChange = true;

    for (int i = _mol->vertexBegin(); i < _mol->vertexEnd(); i = _mol->vertexNext(i))
    {
        AtomDesc& ad = _ad(i);
        BaseMolecule& bm = *_mol;
        const Vertex& vertex = bm.getVertex(i);

        // QS_DEF(Array<char>, buf);
        // buf.clear();
        // bm.getAtomDescription(i, buf);
        // printf("%s\n", buf.ptr());

        int atomNumber = bm.getAtomNumber(i);
        QUERY_MOL_BEGIN(_mol);
        if (!QueryMolecule::queryAtomIsRegular(qmol, i))
            atomNumber = -1;
        QUERY_MOL_END;
        if (bm.isPseudoAtom(i))
        {
            ad.type = AtomDesc::TYPE_PSEUDO;
            ad.pseudo.readString(bm.getPseudoAtom(i), true);
        }
        else if (bm.isTemplateAtom(i))
        {
            ad.type = AtomDesc::TYPE_PSEUDO;
            ad.pseudo.readString(bm.getTemplateAtom(i), true);
        }
        else if (atomNumber < 0 || atomNumber == ELEM_RSITE)
        {
            ad.type = AtomDesc::TYPE_QUERY;
        }
        else
        {
            ad.type = AtomDesc::TYPE_REGULAR;
        }

        ad.label = 0;
        if (ad.type == AtomDesc::TYPE_REGULAR)
            ad.label = atomNumber;

        ad.queryLabel = -1;
        if (ad.type == AtomDesc::TYPE_QUERY)
        {
            if (!bm.isRSite(i))
            {
                QUERY_MOL_BEGIN(_mol);
                ad.queryLabel = QueryMolecule::parseQueryAtom(qmol, i, ad.list);
                if (ad.queryLabel < 0)
                {
                    bm.getAtomDescription(i, ad.pseudo);
                    ad.type = AtomDesc::TYPE_PSEUDO;
                    ad.pseudoAtomStringVerbose = true;
                }
                QUERY_MOL_END;
            }
        }

        if (_opt.atomColoring && ad.label > 0)
            ad.color = _cw.getElementColor(ad.label);

        Vec2f h(1, 0);

        int charge = bm.getAtomCharge(i);
        int isotope = bm.getAtomIsotope(i);
        int radical = -1;
        int valence;
        bool query = bm.isQueryMolecule();

        valence = bm.getExplicitValence(i);

        if (!bm.isRSite(i) && !bm.isPseudoAtom(i) && !bm.isTemplateAtom(i))
        {
            radical = bm.getAtomRadical_NoThrow(i, -1);
        }

        bool plainCarbon = ad.label == ELEM_C && charge == (query ? CHARGE_UNKNOWN : 0) && isotope == (query ? -1 : 0) && radical <= 0 && valence == -1 &&
                           !_hasQueryModifiers(i);

        ad.showLabel = true;
        if (_opt.labelMode == LABEL_MODE_ALL || vertex.degree() == 0)
            ;
        else if (_opt.labelMode == LABEL_MODE_NONE)
            ad.showLabel = false;
        else if (plainCarbon && (_opt.labelMode == LABEL_MODE_HETERO || vertex.degree() > 1) && !_isSingleHighlighted(i))
        {
            ad.showLabel = false;
            if (vertex.degree() == 2)
            {
                int k1 = vertex.neiBegin();
                int k2 = vertex.neiNext(k1);
                if (_bd(vertex.neiEdge(k1)).type == _bd(vertex.neiEdge(k2)).type)
                {
                    float dot = Vec2f::dot(_getBondEnd(i, k1).dir, _getBondEnd(i, k2).dir);
                    if (dot < -0.97)
                        ad.showLabel = true;
                }
            }
        }

        int uaid = _atomMappingInv.size() > i ? _atomMappingInv[i] : i;
        if (uaid >= 0)
        {
            if (_data.inversions.size() > uaid)
            {
                ad.inversion = _data.inversions[uaid];
            }
            if (_data.aam.size() > uaid)
            {
                ad.aam = _data.aam[uaid];
            }
        }
    }
}

void MoleculeRenderInternal::_findAnglesOverPi()
{
    for (int i = _mol->vertexBegin(); i < _mol->vertexEnd(); i = _mol->vertexNext(i))
    {
        int rightmost = -1, leftmost = -1;
        const Vertex& vertex = _mol->getVertex(i);
        if (vertex.degree() <= 1)
            continue;
        for (int j = vertex.neiBegin(); j < vertex.neiEnd(); j = vertex.neiNext(j))
        {
            int rbeidx = _getBondEndIdx(i, j);
            BondEnd& rbe = _be(rbeidx);
            if (rbe.lang > M_PI)
            {
                leftmost = rbe.lnei;
                rightmost = rbeidx;
                break;
            }
        }
        if (leftmost < 0)
        {
            for (int j = vertex.neiBegin(); j < vertex.neiEnd(); j = vertex.neiNext(j))
            {
                int rbeidx = _getBondEndIdx(i, j);
                BondEnd& rbe = _be(rbeidx);
                BondEnd& lbe = _be(rbe.lnei);
                if (_bd(rbe.bid).type == BOND_DOUBLE && _bd(lbe.bid).type == BOND_DOUBLE && rbe.lang < M_PI)
                {
                    rightmost = rbeidx;
                    leftmost = rbe.lnei;
                }
            }
        }
        if (leftmost < 0)
        {
            for (int j = vertex.neiBegin(); j < vertex.neiEnd(); j = vertex.neiNext(j))
            {
                BondDescr& bd = _bd(vertex.neiEdge(j));
                if (bd.type == BOND_SINGLE && bd.stereodir == 0)
                    continue;
                BondEnd& be = _getBondEnd(i, j);
                if (be.lsin > 0 && be.rsin > 0 && be.lang + be.rang > M_PI)
                {
                    leftmost = be.lnei;
                    rightmost = be.rnei;
                }
            }
        }
        if (leftmost < 0)
            continue;
        if (!_ad(i).showLabel)
        {
            BondEnd& rmbe = _be(rightmost);
            BondEnd& lmbe = _be(leftmost);
            float dot = Vec2f::dot(rmbe.dir, lmbe.dir);
            if (dot > 0 || 1 + dot < 1e-4)
                continue;
            float ahs = sqrt((1 + dot) / (1 - dot));
            lmbe.offset = rmbe.offset = -ahs * std::min(_bd(lmbe.bid).thickness, _bd(rmbe.bid).thickness) / 2;
        }
    }
}

#ifdef _WIN32
#pragma warning(pop)
#endif
