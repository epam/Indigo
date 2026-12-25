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

#include "base_cpp/scanner.h"
#include "base_cpp/tlscont.h"

#include "base_cpp/tree.h"
#include "molecule/base_molecule.h"
#include "molecule/molecule_sgroups.h"
#include "molecule/molfile_commons.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <iterator>
#include <optional>
#include <set>
#include <string_view>
#include <typeindex>
#include <unordered_map>

using namespace indigo;

static const SGroup::SgType mappingForSgTypes[] = {
    {SGroup::SG_TYPE_GEN, "GEN"}, {SGroup::SG_TYPE_DAT, "DAT"}, {SGroup::SG_TYPE_SUP, "SUP"}, {SGroup::SG_TYPE_SRU, "SRU"}, {SGroup::SG_TYPE_MUL, "MUL"},
    {SGroup::SG_TYPE_MON, "MON"}, {SGroup::SG_TYPE_MER, "MER"}, {SGroup::SG_TYPE_COP, "COP"}, {SGroup::SG_TYPE_CRO, "CRO"}, {SGroup::SG_TYPE_MOD, "MOD"},
    {SGroup::SG_TYPE_GRA, "GRA"}, {SGroup::SG_TYPE_COM, "COM"}, {SGroup::SG_TYPE_MIX, "MIX"}, {SGroup::SG_TYPE_FOR, "FOR"}, {SGroup::SG_TYPE_ANY, "ANY"},
};

static const SGroup::SgType mappingForSgSubtypes[] = {{SGroup::SG_SUBTYPE_ALT, "ALT"}, {SGroup::SG_SUBTYPE_RAN, "RAN"}, {SGroup::SG_SUBTYPE_BLO, "BLO"}};

static const SGroup::SgType mappingForSgConnectivity[] = {{SGroup::HEAD_TO_HEAD, "HH"}, {SGroup::HEAD_TO_TAIL, "HT"}, {SGroup::EITHER, "EU"}};

template <size_t mapping_size>
static const char* codeToString(const SGroup::SgType (&mapping)[mapping_size], int code)
{
    for (const SGroup::SgType& entry : mapping)
    {
        if (code == entry.int_type)
            return entry.str_type;
    }
    return NULL;
}

template <size_t mapping_size>
static int stringToCode(const SGroup::SgType (&mapping)[mapping_size], const char* str)
{
    for (const SGroup::SgType& entry : mapping)
    {
        if (strcasecmp(str, entry.str_type) == 0)
            return entry.int_type;
    }
    return -1;
}

const char* SGroup::typeToString(int sg_type)
{
    return codeToString(mappingForSgTypes, sg_type);
}

int SGroup::getType(const char* sg_type)
{
    return stringToCode(mappingForSgTypes, sg_type);
}

const char* SGroup::subtypeToString(int sg_subtype)
{
    return codeToString(mappingForSgSubtypes, sg_subtype);
}

int SGroup::getSubtype(const char* sg_subtype)
{
    return stringToCode(mappingForSgSubtypes, sg_subtype);
}

const char* SGroup::connectivityToString(int connectivity)
{
    const char* code = codeToString(mappingForSgConnectivity, connectivity);
    return code != NULL ? code : codeToString(mappingForSgConnectivity, SGroup::EITHER);
}

int SGroup::getConnectivity(const char* connectivity)
{
    return stringToCode(mappingForSgConnectivity, connectivity);
}

bool SGroup::typeHasConnectivity(int sg_type)
{
    switch (sg_type)
    {
    case SGroup::SG_TYPE_SRU:
    case SGroup::SG_TYPE_COP:
    case SGroup::SG_TYPE_MON:
    case SGroup::SG_TYPE_MER:
    case SGroup::SG_TYPE_CRO:
    case SGroup::SG_TYPE_MOD:
    case SGroup::SG_TYPE_GRA:
    case SGroup::SG_TYPE_ANY:
    case SGroup::SG_TYPE_GEN:
        return true;
    default:
        return false;
    }
}

bool SGroup::hasBrackets() const
{
    if (brackets.size() == 0)
        return false;
    for (int i = 0; i < brackets.size(); ++i)
        if (isZeroLengthBracket(i))
            return false;
    return true;
}

bool SGroup::holdsAtomsOrBonds() const
{
    return atoms.size() > 0 || getBonds().size() > 0;
}

bool SGroup::holdsMoleculeData(int parent) const
{
    return sgroup_type == SG_TYPE_DAT && !holdsAtomsOrBonds() && xbonds.size() == 0 && parent < 0;
}

bool SGroup::isZeroLengthBracket(int bracket_idx) const
{
    return Vec2f::distSqr(brackets[bracket_idx][0], brackets[bracket_idx][1]) <= EPSILON;
}

SGroup::SGroup()
{
    _reset();
}

SGroup::~SGroup()
{
}

DataSGroup::DataSGroup()
{
    _reset();
}

DataSGroup::~DataSGroup()
{
}

constexpr char DataSGroup::mrv_implicit_h[];
constexpr char DataSGroup::impl_prefix[];

bool DataSGroup::isMrv_implicit()
{
    return name.size() == sizeof(mrv_implicit_h) && strncmp(name.ptr(), mrv_implicit_h, name.size()) == 0;
}

void DataSGroup::setMrv_implicit(int atom_idx, int hydrogens_count)
{
    atoms.push(atom_idx);
    std::string sdata = impl_prefix + std::to_string(hydrogens_count);
    data.readString(sdata.c_str(), true);
    name.readString(mrv_implicit_h, true);
    detached = true;
}

// A value of a field of a data S-group: the text of a molfile, which the model keeps, and its name in KET
struct FieldValue
{
    const char* text;
    const char* name;
};
static const FieldValue FIELD_TYPES[] = {{"F", "FORMATTED"}, {"N", "NUMERIC"}, {"T", "TEXT"}};
static const FieldValue& NUMERIC_FIELD_TYPE = FIELD_TYPES[1];
static const FieldValue& TEXT_FIELD_TYPE = FIELD_TYPES[2];               // what a blank type means
static const FieldValue QUERY_TYPES[] = {{"", "DATA"}, {"IQ", "QUERY"}}; // a blank query type: the field holds data
static const FieldValue& QUERY_TYPE_QUERY = QUERY_TYPES[1];
static const FieldValue QUERY_OPERATORS[] = {{"=", "EQUAL"},          {"<>", "NOT_EQUAL"},      {"<", "LESS"},
                                             {"<=", "LESS_OR_EQUAL"}, {">", "GREATER"},         {">=", "GREATER_OR_EQUAL"},
                                             {"BETWEEN", "BETWEEN"},  {"CONTAINS", "CONTAINS"}, {"LIKE", "LIKE"}};
static const char* const CONTEXTS[] = {"Fragment", "Multifragment", "Bond", "Atom", "Group"};
static const char* const& BOND_CONTEXT = CONTEXTS[2];
static constexpr int MIN_DASP_POSITION = 1;
static constexpr int MAX_DASP_POSITION = 9;
static constexpr int DEFAULT_DASP_POSITION = MIN_DASP_POSITION; // the first position, the default of a molfile and of KET
// The four decimals of F10.4, without its width
static const char* const DISPLAY_COORDINATE_FORMAT = "%.4f";
// Holds any float in that format; snprintf cuts a longer double
static constexpr std::size_t DISPLAY_COORDINATE_TEXT_SIZE = 64;

std::string_view DataSGroup::trimmed(const char* text)
{
    const std::string_view value = text != nullptr ? text : "";
    const auto first = value.find_first_not_of(' ');
    if (first == std::string_view::npos)
        return {};
    return value.substr(first, value.find_last_not_of(' ') - first + 1);
}

static bool equalsIgnoringCase(std::string_view lhs, std::string_view rhs)
{
    return lhs.size() == rhs.size() &&
           std::equal(lhs.begin(), lhs.end(), rhs.begin(), [](char l, char r) { return std::toupper((unsigned char)l) == std::toupper((unsigned char)r); });
}

// The value spelled by the text once trimmed, compared as the field compares its texts; nullptr for any other text
template <std::size_t N, typename Equals>
static const FieldValue* valueByText(const FieldValue (&values)[N], const char* text, Equals equals)
{
    const std::string_view spelled = DataSGroup::trimmed(text);
    const auto found = std::find_if(std::begin(values), std::end(values), [&](const FieldValue& value) { return equals(spelled, value.text); });
    return found != std::end(values) ? found : nullptr;
}

// The value of the name, spelled exactly; nullptr for any other name
template <std::size_t N>
static const FieldValue* valueByName(const FieldValue (&values)[N], const char* name)
{
    if (name == nullptr)
        return nullptr;
    const auto found = std::find_if(std::begin(values), std::end(values), [&](const FieldValue& value) { return std::strcmp(value.name, name) == 0; });
    return found != std::end(values) ? found : nullptr;
}

static const FieldValue* fieldTypeValue(const char* text)
{
    return DataSGroup::trimmed(text).empty() ? &TEXT_FIELD_TYPE : valueByText(FIELD_TYPES, text, std::equal_to<std::string_view>());
}

static const FieldValue* queryTypeValue(const char* text)
{
    return valueByText(QUERY_TYPES, text, std::equal_to<std::string_view>());
}

static const FieldValue* queryOperatorValue(const char* text)
{
    return valueByText(QUERY_OPERATORS, text, equalsIgnoringCase);
}

static const char* valueName(const FieldValue* value)
{
    return value != nullptr ? value->name : nullptr;
}

static const char* valueText(const FieldValue* value)
{
    return value != nullptr ? value->text : nullptr;
}

bool DataSGroup::isValidFieldType(const char* text)
{
    return fieldTypeValue(text) != nullptr;
}

bool DataSGroup::isValidQueryType(const char* text)
{
    return queryTypeValue(text) != nullptr;
}

bool DataSGroup::isValidQueryOperator(const char* text)
{
    return trimmed(text).empty() || queryOperatorValue(text) != nullptr;
}

bool DataSGroup::isValidContext(const char* text)
{
    return text != nullptr && std::any_of(std::begin(CONTEXTS), std::end(CONTEXTS), [text](const char* known) { return std::strcmp(known, text) == 0; });
}

bool DataSGroup::belongsToBond() const
{
    return std::strcmp(textOf(context), BOND_CONTEXT) == 0;
}

const char* DataSGroup::fieldTypeName(const char* text)
{
    return valueName(fieldTypeValue(text));
}

const char* DataSGroup::fieldTypeText(const char* name)
{
    return valueText(valueByName(FIELD_TYPES, name));
}

const char* DataSGroup::queryTypeName(const char* text)
{
    return valueName(queryTypeValue(text));
}

const char* DataSGroup::queryTypeText(const char* name)
{
    return valueText(valueByName(QUERY_TYPES, name));
}

const char* DataSGroup::queryOperatorName(const char* text)
{
    return valueName(queryOperatorValue(text));
}

const char* DataSGroup::queryOperatorText(const char* name)
{
    return valueText(valueByName(QUERY_OPERATORS, name));
}

int DataSGroup::daspPosition() const
{
    return dasp_pos.value_or(DEFAULT_DASP_POSITION);
}

void DataSGroup::setDisplayDefaults()
{
    detached = true;
    relative = false;
}

void DataSGroup::setDisplayInformationDefaults()
{
    setDisplayDefaults();
    display_pos.set(Vec2f(0, 0));
}

void DataSGroup::ensureDisplayInformation()
{
    if (!hasDisplayInformation())
        display_pos.set(Vec2f(0, 0));
}

bool DataSGroup::hasTag() const
{
    const char character = tag.value_or(' ');
    return character != 0 && character != ' ';
}

const char* DataSGroup::textOf(const Array<char>& text)
{
    return text.size() > 0 ? text.ptr() : "";
}

bool DataSGroup::hasText(const Array<char>& text)
{
    return *textOf(text) != 0;
}

bool DataSGroup::isValidDisplayedChars(int count)
{
    return count >= 0 && count <= MAX_DISPLAYED_CHARS;
}

bool DataSGroup::isValidDisplayCoordinate(double coordinate)
{
    return molfileFitsF10_4(coordinate);
}

std::string DataSGroup::displayCoordinateText(double coordinate)
{
    char text[DISPLAY_COORDINATE_TEXT_SIZE];
    snprintf(text, sizeof(text), DISPLAY_COORDINATE_FORMAT, coordinate);
    return text;
}

bool DataSGroup::keepsDisplayCoordinate(double coordinate)
{
    // the text of the value given and of the value display_pos keeps
    return displayCoordinateText(coordinate) == displayCoordinateText(static_cast<float>(coordinate));
}

bool DataSGroup::isValidDaspPosition(int position)
{
    return position >= MIN_DASP_POSITION && position <= MAX_DASP_POSITION;
}

// A decimal number: an optional sign, digits with an optional fraction, an optional exponent
bool DataSGroup::isValidNumber(const char* text)
{
    const std::string_view value = trimmed(text);
    std::size_t pos = 0;
    const auto skipSign = [&]() {
        if (pos < value.size() && (value[pos] == '+' || value[pos] == '-'))
            ++pos;
    };
    const auto skipDigits = [&]() {
        const std::size_t start = pos;
        while (pos < value.size() && std::isdigit((unsigned char)value[pos]))
            ++pos;
        return pos - start;
    };
    skipSign();
    std::size_t mantissa_digits = skipDigits();
    if (pos < value.size() && value[pos] == '.')
    {
        ++pos;
        mantissa_digits += skipDigits();
    }
    if (mantissa_digits == 0)
        return false;
    if (pos < value.size() && (value[pos] == 'e' || value[pos] == 'E'))
    {
        ++pos;
        skipSign();
        if (skipDigits() == 0)
            return false;
    }
    return pos == value.size();
}

bool DataSGroup::holdsNumbers() const
{
    return fieldTypeValue(textOf(type)) == &NUMERIC_FIELD_TYPE && queryTypeValue(textOf(querycode)) != &QUERY_TYPE_QUERY;
}

std::optional<std::string> DataSGroup::lineNotANumber() const
{
    if (!holdsNumbers())
        return std::nullopt;
    std::string_view lines = textOf(data);
    while (!lines.empty())
    {
        const std::size_t end = lines.find('\n');
        const std::string line(lines.substr(0, end));
        if (!line.empty() && !isValidNumber(line.c_str()))
            return line;
        if (end == std::string_view::npos)
            break;
        lines.remove_prefix(end + 1);
    }
    return std::nullopt;
}

Superatom::Superatom()
{
    _reset();
}

Superatom::~Superatom()
{
}

Vec3f Superatom::labelPosition(BaseMolecule& molecule) const
{
    const Vec3f stored = display_position.value_or(Vec3f(0, 0, 0));
    if (std::abs(stored.x) > EPSILON || std::abs(stored.y) > EPSILON || std::abs(stored.z) > EPSILON)
        return stored;

    const std::set<int> own(atoms.begin(), atoms.end());
    const auto is_bonded_outside = [&molecule, &own](int atom) {
        const Vertex& vertex = molecule.getVertex(atom);
        for (int i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
            if (own.count(vertex.neiVertex(i)) == 0)
                return true;
        return false;
    };
    std::vector<int> around;
    std::copy_if(atoms.begin(), atoms.end(), std::back_inserter(around), is_bonded_outside);
    if (around.empty())
        around.assign(atoms.begin(), atoms.end());

    Vec3f middle;
    for (int atom : around)
        middle.add(molecule.getAtomXyz(atom));
    middle.scale(1.f / static_cast<float>(around.size()));
    return middle;
}

RepeatingUnit::RepeatingUnit()
{
    _reset();
}

RepeatingUnit::~RepeatingUnit()
{
}

CopolymerGroup::CopolymerGroup()
{
    _reset();
}

CopolymerGroup::~CopolymerGroup()
{
}

MultipleGroup::MultipleGroup()
{
    _reset();
}

MultipleGroup::~MultipleGroup()
{
}

// _reset() is the one list of a class's own defaults. The constructor and reuse() both take them from it,
// so a pooled slot that is handed out again cannot keep a field of its previous occupant.

void SGroup::_reset()
{
    sgroup_type = SGroup::SG_TYPE_GEN;
    sgroup_subtype = 0;
    connectivity = 0;
    component_order = 0;
    brk_style = 0;
    index = 0;
    ext_index = 0;
    parent_group = 0;
    parent_idx = -1;
    contracted = DisplayOption::Undefined;
    atoms.clear();
    xbonds.clear();
    label.clear();
    brackets.clear();
}

void SGroup::reuse()
{
    _reset();
}

void SGroup::reuse(int sg_type)
{
    reuse(); // virtual: a subclass slot restores its own constructor defaults
    sgroup_type = sg_type;
}

void DataSGroup::_reset()
{
    sgroup_type = SGroup::SG_TYPE_DAT;
    detached = false;
    relative = false;
    display_units = false;
    dasp_pos = DEFAULT_DASP_POSITION;
    num_chars = 0;
    tag = ' ';
    cbonds.clear();
    description.clear();
    name.clear();
    type.clear();
    querycode.clear();
    queryoper.clear();
    data.clear();
    context.clear();
    sa_natreplace.clear();
    display_pos.reset();
}

void DataSGroup::reuse()
{
    SGroup::reuse();
    _reset();
}

void Superatom::_reset()
{
    sgroup_type = SGroup::SG_TYPE_SUP;
    seqid = -1;
    attachment_points.clear();
    bond_connections.clear();
    display_position.set(Vec3f(0, 0, 0));
    unresolved = false;
    sa_class.clear();
    sa_natreplace.clear();
}

void Superatom::reuse()
{
    SGroup::reuse();
    _reset();
}

void RepeatingUnit::_reset()
{
    sgroup_type = SGroup::SG_TYPE_SRU;
}

void RepeatingUnit::reuse()
{
    SGroup::reuse();
    _reset();
}

void CopolymerGroup::_reset()
{
    sgroup_type = SGroup::SG_TYPE_COP;
}

void CopolymerGroup::reuse()
{
    SGroup::reuse();
    _reset();
}

void MultipleGroup::_reset()
{
    sgroup_type = SGroup::SG_TYPE_MUL;
    multiplier = 1;
    parent_atoms.clear();
}

void MultipleGroup::reuse()
{
    SGroup::reuse();
    _reset();
}

IMPL_ERROR(MoleculeSGroups, "molecule sgroups");

MoleculeSGroups::MoleculeSGroups()
{
    _sgroups.clear();
}

MoleculeSGroups::~MoleculeSGroups()
{
    _sgroups.clear();
}

void MoleculeSGroups::clear()
{
    _sgroups.clear();
}

void MoleculeSGroups::clear(int sg_type)
{
    for (int i : _sgroups.indices())
    {
        if (_sgroups.at(i).sgroup_type == sg_type)
            remove(i);
    }
}

void MoleculeSGroups::remove(int idx)
{
    // The pool hands the slot out again; a child still naming it, by pool position or by number, would get the next
    // group as its parent
    for (int child_idx : _childrenOf(idx))
        setParent(child_idx, -1);
    _sgroups.remove(idx);
}

void MoleculeSGroups::removeMovingChildrenToGrandparent(int sgroup_idx)
{
    // Once its children are moved nothing names the slot, so it is freed without a second search
    moveChildrenToGrandparent(sgroup_idx);
    _sgroups.remove(sgroup_idx);
}

void MoleculeSGroups::removeMovingChildrenToAncestors(const std::vector<int>& sgroup_idxs)
{
    if (sgroup_idxs.empty())
        return;
    const std::vector<int> parents = resolveParents();
    std::vector<bool> removed(parents.size(), false);
    for (int idx : sgroup_idxs)
        removed[idx] = true;
    const std::vector<int> nearest_left = nearestAncestors(parents, [&removed](int idx) { return !removed[idx]; });
    for (int i = begin(); i != end(); i = next(i))
    {
        if (!removed[i] && parents[i] >= 0 && removed[parents[i]])
            setParent(i, nearest_left[i]);
    }
    for (int idx = 0; idx < static_cast<int>(removed.size()); idx++)
    {
        if (removed[idx])
            _sgroups.remove(idx);
    }
}

void MoleculeSGroups::moveChildrenToGrandparent(int sgroup_idx)
{
    const std::vector<int> children = _childrenOf(sgroup_idx);
    if (children.empty())
        return;
    const int grandparent_idx = resolveParents()[sgroup_idx];
    for (int child_idx : children)
    {
        // On a cycle of parents through the group the child would become its own parent
        setParent(child_idx, grandparent_idx == child_idx ? -1 : grandparent_idx);
    }
}

int MoleculeSGroups::begin()
{
    return _sgroups.begin();
}

int MoleculeSGroups::end()
{
    return _sgroups.end();
}

int MoleculeSGroups::next(int i)
{
    return _sgroups.next(i);
}

int MoleculeSGroups::addSGroup(const char* sg_type)
{
    int sgroup_type = SGroup::getType(sg_type);

    if (sgroup_type == -1)
        throw Error("Unknown SGroup type = %s", sg_type);

    return addSGroup(sgroup_type);
}

PtrReusablePool<SGroup>::Factory MoleculeSGroups::poolFactory(int sg_type)
{
    switch (sg_type)
    {
    case SGroup::SG_TYPE_DAT:
        return {std::type_index(typeid(DataSGroup)), [](void*) { return std::unique_ptr<SGroup>(std::make_unique<DataSGroup>()); }};
    case SGroup::SG_TYPE_SUP:
        return {std::type_index(typeid(Superatom)), [](void*) { return std::unique_ptr<SGroup>(std::make_unique<Superatom>()); }};
    case SGroup::SG_TYPE_SRU:
        return {std::type_index(typeid(RepeatingUnit)), [](void*) { return std::unique_ptr<SGroup>(std::make_unique<RepeatingUnit>()); }};
    case SGroup::SG_TYPE_MUL:
        return {std::type_index(typeid(MultipleGroup)), [](void*) { return std::unique_ptr<SGroup>(std::make_unique<MultipleGroup>()); }};
    case SGroup::SG_TYPE_COP:
        return {std::type_index(typeid(CopolymerGroup)), [](void*) { return std::unique_ptr<SGroup>(std::make_unique<CopolymerGroup>()); }};
    default:
        // GEN plus MON/MER/CRO/MOD/GRA/COM/MIX/FOR/ANY: all represented by the
        // base SGroup class, so they share a reuse bucket.
        return {std::type_index(typeid(SGroup)), [](void*) { return std::unique_ptr<SGroup>(std::make_unique<SGroup>()); }};
    }
}

int MoleculeSGroups::addSGroup(int sg_type)
{
    return _sgroups.add_t(poolFactory(sg_type), sg_type);
}

SGroup& MoleculeSGroups::getSGroup(int idx)
{
    if (_sgroups.hasElement(idx))
        return _sgroups.at(idx);

    throw Error("Sgroup with index %d is not found", idx);
}

bool MoleculeSGroups::hasSGroup(int idx)
{
    return _sgroups.hasElement(idx);
}

SGroup& MoleculeSGroups::getSGroup(int idx, int sg_type)
{
    int count = -1;
    for (int i : _sgroups.indices())
    {
        if (_sgroups.at(i).sgroup_type == sg_type)
        {
            count++;
            if (count == idx)
                return _sgroups.at(i);
        }
    }
    throw Error("Sgroup index %d or type %d wrong", idx, sg_type);
}

int MoleculeSGroups::getSGroupCount()
{
    return _sgroups.size();
}

int MoleculeSGroups::getSGroupCount(int sg_type)
{
    int count = 0;
    for (int i : _sgroups.indices())
    {
        if (_sgroups.at(i).sgroup_type == sg_type)
            count++;
    }
    return count;
}

void MoleculeSGroups::buildTree(Tree& tree)
{
    // Tree::insert files a parent it has not seen yet as a placeholder and the parent itself as a second node,
    // so a parent goes in before its children. A parent met again on its own chain is a cycle: the group is a root.
    enum class InsertState
    {
        Pending,
        Inserting,
        Inserted
    };
    const std::vector<int> parents = resolveParents();
    std::vector<InsertState> state(parents.size(), InsertState::Pending);
    auto insert = [&](auto&& self, int idx) -> void {
        if (state[idx] != InsertState::Pending)
            return;
        state[idx] = InsertState::Inserting;
        int parent = parents[idx];
        if (parent >= 0 && state[parent] == InsertState::Inserting)
            parent = -1;
        else if (parent >= 0)
            self(self, parent);
        tree.insert(idx, parent);
        state[idx] = InsertState::Inserted;
    };
    for (int i = begin(); i != end(); i = next(i))
        insert(insert, i);
}

std::vector<int> MoleculeSGroups::resolveParents()
{
    std::vector<int> parents(end(), -1);

    // index -> pool position; -1 marks an index two groups share, which names no parent
    std::unordered_map<int, int> position_by_index;
    for (int i = begin(); i != end(); i = next(i))
    {
        const int index = getSGroup(i).index;
        if (index <= 0)
            continue;
        auto inserted = position_by_index.emplace(index, i);
        if (!inserted.second)
            inserted.first->second = -1;
    }

    for (int i = begin(); i != end(); i = next(i))
    {
        const SGroup& sgroup = getSGroup(i);
        const int parent_idx = sgroup.parent_idx.value_or(-1);
        if (hasSGroup(parent_idx))
        {
            parents[i] = parent_idx;
            continue;
        }

        const int parent_group = sgroup.parent_group.value_or(0);
        if (parent_group <= 0)
            continue;

        const auto by_index = position_by_index.find(parent_group);
        if (by_index != position_by_index.end() && by_index->second >= 0)
        {
            parents[i] = by_index->second;
            continue;
        }

        const int position = parent_group - 1;
        if (hasSGroup(position) && getSGroup(position).index == 0)
            parents[i] = position;
    }
    return parents;
}

void MoleculeSGroups::setParent(int sgroup_idx, int parent_idx)
{
    SGroup& sgroup = getSGroup(sgroup_idx);
    sgroup.parent_idx = parent_idx;
    if (sgroup.parent_group.value_or(0) <= 0)
        return;
    if (parent_idx < 0)
    {
        sgroup.parent_group = 0;
        return;
    }
    const int parent_index = getSGroup(parent_idx).index;
    sgroup.parent_group = parent_index > 0 ? parent_index : parent_idx + 1;
}

std::vector<int> MoleculeSGroups::_childrenOf(int sgroup_idx)
{
    std::vector<int> children;
    bool names_a_parent = false;
    for (int i = begin(); i != end() && !names_a_parent; i = next(i))
    {
        const SGroup& sgroup = getSGroup(i);
        names_a_parent = sgroup.parent_idx.value_or(-1) >= 0 || sgroup.parent_group.value_or(0) > 0;
    }
    if (!names_a_parent)
        return children;

    const std::vector<int> parents = resolveParents();
    for (int i = begin(); i != end(); i = next(i))
    {
        if (i != sgroup_idx && parents[i] == sgroup_idx)
            children.push_back(i);
    }
    return children;
}

bool MoleculeSGroups::isPolimer()
{
    return getSGroupCount(SGroup::SG_TYPE_SRU) > 0;
}

void MoleculeSGroups::findSGroups(const char* property, const char* value, Array<int>& sgs)
{
    QS_DEF(Array<int>, s_indices);
    int s_property;
    int s_type;
    int s_int;

    sgs.clear();
    s_indices.clear();

    parseCondition(property, value, s_property, s_type, s_int, s_indices);

    if (s_type == PropertyTypes::PROPERTY_INT)
        findSGroups(s_property, s_int, sgs);
    else if (s_type == PropertyTypes::PROPERTY_STRING)
        findSGroups(s_property, value, sgs);
    else if (s_type == PropertyTypes::PROPERTY_INT_ARRAY)
        findSGroups(s_property, s_indices, sgs);
}

void MoleculeSGroups::parseCondition(const char* property, const char* value, int& s_property, int& s_type, int& s_int, Array<int>& s_indices)
{
    struct Mapping
    {
        const char* property;
        int sg_property;
        int property_type;
    };

    static Mapping mappingForProperties[] = {
        {"SG_TYPE", SGroup::SG_TYPE, PROPERTY_INT},
        {"SG_CLASS", SGroup::SG_CLASS, PROPERTY_STRING},
        {"SG_LABEL", SGroup::SG_LABEL, PROPERTY_STRING},
        {"SG_DISPLAY_OPTION", SGroup::SG_DISPLAY_OPTION, PROPERTY_INT},
        {"SG_BRACKET_STYLE", SGroup::SG_BRACKET_STYLE, PROPERTY_INT},
        {"SG_DATA", SGroup::SG_DATA, PROPERTY_STRING},
        {"SG_DATA_NAME", SGroup::SG_DATA_NAME, PROPERTY_STRING},
        {"SG_DATA_TYPE", SGroup::SG_DATA_TYPE, PROPERTY_STRING},
        {"SG_DATA_DESCRIPTION", SGroup::SG_DATA_DESCRIPTION, PROPERTY_STRING},
        {"SG_DATA_DISPLAY", SGroup::SG_DATA_DISPLAY, PROPERTY_STRING},
        {"SG_DATA_LOCATION", SGroup::SG_DATA_LOCATION, PROPERTY_STRING},
        {"SG_DATA_TAG", SGroup::SG_DATA_TAG, PROPERTY_STRING},
        {"SG_QUERY_CODE", SGroup::SG_QUERY_CODE, PROPERTY_STRING},
        {"SG_QUERY_OPER", SGroup::SG_QUERY_OPER, PROPERTY_STRING},
        {"SG_PARENT", SGroup::SG_PARENT, PROPERTY_INT},
        {"SG_CHILD", SGroup::SG_CHILD, PROPERTY_INT},
        {"SG_ATOMS", SGroup::SG_ATOMS, PROPERTY_INT_ARRAY},
        {"SG_BONDS", SGroup::SG_BONDS, PROPERTY_INT_ARRAY},
    };

    for (int i = 0; i < NELEM(mappingForProperties); i++)
    {
        if (strcasecmp(property, mappingForProperties[i].property) == 0)
        {
            int int_value = 0;
            if (strcasecmp(property, "SG_TYPE") == 0)
            {
                for (int j = 0; j < NELEM(mappingForSgTypes); j++)
                {
                    if (strcasecmp(value, mappingForSgTypes[j].str_type) == 0)
                    {
                        int_value = mappingForSgTypes[j].int_type;
                    }
                }
            }
            else if (value != NULL)
            {
                if (mappingForProperties[i].property_type == PROPERTY_INT)
                {
                    BufferScanner buf_scanner(value);
                    int_value = buf_scanner.readInt();
                }
                else if (mappingForProperties[i].property_type == PROPERTY_BOOL)
                {
                    if (strcasecmp(value, "true") == 0)
                        int_value = 1;
                    else if (strcasecmp(value, "false") == 0)
                        int_value = 0;
                    else
                    {
                        BufferScanner buf_scanner(value);
                        int_value = buf_scanner.readInt();
                    }
                }
                else if (mappingForProperties[i].property_type == PROPERTY_INT_ARRAY)
                {
                    BufferScanner buf_scanner(value);
                    while (!buf_scanner.isEOF())
                    {
                        s_indices.push(buf_scanner.readInt1());
                    }
                }
            }
            s_property = mappingForProperties[i].sg_property;
            s_type = mappingForProperties[i].property_type;
            s_int = int_value;

            return;
        }
    }

    throw Error("unsupported condition property: %s", property);
}

void MoleculeSGroups::findSGroups(int property, int value, Array<int>& sgs)
{
    if (property == SGroup::SG_TYPE)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            if (sg.sgroup_type == value)
            {
                sgs.push(i);
            }
        }
    }
    else if (property == SGroup::SG_BRACKET_STYLE)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            if (sg.brk_style == value)
            {
                sgs.push(i);
            }
        }
    }
    else if (property == SGroup::SG_DISPLAY_OPTION)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            if (sg.sgroup_type == SGroup::SG_TYPE_SUP)
            {
                Superatom& sup = (Superatom&)sg;
                if (sup.contracted == (DisplayOption)value)
                {
                    sgs.push(i);
                }
            }
        }
    }
    else if (property == SGroup::SG_PARENT)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            if (sg.parent_group == value)
            {
                sgs.push(i);
            }
        }
    }
    else if (property == SGroup::SG_CHILD)
    {
        if (!_sgroups.hasElement(value))
            return;

        SGroup& sg = _sgroups.at(value);
        if (sg.parent_group != 0)
        {
            int idx = findSGroupById(sg.parent_group.value());
            if (idx != -1)
                sgs.push(idx);
        }
    }
    else
        throw Error("Unknown or incomaptible value Sgroup property: %d", property);
}

void MoleculeSGroups::findSGroups(int property, const char* str, Array<int>& sgs)
{
    if (property == SGroup::SG_CLASS)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            if (sg.sgroup_type == SGroup::SG_TYPE_SUP)
            {
                Superatom& sa = (Superatom&)sg;
                BufferScanner sc(sa.sa_class);
                if (sc.findWordIgnoreCase(str))
                {
                    sgs.push(i);
                }
            }
        }
    }
    else if (property == SGroup::SG_LABEL)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            BufferScanner sc(sg.label);
            if (sc.findWordIgnoreCase(str))
            {
                sgs.push(i);
            }
        }
    }
    else if (property == SGroup::SG_DATA)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            if (sg.sgroup_type == SGroup::SG_TYPE_DAT)
            {
                DataSGroup& dg = (DataSGroup&)sg;
                BufferScanner sc(dg.data);
                if (sc.findWordIgnoreCase(str))
                {
                    sgs.push(i);
                }
            }
        }
    }
    else if (property == SGroup::SG_DATA_NAME)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            if (sg.sgroup_type == SGroup::SG_TYPE_DAT)
            {
                DataSGroup& dg = (DataSGroup&)sg;
                BufferScanner sc(dg.name);
                if (sc.findWordIgnoreCase(str))
                {
                    sgs.push(i);
                }
            }
        }
    }
    else if (property == SGroup::SG_DATA_TYPE)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            if (sg.sgroup_type == SGroup::SG_TYPE_DAT)
            {
                DataSGroup& dg = (DataSGroup&)sg;
                BufferScanner sc(dg.type);
                if (sc.findWordIgnoreCase(str))
                {
                    sgs.push(i);
                }
            }
        }
    }
    else if (property == SGroup::SG_DATA_DESCRIPTION)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            if (sg.sgroup_type == SGroup::SG_TYPE_DAT)
            {
                DataSGroup& dg = (DataSGroup&)sg;
                BufferScanner sc(dg.description);
                if (sc.findWordIgnoreCase(str))
                {
                    sgs.push(i);
                }
            }
        }
    }
    else if (property == SGroup::SG_DATA_DISPLAY)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            if (sg.sgroup_type == SGroup::SG_TYPE_DAT)
            {
                DataSGroup& dg = (DataSGroup&)sg;
                if (((strcasecmp(str, "detached") == 0) && dg.detached) || ((strcasecmp(str, "attached") == 0) && !dg.detached))
                {
                    sgs.push(i);
                }
            }
        }
    }
    else if (property == SGroup::SG_DATA_LOCATION)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            if (sg.sgroup_type == SGroup::SG_TYPE_DAT)
            {
                DataSGroup& dg = (DataSGroup&)sg;
                if (((strcasecmp(str, "relative") == 0) && dg.relative) || ((strcasecmp(str, "absolute") == 0) && !dg.relative))
                {
                    sgs.push(i);
                }
            }
        }
    }
    else if (property == SGroup::SG_DATA_TAG)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            if (sg.sgroup_type == SGroup::SG_TYPE_DAT)
            {
                DataSGroup& dg = (DataSGroup&)sg;
                if ((strlen(str) == 1) && dg.tag == str[0])
                {
                    sgs.push(i);
                }
            }
        }
    }
    else if (property == SGroup::SG_QUERY_CODE)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            if (sg.sgroup_type == SGroup::SG_TYPE_DAT)
            {
                DataSGroup& dg = (DataSGroup&)sg;
                BufferScanner sc(dg.querycode);
                if (sc.findWordIgnoreCase(str))
                {
                    sgs.push(i);
                }
            }
        }
    }
    else if (property == SGroup::SG_QUERY_OPER)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            if (sg.sgroup_type == SGroup::SG_TYPE_DAT)
            {
                DataSGroup& dg = (DataSGroup&)sg;
                BufferScanner sc(dg.queryoper);
                if (sc.findWordIgnoreCase(str))
                {
                    sgs.push(i);
                }
            }
        }
    }
    else
        throw Error("Unknown or incomaptible value Sgroup property: %d", property);
}

void MoleculeSGroups::findSGroups(int property, Array<int>& indices, Array<int>& sgs)
{
    if (property == SGroup::SG_ATOMS)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            if (_cmpIndices(sg.atoms, indices))
            {
                sgs.push(i);
            }
        }
    }
    else if (property == SGroup::SG_BONDS)
    {
        for (int i : _sgroups.indices())
        {
            SGroup& sg = _sgroups.at(i);
            if (_cmpIndices(sg.getBonds(), indices))
            {
                sgs.push(i);
            }
        }
    }
    else
        throw Error("Unknown or incomaptible value Sgroup property: %d", property);
}

void MoleculeSGroups::registerUnfoldedHydrogen(int idx, int new_h_idx)
{
    for (int i : _sgroups.indices())
    {
        SGroup& sg = _sgroups.at(i);
        if (sg.atoms.find(idx) != -1 && !_isDataOfBond(sg))
        {
            sg.atoms.push(new_h_idx);
        }
    }
}

bool MoleculeSGroups::_isDataOfBond(const SGroup& sgroup)
{
    if (sgroup.sgroup_type != SGroup::SG_TYPE_DAT)
        return false;
    return static_cast<const DataSGroup&>(sgroup).belongsToBond();
}

int MoleculeSGroups::findSGroupById(int id)
{
    for (int i : _sgroups.indices())
    {
        SGroup& sg = _sgroups.at(i);
        if (sg.index == id)
        {
            return i;
        }
    }
    return -1;
}

bool MoleculeSGroups::_cmpIndices(Array<int>& t_inds, Array<int>& q_inds)
{
    for (int i = 0; i < q_inds.size(); i++)
    {
        if (t_inds.find(q_inds[i]) == -1)
            return false;
    }
    return true;
}

// Returns SGroups in serialization order: roots first, then descendants by depth.
// The order is stable inside each depth level, and new_parent_index is resolved after
// the final serialized indexes are known.
std::vector<SGroupInfo> MoleculeSGroups::getOrderedSGroups()
{
    std::vector<SGroupInfo> infos;
    std::vector<int> pool_positions;
    std::unordered_map<int, int> pool_index_to_info_index;
    const int sgroup_count = getSGroupCount();
    infos.reserve(sgroup_count);
    pool_positions.reserve(sgroup_count);
    pool_index_to_info_index.reserve(sgroup_count);

    // Phase 1: collect SGroups in pool order.
    for (int i = begin(); i != end(); i = next(i))
    {
        pool_index_to_info_index[i] = static_cast<int>(infos.size());
        infos.push_back({getSGroup(i), i, 0, 0});
        pool_positions.push_back(i);
    }

    // Phase 2: each parent as an entry in the collected info array.
    const std::vector<int> parents = resolveParents();
    std::vector<int> parent_info_index(infos.size(), -1);
    for (int info_index = 0; info_index < static_cast<int>(infos.size()); info_index++)
    {
        const int parent = parents[pool_positions[info_index]];
        if (parent >= 0)
            parent_info_index[info_index] = pool_index_to_info_index.at(parent);
    }

    // Phase 3: run DFS over parent links to resolve depth and reject cycles.
    // Emission remains level-ordered: roots first, then children, then grandchildren.
    std::vector<int> depth(infos.size(), -1);
    enum class VisitState
    {
        NotVisited,
        Visiting,
        Visited
    };
    std::vector<VisitState> state(infos.size(), VisitState::NotVisited);

    auto resolve_depth = [&](auto&& self, int info_index) -> int {
        if (state[info_index] == VisitState::Visiting)
            throw Error("SGroup parent hierarchy contains a cycle");
        if (state[info_index] == VisitState::Visited)
            return depth[info_index];

        state[info_index] = VisitState::Visiting;
        const int parent_info = parent_info_index[info_index];
        depth[info_index] = parent_info >= 0 ? self(self, parent_info) + 1 : 0;
        state[info_index] = VisitState::Visited;
        return depth[info_index];
    };

    for (int info_index = 0; info_index < static_cast<int>(infos.size()); info_index++)
    {
        if (state[info_index] == VisitState::NotVisited)
        {
            resolve_depth(resolve_depth, info_index);
        }
    }

    // Phase 4: emit by depth while preserving source order for SGroups at the same depth.
    std::vector<int> ordered_info_indexes;
    ordered_info_indexes.reserve(infos.size());
    for (int info_index = 0; info_index < static_cast<int>(infos.size()); info_index++)
        ordered_info_indexes.push_back(info_index);

    std::stable_sort(ordered_info_indexes.begin(), ordered_info_indexes.end(), [&](int left, int right) { return depth[left] < depth[right]; });

    // Phase 5: assign serialized indexes and materialize result entries.
    for (int i = 0; i < static_cast<int>(ordered_info_indexes.size()); i++)
        infos[ordered_info_indexes[i]].new_index = i + 1;

    std::vector<SGroupInfo> result;
    result.reserve(ordered_info_indexes.size());
    for (int info_index : ordered_info_indexes)
    {
        SGroupInfo& info = infos[info_index];
        info.new_parent_index = parent_info_index[info_index] >= 0 ? infos[parent_info_index[info_index]].new_index : 0;
        result.push_back(info);
    }
    return result;
}
