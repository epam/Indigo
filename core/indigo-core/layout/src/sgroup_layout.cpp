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

#include "layout/sgroup_layout.h"

#include <algorithm>
#include <cmath>

#include "layout/sgroup_nesting.h"
#include "molecule/base_molecule.h"

using namespace indigo;

SGroupLayout::SGroupLayout(BaseMolecule& molecule) : SGroupLayout(molecule, DEFAULT_FONT_SIZE)
{
    _measuresByBonds = true;
}

SGroupLayout::SGroupLayout(BaseMolecule& molecule, float font_size, LABEL_MODE label_mode, float bond_length)
    : _molecule(molecule), _fontSize(font_size), _labelMode(label_mode), _bondLength(bond_length)
{
    MoleculeSGroups& sgroups = molecule.sgroups;
    bool has_bracketed = false;
    _initialAtomCounts.assign(sgroups.end(), 0);
    for (int i = sgroups.begin(); i != sgroups.end(); i = sgroups.next(i))
    {
        const SGroup& sgroup = sgroups.getSGroup(i);
        if (SGroupNesting::isBracketed(sgroup.sgroup_type))
        {
            has_bracketed = true;
            _initialAtomCounts[i] = sgroup.atoms.size();
        }
        if (sgroup.sgroup_type != SGroup::SG_TYPE_DAT)
            continue;
        const DataSGroup& value = static_cast<const DataSGroup&>(sgroup);
        if (value.display_pos.has_value())
            _initialValues.emplace(i, value.display_pos.value());
    }
    if (!has_bracketed && _initialValues.empty())
        return;
    _initialAtoms.resize(molecule.vertexEnd());
    for (int i = molecule.vertexBegin(); i != molecule.vertexEnd(); i = molecule.vertexNext(i))
        _initialAtoms[i] = _position(i);
}

float SGroupLayout::labelFontSizeInAngstroms(const LayoutOptions& options)
{
    return options.fontSize > EPSILON ? options.getFontSizeInAngstroms() : DEFAULT_FONT_SIZE;
}

void SGroupLayout::update()
{
    _placeBrackets(Placing::NEEDED);
    _moveValues();
}

void SGroupLayout::placeBracketsAnew()
{
    _placeBrackets(Placing::ALL);
}

void SGroupLayout::replaceUnfitBrackets()
{
    _placeBrackets(Placing::UNFIT);
}

void SGroupLayout::_placeBrackets(Placing placing)
{
    MoleculeSGroups& sgroups = _molecule.sgroups;
    std::vector<bool> to_place(sgroups.end(), false);
    bool any_to_place = false;
    for (int i = sgroups.begin(); i != sgroups.end(); i = sgroups.next(i))
    {
        if (placing == Placing::NEEDED ? _needsBrackets(i) : _isBracketedWithAtoms(sgroups.getSGroup(i)))
        {
            to_place[i] = true;
            any_to_place = true;
        }
    }
    if (!any_to_place || _allAtomsAtOnePoint())
        return;
    if (_measuresByBonds)
    {
        _bondLength = _meanBondLength();
        _fontSize = DEFAULT_FONT_SIZE * _bondLength;
    }
    const SGroupNesting nesting(_molecule);
    const std::map<int, int> contracted = placing == Placing::UNFIT ? _contractedSuperatomsByAtom() : std::map<int, int>();
    for (int sgroup_idx : nesting.bracketedDeepestFirst())
    {
        if (!to_place[sgroup_idx] || (placing == Placing::UNFIT && _hasFittingBrackets(nesting, contracted, sgroup_idx)))
            continue;
        setBrackets(sgroups.getSGroup(sgroup_idx), _bracketsBox(nesting, sgroup_idx));
    }
}

void SGroupLayout::_moveValues()
{
    if (_initialValues.empty())
        return;
    const std::vector<int> parents = _molecule.sgroups.resolveParents();
    for (const auto& [sgroup_idx, initial] : _initialValues)
    {
        // Removing atoms removes a group whose atoms all went
        if (!_molecule.sgroups.hasSGroup(sgroup_idx))
            continue;
        DataSGroup& value = static_cast<DataSGroup&>(_molecule.sgroups.getSGroup(sgroup_idx));
        const SGroup* reference = _referenceGroup(value, parents[sgroup_idx]);
        if (reference == nullptr || !_hasMoved(*reference))
            continue;
        // A whole-molecule move has carried it with the scale, which the fit of a single atom could not give
        if (_standApart(value.display_pos.value(), initial))
            continue;
        _moveValue(value, *reference);
    }
}

void SGroupLayout::_moveValue(DataSGroup& value, const SGroup& reference) const
{
    Vec3f point = value.displayPoint([this](int atom) { return _initialPosition(atom).value_or(_position(atom)); });
    point.transformPoint(_fitOfAtoms(reference));
    value.setDisplayPoint(point.projectZ(), [this](int atom) { return _position(atom); });
}

bool SGroupLayout::_isBracketedWithAtoms(const SGroup& sgroup)
{
    return SGroupNesting::isBracketed(sgroup.sgroup_type) && sgroup.atoms.size() > 0;
}

bool SGroupLayout::_needsBrackets(int sgroup_idx) const
{
    const SGroup& sgroup = _molecule.sgroups.getSGroup(sgroup_idx);
    if (!_isBracketedWithAtoms(sgroup))
        return false;
    return !sgroup.hasBrackets() || _hasMoved(sgroup) || _hasGainedAtoms(sgroup) || _hasLostAtoms(sgroup_idx);
}

bool SGroupLayout::_hasFittingBrackets(const SGroupNesting& nesting, const std::map<int, int>& contracted, int sgroup_idx) const
{
    const SGroup& sgroup = _molecule.sgroups.getSGroup(sgroup_idx);
    if (sgroup.brackets.size() != 2 || !sgroup.hasBrackets() || !_isVertical(sgroup, 0) || !_isVertical(sgroup, 1))
        return false;

    const Rect2f first(sgroup.brackets[0][0], sgroup.brackets[0][1]);
    const Rect2f second(sgroup.brackets[1][0], sgroup.brackets[1][1]);
    const std::map<int, Vec2f> label_positions = _labelPositionsByAtom(sgroup, contracted);
    const auto drawn_point = [this, &label_positions](int atom) {
        const auto label_position = label_positions.find(atom);
        const Vec2f position = label_position != label_positions.end() ? label_position->second : _position(atom);
        return Rect2f(position, position);
    };
    Rect2f atoms = drawn_point(sgroup.atoms[0]);
    for (int atom : sgroup.atoms)
    {
        atoms.extend(drawn_point(atom));
        if (label_positions.count(atom) > 0)
            continue;
        const Rect2f label = _atomBox(atom);
        if (label.intersects(first) || label.intersects(second))
            return false;
    }

    const auto at_atoms_height = [&atoms](const Rect2f& bracket) { return bracket.bottom() <= atoms.top() && atoms.bottom() <= bracket.top(); };
    const Rect2f pair(first, second);
    const auto stands_around = [&pair](const Rect2f& box) { return pair.left() < box.left() && box.right() < pair.right(); };
    if (!at_atoms_height(first) || !at_atoms_height(second) || !stands_around(atoms))
        return false;
    for (int child_idx : nesting.children(sgroup_idx))
    {
        const std::optional<Rect2f> child_brackets = _spannedByBrackets(_molecule.sgroups.getSGroup(child_idx));
        if (child_brackets.has_value() && !stands_around(*child_brackets))
            return false;
    }
    return true;
}

bool SGroupLayout::_hasMoved(const SGroup& sgroup) const
{
    for (int atom : sgroup.atoms)
    {
        const std::optional<Vec2f> initial = _initialPosition(atom);
        if (initial.has_value() && _standApart(_position(atom), *initial))
            return true;
    }
    return false;
}

bool SGroupLayout::_hasGainedAtoms(const SGroup& sgroup) const
{
    return std::any_of(sgroup.atoms.begin(), sgroup.atoms.end(), [this](int atom) { return !_initialPosition(atom).has_value(); });
}

bool SGroupLayout::_hasLostAtoms(int sgroup_idx) const
{
    return sgroup_idx < static_cast<int>(_initialAtomCounts.size()) && _molecule.sgroups.getSGroup(sgroup_idx).atoms.size() < _initialAtomCounts[sgroup_idx];
}

bool SGroupLayout::_standApart(const Vec2f& first, const Vec2f& second)
{
    return Vec2f::distSqr(first, second) > EPSILON;
}

float SGroupLayout::_meanBondLength() const
{
    const std::set<int> copies = _copiesInMultipleGroups();
    double sum = 0;
    int count = 0;
    for (int i = _molecule.edgeBegin(); i != _molecule.edgeEnd(); i = _molecule.edgeNext(i))
    {
        const Edge& edge = _molecule.getEdge(i);
        if (copies.count(edge.beg) > 0 || copies.count(edge.end) > 0)
            continue;
        sum += Vec2f::dist(_position(edge.beg), _position(edge.end));
        ++count;
    }
    const float mean = count > 0 ? static_cast<float>(sum / count) : 0.f;
    return mean > EPSILON ? mean : LayoutOptions::DEFAULT_BOND_LENGTH;
}

// The copies lie on the atoms they repeat: a bond that joins two repeats has no length or runs back across the unit
std::set<int> SGroupLayout::_copiesInMultipleGroups() const
{
    std::set<int> copies;
    MoleculeSGroups& sgroups = _molecule.sgroups;
    for (int i = sgroups.begin(); i != sgroups.end(); i = sgroups.next(i))
    {
        if (sgroups.getSGroup(i).sgroup_type != SGroup::SG_TYPE_MUL)
            continue;
        const MultipleGroup& group = static_cast<const MultipleGroup&>(sgroups.getSGroup(i));
        const std::set<int> repeated(group.parent_atoms.begin(), group.parent_atoms.end());
        // A file can leave out which atoms are repeated
        if (repeated.empty())
            continue;
        for (int atom : group.atoms)
            if (repeated.count(atom) == 0)
                copies.insert(atom);
    }
    return copies;
}

std::map<int, int> SGroupLayout::_contractedSuperatomsByAtom() const
{
    std::map<int, int> contracted;
    MoleculeSGroups& sgroups = _molecule.sgroups;
    for (int i = sgroups.begin(); i != sgroups.end(); i = sgroups.next(i))
    {
        const SGroup& sgroup = sgroups.getSGroup(i);
        if (sgroup.sgroup_type != SGroup::SG_TYPE_SUP || sgroup.contracted.value_or(DisplayOption::Undefined) == DisplayOption::Expanded)
            continue;
        for (int atom : sgroup.atoms)
            contracted.emplace(atom, i);
    }
    return contracted;
}

// Only for the superatoms the group holds whole: a group inside a superatom is drawn when it is expanded
std::map<int, Vec2f> SGroupLayout::_labelPositionsByAtom(const SGroup& sgroup, const std::map<int, int>& contracted) const
{
    std::map<int, std::set<int>> held;
    for (int atom : sgroup.atoms)
        if (const auto superatom = contracted.find(atom); superatom != contracted.end())
            held[superatom->second].insert(atom);

    std::map<int, Vec2f> positions;
    for (const auto& [superatom_idx, atoms] : held)
    {
        const Superatom& superatom = static_cast<const Superatom&>(_molecule.sgroups.getSGroup(superatom_idx));
        if (static_cast<int>(atoms.size()) < superatom.atoms.size())
            continue;
        const Vec2f position = _labelPosition(superatom);
        for (int atom : atoms)
            positions.emplace(atom, position);
    }
    return positions;
}

// Where the renderer puts the label: the stored position, or the middle of the atoms bonded outside the superatom, or
// that of all its atoms
Vec2f SGroupLayout::_labelPosition(const Superatom& superatom) const
{
    const Vec3f stored = superatom.display_position.value_or(Vec3f(0, 0, 0));
    if (std::abs(stored.x) > EPSILON || std::abs(stored.y) > EPSILON || std::abs(stored.z) > EPSILON)
        return Vec2f(stored.x, stored.y);

    const std::set<int> own(superatom.atoms.begin(), superatom.atoms.end());
    Vec2f sum, sum_of_bonded;
    int bonded = 0;
    for (int atom : superatom.atoms)
    {
        const Vec2f position = _position(atom);
        sum.add(position);
        const Vertex& vertex = _molecule.getVertex(atom);
        for (int i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
        {
            if (own.count(vertex.neiVertex(i)) == 0)
            {
                sum_of_bonded.add(position);
                ++bonded;
                break;
            }
        }
    }
    if (bonded == 0)
        return sum * (1.f / superatom.atoms.size());
    return sum_of_bonded * (1.f / bonded);
}

Vec2f SGroupLayout::_position(int atom) const
{
    Vec2f position;
    Vec2f::projectZ(position, _molecule.getAtomXyz(atom));
    return position;
}

std::optional<Vec2f> SGroupLayout::_initialPosition(int atom) const
{
    if (atom < 0 || atom >= static_cast<int>(_initialAtoms.size()))
        return std::nullopt;
    return _initialAtoms[atom];
}

const SGroup* SGroupLayout::_referenceGroup(const DataSGroup& value, int parent) const
{
    if (value.originAtom() >= 0)
        return &value;
    if (value.relative)
        return nullptr;

    if (parent < 0 || _molecule.sgroups.getSGroup(parent).atoms.size() == 0)
        return nullptr;
    return &_molecule.sgroups.getSGroup(parent);
}

Transform3f SGroupLayout::_fitOfAtoms(const SGroup& sgroup) const
{
    std::vector<Vec3f> before, after;
    before.reserve(sgroup.atoms.size());
    after.reserve(sgroup.atoms.size());
    for (int atom : sgroup.atoms)
    {
        const std::optional<Vec2f> initial = _initialPosition(atom);
        if (!initial.has_value())
            continue;
        before.emplace_back(*initial);
        after.emplace_back(_position(atom));
    }
    Transform3f fit;
    fit.bestFit(static_cast<int>(before.size()), before.data(), after.data(), nullptr);
    return fit;
}

bool SGroupLayout::_allAtomsAtOnePoint() const
{
    if (_molecule.vertexCount() < 2)
        return false;
    const Vec3f& first = _molecule.getAtomXyz(_molecule.vertexBegin());
    for (int i = _molecule.vertexNext(_molecule.vertexBegin()); i != _molecule.vertexEnd(); i = _molecule.vertexNext(i))
    {
        const Vec3f& other = _molecule.getAtomXyz(i);
        if (std::abs(other.x - first.x) > EPSILON || std::abs(other.y - first.y) > EPSILON)
            return false;
    }
    return true;
}

Rect2f SGroupLayout::_bracketsBox(const SGroupNesting& nesting, int sgroup_idx) const
{
    Rect2f box = _enlarged(_atomsBox(_molecule.sgroups.getSGroup(sgroup_idx)), HORIZONTAL_MARGIN * _bondLength, VERTICAL_MARGIN * _bondLength);
    for (int child_idx : nesting.children(sgroup_idx))
        if (const std::optional<Rect2f> child_brackets = _spannedByBrackets(_molecule.sgroups.getSGroup(child_idx)))
            box.extend(_enlarged(*child_brackets, HORIZONTAL_SPACE * _bondLength, VERTICAL_SPACE * _bondLength));
    return box;
}

Rect2f SGroupLayout::_atomsBox(const SGroup& sgroup) const
{
    Rect2f box = _atomBox(sgroup.atoms[0]);
    for (int atom : sgroup.atoms)
        box.extend(_atomBox(atom));
    return box;
}

Rect2f SGroupLayout::_atomBox(int atom) const
{
    Vec2f bottom_left, top_right;
    _molecule.getAtomBoundingBox(atom, _fontSize, _labelMode, bottom_left, top_right);
    return Rect2f(bottom_left, top_right);
}

bool SGroupLayout::_isVertical(const SGroup& sgroup, int bracket_idx)
{
    const Vec2f* bracket = sgroup.brackets[bracket_idx];
    return std::abs(bracket[1].x - bracket[0].x) <= EPSILON * std::abs(bracket[1].y - bracket[0].y);
}

std::optional<Rect2f> SGroupLayout::_spannedByBrackets(const SGroup& sgroup)
{
    if (!sgroup.hasBrackets())
        return std::nullopt;
    Rect2f box(sgroup.brackets[0][0], sgroup.brackets[0][1]);
    for (int i = 1; i < sgroup.brackets.size(); ++i)
        box.extend(Rect2f(sgroup.brackets[i][0], sgroup.brackets[i][1]));
    return box;
}

Rect2f SGroupLayout::_enlarged(const Rect2f& box, float horizontal, float vertical)
{
    return Rect2f(Vec2f(box.left() - horizontal, box.bottom() - vertical), Vec2f(box.right() + horizontal, box.top() + vertical));
}

// The opening bracket comes first and runs up, the closing one runs down. The renderer depends on neither: it finds
// the closing bracket by position
void SGroupLayout::setBrackets(SGroup& sgroup, const Rect2f& box)
{
    sgroup.brackets.clear();
    Vec2f* opening = sgroup.brackets.push();
    opening[0].set(box.left(), box.bottom());
    opening[1].set(box.left(), box.top());
    Vec2f* closing = sgroup.brackets.push();
    closing[0].set(box.right(), box.top());
    closing[1].set(box.right(), box.bottom());
}
