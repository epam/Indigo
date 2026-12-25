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

#include "molecule/cdxml_bracketed_group_writer.h"

#include <algorithm>
#include <tinyxml2.h>

#include "molecule/CDXCommons.h"
#include "molecule/base_molecule.h"
#include "molecule/cdxml_sgroup_usage.h"
#include "molecule/molecule_sgroups.h"
#include "molecule/sgroup_bracket_label.h"

using namespace indigo;
using namespace tinyxml2;

namespace
{
    // The label as ChemDraw writes it in api/tests/integration/tests/formats/molecules/cdxml2/sgroups.cdxml
    const char* const LABEL_TAG_NAME = "bracketusage";
    const float LABEL_FONT_SIZE = 7.5f;
    const Vec2f LABEL_FROM_LOWER_END(3.75f, 2.2f);
    const int LABEL_FONT = 3;
    const int LABEL_COLOR = 0;
    // On the page, where a bond is 30 long
    const float DISTANCE_TOLERANCE = 0.01f;
}

CdxmlBracketedGroupWriter::CdxmlBracketedGroupWriter(BaseMolecule& molecule, const std::map<int, int>& atom_ids, const std::map<int, int>& bond_ids,
                                                     const Vec2f& offset, float scale, int& last_id)
    : _molecule(molecule), _atom_ids(atom_ids), _bond_ids(bond_ids), _offset(offset), _scale(scale), _last_id(last_id)
{
}

void CdxmlBracketedGroupWriter::write(XMLElement& parent)
{
    _findHolders();
    const std::vector<int>& on_the_page = _heldBy(ON_THE_PAGE);
    for (int sgroup_idx : on_the_page)
        _writeGraphics(parent, sgroup_idx);
    for (int sgroup_idx : on_the_page)
        _writeGroup(parent, sgroup_idx);
}

bool CdxmlBracketedGroupWriter::hasGroupWithoutBrackets(BaseMolecule& molecule)
{
    MoleculeSGroups& sgroups = molecule.sgroups;
    for (int i = sgroups.begin(); i != sgroups.end(); i = sgroups.next(i))
    {
        const SGroup& sgroup = sgroups.getSGroup(i);
        if (_isWritten(sgroup) && !sgroup.hasBrackets())
            return true;
    }
    return false;
}

bool CdxmlBracketedGroupWriter::_isWritten(const SGroup& sgroup)
{
    return CdxmlSGroupUsage::bracketUsage(sgroup).has_value() && sgroup.atoms.size() > 0;
}

void CdxmlBracketedGroupWriter::_findHolders()
{
    MoleculeSGroups& sgroups = _molecule.sgroups;
    std::vector<int> written;
    for (int i = sgroups.begin(); i != sgroups.end(); i = sgroups.next(i))
    {
        const SGroup& sgroup = sgroups.getSGroup(i);
        if (_isWritten(sgroup))
        {
            _holder_by_sgroup[i] = ON_THE_PAGE;
            written.push_back(i);
        }
    }

    const std::vector<int> parents = sgroups.resolveParents();
    for (int sgroup_idx : written)
    {
        if (_holder_by_sgroup.count(parents[sgroup_idx]) > 0)
            _holder_by_sgroup[sgroup_idx] = parents[sgroup_idx];
    }
    _cutLoops(written, parents);

    for (int sgroup_idx : written)
        _held_by_holder[_holder_by_sgroup.at(sgroup_idx)].push_back(sgroup_idx);
}

void CdxmlBracketedGroupWriter::_cutLoops(const std::vector<int>& written, const std::vector<int>& parents)
{
    enum class Walk
    {
        NotYet,
        Walking,
        Done
    };
    std::unordered_map<int, Walk> walk;
    for (int start : written)
    {
        std::vector<int> path;
        int up = start;
        while (up >= 0 && walk[up] == Walk::NotYet)
        {
            walk[up] = Walk::Walking;
            path.push_back(up);
            up = parents[up];
        }
        if (up >= 0 && walk[up] == Walk::Walking)
        {
            for (auto member = std::find(path.begin(), path.end(), up); member != path.end(); ++member)
            {
                if (_holder_by_sgroup.count(*member) > 0)
                    _holder_by_sgroup[*member] = ON_THE_PAGE;
            }
        }
        for (int sgroup_idx : path)
            walk[sgroup_idx] = Walk::Done;
    }
}

const std::vector<int>& CdxmlBracketedGroupWriter::_heldBy(int holder) const
{
    static const std::vector<int> nothing;
    const auto held = _held_by_holder.find(holder);
    return held != _held_by_holder.end() ? held->second : nothing;
}

void CdxmlBracketedGroupWriter::_writeGraphics(XMLElement& parent, int sgroup_idx)
{
    const SGroup& sgroup = _molecule.sgroups.getSGroup(sgroup_idx);
    std::vector<BracketLine> lines;
    for (int i = 0; i < sgroup.brackets.size(); ++i)
    {
        if (!sgroup.isZeroLengthBracket(i))
            lines.push_back({_onPage(sgroup.brackets[i][0]), _onPage(sgroup.brackets[i][1])});
    }
    _faceInside(lines);

    if (!lines.empty())
    {
        const SGroupBrackets brackets(lines);
        const BracketLine& closing = brackets.closing();
        for (const BracketLine& line : brackets.all())
        {
            XMLElement& graphic = _addElement(parent, "graphic");
            const std::string ends =
                std::to_string(line.from.x) + " " + std::to_string(line.from.y) + " " + std::to_string(line.to.x) + " " + std::to_string(line.to.y);
            graphic.SetAttribute("BoundingBox", ends.c_str());
            graphic.SetAttribute("GraphicType", kCDXPropGraphicTypeIDToStr.at(kCDXGraphicType_Bracket).c_str());
            graphic.SetAttribute("BracketType", _bracketType(sgroup));
            if (&line == &closing)
            {
                _setUsageAndRepeatPattern(graphic, sgroup);
                _writeLabel(graphic, sgroup, SGroupBrackets::lowerEnd(line));
            }
            _brackets_by_sgroup[sgroup_idx].push_back({line, _last_id});
        }
    }

    for (int nested : _heldBy(sgroup_idx))
        _writeGraphics(parent, nested);
}

void CdxmlBracketedGroupWriter::_writeLabel(XMLElement& graphic, const SGroup& sgroup, const Vec2f& lower_end)
{
    const std::string label = SGroupBracketLabel::text(sgroup);
    XMLElement* tag = graphic.GetDocument()->NewElement("objecttag");
    graphic.LinkEndChild(tag);
    tag->SetAttribute("TagType", kCDXPropObjectTagTypeIDToStr.at(kCDXObjectTagType_String).c_str());
    tag->SetAttribute("Name", LABEL_TAG_NAME);
    tag->SetAttribute("Value", label.c_str());

    XMLElement* text = graphic.GetDocument()->NewElement("t");
    tag->LinkEndChild(text);
    const std::string position = std::to_string(lower_end.x + LABEL_FROM_LOWER_END.x) + " " + std::to_string(lower_end.y + LABEL_FROM_LOWER_END.y);
    text->SetAttribute("p", position.c_str());

    XMLElement* style = graphic.GetDocument()->NewElement("s");
    text->LinkEndChild(style);
    style->SetAttribute("font", LABEL_FONT);
    style->SetAttribute("size", LABEL_FONT_SIZE);
    style->SetAttribute("color", LABEL_COLOR);
    style->LinkEndChild(graphic.GetDocument()->NewText(label.c_str()));
}

void CdxmlBracketedGroupWriter::_writeGroup(XMLElement& parent, int sgroup_idx)
{
    const SGroup& sgroup = _molecule.sgroups.getSGroup(sgroup_idx);
    XMLElement& group = _addElement(parent, "bracketedgroup");
    group.SetAttribute("BracketedObjectIDs", _atomIds(sgroup).c_str());
    _setUsageAndRepeatPattern(group, sgroup);
    if (sgroup.sgroup_type == SGroup::SG_TYPE_SRU)
        group.SetAttribute("SRULabel", SGroupBracketLabel::text(sgroup).c_str());
    if (sgroup.hasComponentOrder())
        group.SetAttribute("ComponentOrder", sgroup.component_order);

    for (int nested : _heldBy(sgroup_idx))
        _writeGroup(group, nested);
    _writeAttachments(group, sgroup, _brackets_by_sgroup[sgroup_idx]);
}

void CdxmlBracketedGroupWriter::_writeAttachments(XMLElement& group, const SGroup& sgroup, const std::vector<Bracket>& brackets)
{
    if (brackets.empty())
    {
        if (sgroup.xbonds.size() == 0)
            return;
        XMLElement& attachment = _addElement(group, "bracketattachment");
        for (int i = 0; i < sgroup.xbonds.size(); ++i)
            _writeCrossingBond(attachment, sgroup, sgroup.xbonds[i]);
        return;
    }

    const std::vector<std::vector<int>> crossing_bonds = _crossingBonds(sgroup, brackets);
    for (size_t i = 0; i < brackets.size(); ++i)
    {
        XMLElement& attachment = _addElement(group, "bracketattachment");
        attachment.SetAttribute("GraphicID", brackets[i].graphic_id);
        for (int edge_idx : crossing_bonds[i])
            _writeCrossingBond(attachment, sgroup, edge_idx);
    }
}

void CdxmlBracketedGroupWriter::_writeCrossingBond(XMLElement& attachment, const SGroup& sgroup, int edge_idx)
{
    XMLElement& crossing_bond = _addElement(attachment, "crossingbond");
    crossing_bond.SetAttribute("BondID", _bond_ids.at(edge_idx));
    crossing_bond.SetAttribute("InnerAtomID", _atom_ids.at(_innerAtom(sgroup, edge_idx)));
}

int CdxmlBracketedGroupWriter::_innerAtom(const SGroup& sgroup, int edge_idx) const
{
    const Edge& edge = _molecule.getEdge(edge_idx);
    return sgroup.atoms.find(edge.beg) >= 0 ? edge.beg : edge.end;
}

std::vector<std::vector<int>> CdxmlBracketedGroupWriter::_crossingBonds(const SGroup& sgroup, const std::vector<Bracket>& brackets) const
{
    std::vector<std::vector<int>> crossing_bonds(brackets.size());
    if (brackets.size() == 2 && sgroup.xbonds.size() == 2)
    {
        const int first = sgroup.xbonds[0], second = sgroup.xbonds[1];
        const float first_to_0 = _distance(first, brackets[0]), first_to_1 = _distance(first, brackets[1]);
        const float second_to_0 = _distance(second, brackets[0]), second_to_1 = _distance(second, brackets[1]);
        const bool both_cross_one_bracket = first_to_0 + second_to_0 == 0 || first_to_1 + second_to_1 == 0;
        const bool from_one_atom = _innerAtom(sgroup, first) == _innerAtom(sgroup, second);
        if (from_one_atom || !both_cross_one_bracket)
        {
            // On a vertical chain the two sums are equal, and rounding must not choose
            const bool swap = second_to_0 + first_to_1 < first_to_0 + second_to_1 - DISTANCE_TOLERANCE;
            crossing_bonds[0].push_back(swap ? second : first);
            crossing_bonds[1].push_back(swap ? first : second);
            return crossing_bonds;
        }
    }

    for (int i = 0; i < sgroup.xbonds.size(); ++i)
    {
        size_t nearest = 0;
        for (size_t j = 1; j < brackets.size(); ++j)
        {
            if (_distance(sgroup.xbonds[i], brackets[j]) < _distance(sgroup.xbonds[i], brackets[nearest]))
                nearest = j;
        }
        crossing_bonds[nearest].push_back(sgroup.xbonds[i]);
    }
    return crossing_bonds;
}

float CdxmlBracketedGroupWriter::_distance(int edge_idx, const Bracket& bracket) const
{
    const Edge& edge = _molecule.getEdge(edge_idx);
    const Vec2f begin = _atomOnPage(edge.beg), end = _atomOnPage(edge.end);
    if (Vec2f::segmentsIntersect(begin, end, bracket.line.from, bracket.line.to))
        return 0;

    Vec2f middle;
    middle.lineCombin2(begin, 0.5f, end, 0.5f);
    return Vec2f::distPointSegment(middle, bracket.line.from, bracket.line.to);
}

void CdxmlBracketedGroupWriter::_setUsageAndRepeatPattern(XMLElement& element, const SGroup& sgroup)
{
    element.SetAttribute("BracketUsage", kBracketUsageIntToName.at(CdxmlSGroupUsage::bracketUsage(sgroup).value()).c_str());
    if (!SGroup::typeHasConnectivity(sgroup.sgroup_type))
        return;
    CDXPolymerRepeatPattern pattern = kCDXPolymerRepeatPattern_EitherUnknown;
    if (sgroup.connectivity == SGroup::HEAD_TO_TAIL)
        pattern = kCDXPolymerRepeatPattern_HeadToTail;
    else if (sgroup.connectivity == SGroup::HEAD_TO_HEAD)
        pattern = kCDXPolymerRepeatPattern_HeadToHead;
    element.SetAttribute("PolymerRepeatPattern", kCDXPropPolymerRepeatPatternIDToStr.at(pattern).c_str());
}

const char* CdxmlBracketedGroupWriter::_bracketType(const SGroup& sgroup)
{
    const CDXBracketType type =
        sgroup.brk_style.value_or(SGroup::BRACKET_STYLE_SQUARE) == SGroup::BRACKET_STYLE_ROUND ? kCDXBracketType_Round : kCDXBracketType_Square;
    return kCDXPropBracketTypeIDToStr.at(type).c_str();
}

XMLElement& CdxmlBracketedGroupWriter::_addElement(XMLElement& parent, const char* name)
{
    XMLElement* element = parent.GetDocument()->NewElement(name);
    parent.LinkEndChild(element);
    element->SetAttribute("id", ++_last_id);
    return *element;
}

std::string CdxmlBracketedGroupWriter::_atomIds(const SGroup& sgroup) const
{
    std::string ids;
    for (int i = 0; i < sgroup.atoms.size(); ++i)
    {
        if (i > 0)
            ids += " ";
        ids += std::to_string(_atom_ids.at(sgroup.atoms[i]));
    }
    return ids;
}

Vec2f CdxmlBracketedGroupWriter::_onPage(const Vec2f& point) const
{
    return Vec2f((point.x + _offset.x) * _scale, -(point.y + _offset.y) * _scale);
}

Vec2f CdxmlBracketedGroupWriter::_atomOnPage(int atom_idx) const
{
    const Vec3f& position = _molecule.getAtomXyz(atom_idx);
    return _onPage(Vec2f(position.x, position.y));
}

void CdxmlBracketedGroupWriter::_faceInside(std::vector<BracketLine>& brackets)
{
    Vec2f inside;
    for (const BracketLine& bracket : brackets)
        inside += (bracket.from + bracket.to) / (2.f * static_cast<float>(brackets.size()));
    for (BracketLine& bracket : brackets)
    {
        Vec2f along, middle_to_inside;
        along.diff(bracket.to, bracket.from);
        middle_to_inside.diff(inside, (bracket.from + bracket.to) / 2.f);
        // The page is y down, so the right of `along` is where the cross product is positive
        if (Vec2f::cross(along, middle_to_inside) < 0)
            std::swap(bracket.from, bracket.to);
    }
}
