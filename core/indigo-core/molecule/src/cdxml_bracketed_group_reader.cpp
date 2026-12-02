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

#include "molecule/cdxml_bracketed_group_reader.h"

#include <algorithm>
#include <unordered_set>

#include "layout/sgroup_layout.h"
#include "molecule/base_molecule.h"
#include "molecule/cdxml_sgroup_usage.h"
#include "molecule/molecule_cdxml_loader.h"
#include "molecule/molecule_sgroups.h"
#include "molecule/sgroup_bracket_label.h"

using namespace indigo;

namespace
{
    const CDXBracketType BRACKET_TYPE_WHEN_ABSENT = kCDXBracketType_RoundPair;
}

CdxmlBracketedGroupReader::CdxmlBracketedGroupReader(BaseMolecule& molecule, const std::unordered_map<int, int>& atom_idx_by_id,
                                                     const std::unordered_map<int, std::vector<int>>& atoms_by_abbreviation_id,
                                                     const std::unordered_map<int, int>& edge_idx_by_bond_id,
                                                     const std::unordered_map<int, CdxmlBracketGraphic>& graphic_by_id)
    : _molecule(molecule), _atom_idx_by_id(atom_idx_by_id), _atoms_by_abbreviation_id(atoms_by_abbreviation_id), _edge_idx_by_bond_id(edge_idx_by_bond_id),
      _graphic_by_id(graphic_by_id)
{
}

bool CdxmlBracketedGroupReader::reads(const CdxmlBracket& group) const
{
    const std::optional<int> usage = _usage(group);
    return usage.has_value() && CdxmlSGroupUsage::sgroupType(usage.value()).has_value();
}

std::optional<int> CdxmlBracketedGroupReader::read(const CdxmlBracket& group)
{
    const std::vector<int> atoms = _atoms(group);
    if (atoms.empty())
        return std::nullopt;

    const int usage = _usage(group).value();
    const int sgroup_idx = _molecule.sgroups.addSGroup(CdxmlSGroupUsage::sgroupType(usage).value());
    SGroup& sgroup = _molecule.sgroups.getSGroup(sgroup_idx);

    const std::optional<int> subtype = CdxmlSGroupUsage::sgroupSubtype(usage);
    if (subtype.has_value())
        sgroup.sgroup_subtype = subtype.value();

    for (int atom_idx : atoms)
        sgroup.atoms.push(atom_idx);
    _addCrossingBonds(sgroup, group);
    _addBrackets(sgroup, group);
    _setProperties(sgroup, group);
    return sgroup_idx;
}

std::vector<const CdxmlBracketGraphic*> CdxmlBracketedGroupReader::_graphics(const CdxmlBracket& group) const
{
    std::vector<const CdxmlBracketGraphic*> graphics;
    for (int graphic_id : group.graphic_ids)
    {
        const auto graphic = _graphic_by_id.find(graphic_id);
        if (graphic != _graphic_by_id.end() && std::find(graphics.begin(), graphics.end(), &graphic->second) == graphics.end())
            graphics.push_back(&graphic->second);
    }
    return graphics;
}

std::optional<int> CdxmlBracketedGroupReader::_usage(const CdxmlBracket& group) const
{
    if (group.usage.has_value())
        return group.usage;
    for (const CdxmlBracketGraphic* graphic : _graphics(group))
    {
        if (graphic->usage.has_value())
            return graphic->usage;
    }
    return std::nullopt;
}

int CdxmlBracketedGroupReader::_repeatPattern(const CdxmlBracket& group) const
{
    if (group.repeat_pattern.has_value())
        return group.repeat_pattern.value();
    for (const CdxmlBracketGraphic* graphic : _graphics(group))
    {
        if (graphic->repeat_pattern.has_value())
            return graphic->repeat_pattern.value();
    }
    return RepeatingUnit::HEAD_TO_TAIL;
}

std::vector<int> CdxmlBracketedGroupReader::_atoms(const CdxmlBracket& group) const
{
    std::vector<int> atoms;
    std::unordered_set<int> added;
    auto add = [&atoms, &added](int atom_idx) {
        if (added.insert(atom_idx).second)
            atoms.push_back(atom_idx);
    };
    for (const AutoInt& object_id : group.bracketed_list)
    {
        if (const auto atom = _atom_idx_by_id.find(object_id); atom != _atom_idx_by_id.end())
            add(atom->second);
        else if (const auto abbreviation = _atoms_by_abbreviation_id.find(object_id); abbreviation != _atoms_by_abbreviation_id.end())
        {
            for (int atom_idx : abbreviation->second)
                add(atom_idx);
        }
    }
    return atoms;
}

void CdxmlBracketedGroupReader::_addCrossingBonds(SGroup& sgroup, const CdxmlBracket& group) const
{
    for (int bond_id : group.crossing_bond_ids)
    {
        const auto edge = _edge_idx_by_bond_id.find(bond_id);
        if (edge != _edge_idx_by_bond_id.end())
            sgroup.xbonds.push(edge->second);
    }
}

void CdxmlBracketedGroupReader::_addBrackets(SGroup& sgroup, const CdxmlBracket& group) const
{
    const std::vector<const CdxmlBracketGraphic*> graphics = _graphics(group);
    if (graphics.empty())
    {
        _addBracketPlaceholders(sgroup);
        return;
    }

    for (const CdxmlBracketGraphic* graphic : graphics)
    {
        if (_isPair(*graphic))
            SGroupLayout::setBrackets(sgroup, Rect2f(graphic->first_end, graphic->second_end));
        else
        {
            Vec2f* bracket = sgroup.brackets.push();
            bracket[0] = graphic->first_end;
            bracket[1] = graphic->second_end;
        }
    }
    sgroup.brk_style = _style(*graphics.front());
}

void CdxmlBracketedGroupReader::_addBracketPlaceholders(SGroup& sgroup)
{
    for (int i = 0; i < 2; ++i)
    {
        Vec2f* bracket = sgroup.brackets.push();
        bracket[0].set(0, 0);
        bracket[1].set(0, 0);
    }
}

void CdxmlBracketedGroupReader::_setProperties(SGroup& sgroup, const CdxmlBracket& group) const
{
    if (sgroup.sgroup_type == SGroup::SG_TYPE_SRU)
        sgroup.label.readString(group.label.empty() ? SGroupBracketLabel::REPEATING_UNIT_WITHOUT_LABEL : group.label.c_str(), true);

    if (SGroup::typeHasConnectivity(sgroup.sgroup_type))
        sgroup.connectivity = _repeatPattern(group);

    if (sgroup.sgroup_type == SGroup::SG_TYPE_COM && group.component_order > 0)
        sgroup.component_order = group.component_order;
}

bool CdxmlBracketedGroupReader::_isPair(const CdxmlBracketGraphic& graphic)
{
    const CDXBracketType type = graphic.type.value_or(BRACKET_TYPE_WHEN_ABSENT);
    return type == kCDXBracketType_RoundPair || type == kCDXBracketType_SquarePair || type == kCDXBracketType_CurlyPair;
}

int CdxmlBracketedGroupReader::_style(const CdxmlBracketGraphic& graphic)
{
    const CDXBracketType type = graphic.type.value_or(BRACKET_TYPE_WHEN_ABSENT);
    return type == kCDXBracketType_Round || type == kCDXBracketType_RoundPair ? SGroup::BRACKET_STYLE_ROUND : SGroup::BRACKET_STYLE_SQUARE;
}
