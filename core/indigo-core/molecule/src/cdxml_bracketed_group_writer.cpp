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

#include <tinyxml2.h>

#include "layout/sgroup_nesting.h"
#include "molecule/CDXCommons.h"
#include "molecule/base_molecule.h"
#include "molecule/cdxml_sgroup_usage.h"
#include "molecule/molecule_sgroups.h"
#include "molecule/sgroup_bracket_label.h"

using namespace indigo;
using namespace tinyxml2;

namespace
{
    const int SQUARE_BRACKET_STYLE = 0;

    // The label as ChemDraw writes it in api/tests/integration/tests/formats/molecules/cdxml2/sgroups.cdxml: a text
    // of 7.5 points that starts 3.75 points to the right of the lower end of the closing bracket and 2.2 below it
    const char* const LABEL_TAG_NAME = "bracketusage";
    const char* const LABEL_TAG_TYPE = "String";
    const float LABEL_FONT_SIZE = 7.5f;
    const Vec2f LABEL_FROM_LOWER_END(3.75f, 2.2f);
    const int LABEL_FONT = 3;
    const int LABEL_COLOR = 0;
}

CdxmlBracketedGroupWriter::CdxmlBracketedGroupWriter(BaseMolecule& molecule, const std::map<int, int>& atom_ids, const std::map<int, int>& bond_ids,
                                                     const Vec2f& offset, float scale, int& last_id)
    : _molecule(molecule), _atom_ids(atom_ids), _bond_ids(bond_ids), _offset(offset), _scale(scale), _last_id(last_id)
{
}

void CdxmlBracketedGroupWriter::write(XMLElement& parent)
{
    _findHolders();
    const std::vector<int> on_the_page = _heldBy(ON_THE_PAGE);
    for (int sgroup_idx : on_the_page)
        _writeGraphics(parent, sgroup_idx);
    for (int sgroup_idx : on_the_page)
        _writeGroup(parent, sgroup_idx);
}

void CdxmlBracketedGroupWriter::_findHolders()
{
    MoleculeSGroups& sgroups = _molecule.sgroups;
    for (int i = sgroups.begin(); i != sgroups.end(); i = sgroups.next(i))
    {
        const SGroup& sgroup = sgroups.getSGroup(i);
        if (SGroupNesting::isBracketed(sgroup.sgroup_type) && sgroup.atoms.size() > 0)
            _holder_by_sgroup[i] = ON_THE_PAGE;
    }

    const std::vector<int> parents = sgroups.resolveParents();
    for (auto& [sgroup_idx, holder] : _holder_by_sgroup)
    {
        if (_holder_by_sgroup.count(parents[sgroup_idx]) > 0)
            holder = parents[sgroup_idx];
    }

    // Parents read from a file can form a loop: a group in one is written on the page
    for (auto& [sgroup_idx, holder] : _holder_by_sgroup)
    {
        size_t depth = 0;
        for (int up = holder; up != ON_THE_PAGE && depth <= _holder_by_sgroup.size(); up = _holder_by_sgroup.at(up))
            ++depth;
        if (depth > _holder_by_sgroup.size())
            holder = ON_THE_PAGE;
    }
}

std::vector<int> CdxmlBracketedGroupWriter::_heldBy(int holder) const
{
    std::vector<int> held;
    for (const auto& [sgroup_idx, held_by] : _holder_by_sgroup)
    {
        if (held_by == holder)
            held.push_back(sgroup_idx);
    }
    return held;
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
    tag->SetAttribute("TagType", LABEL_TAG_TYPE);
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

    std::vector<std::vector<int>> crossing_bonds(brackets.size());
    for (int i = 0; i < sgroup.xbonds.size(); ++i)
        crossing_bonds[_bracketOf(sgroup.xbonds[i], brackets)].push_back(sgroup.xbonds[i]);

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
    const auto bond_id = _bond_ids.find(edge_idx);
    if (bond_id == _bond_ids.end())
        return;
    const Edge& edge = _molecule.getEdge(edge_idx);
    const int inner_atom = sgroup.atoms.find(edge.beg) >= 0 ? edge.beg : edge.end;
    XMLElement& crossing_bond = _addElement(attachment, "crossingbond");
    crossing_bond.SetAttribute("BondID", bond_id->second);
    crossing_bond.SetAttribute("InnerAtomID", _atom_ids.at(inner_atom));
}

size_t CdxmlBracketedGroupWriter::_bracketOf(int edge_idx, const std::vector<Bracket>& brackets) const
{
    const Edge& edge = _molecule.getEdge(edge_idx);
    const Vec2f begin = _atomOnPage(edge.beg), end = _atomOnPage(edge.end);
    for (size_t i = 0; i < brackets.size(); ++i)
    {
        if (Vec2f::segmentsIntersect(begin, end, brackets[i].line.from, brackets[i].line.to))
            return i;
    }

    Vec2f middle;
    middle.lineCombin2(begin, 0.5f, end, 0.5f);
    size_t nearest = 0;
    for (size_t i = 1; i < brackets.size(); ++i)
    {
        if (Vec2f::distPointSegment(middle, brackets[i].line.from, brackets[i].line.to) <
            Vec2f::distPointSegment(middle, brackets[nearest].line.from, brackets[nearest].line.to))
            nearest = i;
    }
    return nearest;
}

void CdxmlBracketedGroupWriter::_setUsageAndRepeatPattern(XMLElement& element, const SGroup& sgroup)
{
    element.SetAttribute("BracketUsage", kBracketUsageIntToName.at(CdxmlSGroupUsage::bracketUsage(sgroup)).c_str());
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
    const CDXBracketType type = sgroup.brk_style.value_or(SQUARE_BRACKET_STYLE) == SQUARE_BRACKET_STYLE ? kCDXBracketType_Square : kCDXBracketType_Round;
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
