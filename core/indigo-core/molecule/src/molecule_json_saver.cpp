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

#include <cstring>
#include <iomanip>
#include <memory>
#include <optional>
#include <set>
#include <sstream>

#include "layout/molecule_layout.h"

#include "molecule/ket_keys.h"
#include "molecule/molecule.h"
#include "molecule/molecule_cip_calculator.h"
#include "molecule/molecule_json_saver.h"
#include "molecule/molecule_savers.h"
#include "molecule/molecule_substructure_matcher.h"
#include "molecule/monomer_commons.h"
#include "molecule/monomers_template_library.h"
#include "molecule/parse_utils.h"

#include "molecule/query_molecule.h"
#include "molecule/smiles_loader.h"
#include "molecule/smiles_saver.h"
#include "reaction/pathway_reaction.h"
#include "reaction/reaction_multistep_detector.h"

#include <base_cpp/scanner.h>

#ifdef _MSC_VER
#pragma warning(push, 4)
#endif

using namespace indigo;
using namespace rapidjson;

IMPL_ERROR(MoleculeJsonSaver, "molecule json saver");

void dumpAtoms(BaseMolecule& mol)
{
    for (auto i : mol.vertices())
    {
        Array<char> buff;
        mol.getAtomSymbol(i, buff);
        printf("%s,", buff.ptr());
    }
    printf("\n");
}

void mergeMappings(Array<int>& dest, Array<int>& src)
{
    for (int i = 0; i < dest.size(); ++i)
    {
        int atom_idx = dest[i];
        if (atom_idx > -1 && atom_idx < src.size())
            dest[i] = src[atom_idx];
        else
            dest[i] = -1;
    }
}

void printMappings(Array<int>& mapping)
{
    for (int i = 0; i < mapping.size(); ++i)
    {
        printf("%d ", mapping[i]);
    }
    printf("\n");
}

MoleculeJsonSaver::MoleculeJsonSaver(Output& output)
    : _output(output), _pmol(nullptr), _pqmol(nullptr), add_stereo_desc(false), pretty_json(false), use_native_precision(false), native_precision(-1),
      ket_version(KETVersion1), add_reaction_data(false)
{
}

MoleculeJsonSaver::MoleculeJsonSaver(Output& output, ReactionMultistepDetector& rmd) : MoleculeJsonSaver(output)
{
    _rmd = rmd;
}

void MoleculeJsonSaver::parseFormatMode(const char* version_str, KETVersion& version)
{
    version = parseKETVersion(version_str);
}

void MoleculeJsonSaver::saveFormatMode(KETVersion& version, Array<char>& output)
{
    std::string ver;
    ver += std::to_string(version.major) + "." + std::to_string(version.minor) + "." + std::to_string(version.patch);
    output.readString(ver.c_str(), true);
}

void MoleculeJsonSaver::saveSGroups(BaseMolecule& mol, JsonWriter& writer)
{
    auto sgroup_infos = mol.sgroups.getOrderedSGroups();
    int sGroupsCount = static_cast<int>(sgroup_infos.size());
    bool componentDefined = false;
    if (mol.isQueryMolecule())
    {
        QueryMolecule& qmol = static_cast<QueryMolecule&>(mol);
        for (int i = 0; i < qmol.components.size(); ++i)
        {
            if (qmol.components[i] > 0)
            {
                componentDefined = true;
                sGroupsCount++;
                break;
            }
        }
    }

    if (sGroupsCount > 0)
    {
        // A group carries an id only when a nested group refers to it, so a structure without nesting is saved as before
        std::unordered_set<int> parent_ids;
        for (const auto& info : sgroup_infos)
        {
            if (info.new_parent_index > 0)
                parent_ids.insert(info.new_parent_index);
        }

        writer.Key(KetKeySGroups);
        writer.StartArray();
        // holds the objects of KET 2.1 built for the data S-groups, for the whole array
        Value::AllocatorType allocator;
        for (const auto& info : sgroup_infos)
            saveSGroup(mol, info, writer, parent_ids.count(info.new_index) > 0 ? info.new_index : NO_KET_ID, allocator);
        // save queryComponent
        if (mol.isQueryMolecule() && componentDefined)
        {
            QueryMolecule& qmol = static_cast<QueryMolecule&>(mol);
            writer.StartObject();
            writer.Key("type");
            writer.String(KetSGroupQueryComponent);
            writer.Key("atoms");
            writer.StartArray();
            for (int i = 0; i < qmol.vertexCount(); i++)
            {
                if (i < qmol.components.size() && qmol.components[i] > 0)
                {
                    writer.Int(i);
                }
            }
            writer.EndArray();
            writer.EndObject();
        }
        writer.EndArray();
    }
}

// A molfile may list an atom of a group twice, and the KET reader refuses that: each atom is written once
static void saveSGroupAtoms(const Array<int>& atoms, JsonWriter& writer)
{
    std::unordered_set<int> written;
    writer.StartArray();
    for (int atom : atoms)
    {
        if (written.insert(atom).second)
            writer.Int(atom);
    }
    writer.EndArray();
}

// KET reads a group without the key as square, so square brackets are not written
static void saveBrackets(const SGroup& sgroup, JsonWriter& writer)
{
    const int brk_style = sgroup.brk_style.value_or(SGroup::BRACKET_STYLE_SQUARE);
    const char* name = ketBracketName(brk_style);
    if (brk_style == SGroup::BRACKET_STYLE_SQUARE || name == nullptr)
        return;
    writer.Key(KetKeyBrackets);
    writer.StartObject();
    for (const char* key : {KetKeyOpening, KetKeyClosing})
    {
        writer.Key(key);
        writer.StartObject();
        writer.Key(KetKeyType);
        writer.String(name);
        writer.EndObject();
    }
    writer.EndObject();
}

// A text of a data S-group that is set; one the model keeps blank is not written
static void saveTextIfSet(const char* key, const Array<char>& text, JsonWriter& writer)
{
    if (DataSGroup::hasText(text))
    {
        writer.Key(key);
        writer.String(DataSGroup::textOf(text));
    }
}

// The name KET gives a value of the model, or the value itself when it is outside the names: KET keeps such a
// value as it is, a molfile refuses it when it is written
static const char* nameOrText(const char* name, const char* text)
{
    return name != nullptr ? name : text;
}

// dataFieldDescription of KET 2.1: fieldName and every field with a default always, by its value or the default,
// the units and the operator when set; an enum by its name, a value outside the names as it is
void MoleculeJsonSaver::saveDataFieldDescription(const DataSGroup& dsg, JsonWriter& writer)
{
    writer.Key(KetKeyDataFieldDescription);
    writer.StartObject();
    writer.Key(KetKeyFieldName);
    writer.String(DataSGroup::textOf(dsg.name));
    const char* type = DataSGroup::textOf(dsg.type);
    writer.Key(KetKeyFieldValueType);
    writer.String(nameOrText(DataSGroup::fieldTypeName(type), type));
    saveTextIfSet(KetKeyFieldUnits, dsg.description, writer);
    const char* querycode = DataSGroup::textOf(dsg.querycode);
    writer.Key(KetKeyQueryType);
    writer.String(nameOrText(DataSGroup::queryTypeName(querycode), querycode));
    if (DataSGroup::hasText(dsg.queryoper))
    {
        const char* queryoper = DataSGroup::textOf(dsg.queryoper);
        writer.Key(KetKeyQueryOperator);
        writer.String(nameOrText(DataSGroup::queryOperatorName(queryoper), queryoper));
    }
    writer.EndObject();
}

// dataDisplayInformation of KET 2.1 for a value with display information, position as KET counts it: every field with
// a default, the tag when set
static Value dataDisplayInformationOf(const DataSGroup& dsg, const Vec2f& position, Value::AllocatorType& allocator)
{
    Value point(kObjectType);
    point.AddMember(StringRef(KetKeyX), Value(position.x), allocator);
    point.AddMember(StringRef(KetKeyY), Value(position.y), allocator);
    Value object(kObjectType);
    object.AddMember(StringRef(KetKeyPosition), point, allocator);
    object.AddMember(StringRef(KetKeyDisplay), StringRef(dsg.detached ? KetDisplayDetached : KetDisplayAttached), allocator);
    object.AddMember(StringRef(KetKeyPlacement), StringRef(dsg.relative ? KetPlacementRelative : KetPlacementAbsolute), allocator);
    object.AddMember(StringRef(KetKeyDisplayUnits), Value(dsg.display_units), allocator);
    object.AddMember(StringRef(KetKeyDisplayedChars), Value(dsg.displayedChars()), allocator);
    if (dsg.hasTag())
        object.AddMember(StringRef(KetKeyFieldTag), Value(std::string{dsg.tag.value()}.c_str(), allocator), allocator);
    object.AddMember(StringRef(KetKeyDaspPosition), Value(dsg.daspPosition()), allocator);
    return object;
}

void MoleculeJsonSaver::writeObject(JsonWriter& writer, const Value& object)
{
    writer.StartObject();
    for (const auto& member : object.GetObject())
    {
        writer.Key(member.name.GetString());
        const Value& value = member.value;
        if (value.IsObject())
            writeObject(writer, value);
        else if (value.IsString())
            writer.String(value.GetString());
        else if (value.IsBool())
            writer.Bool(value.GetBool());
        else if (value.IsInt())
            writer.Int(value.GetInt());
        else
            writeFloat(writer, value.GetFloat());
    }
    writer.EndObject();
}

// The field keys of KET 2.0: fieldName always, any other only when set, each the text the model keeps
void MoleculeJsonSaver::saveDataFieldKeysV2_0(const DataSGroup& dsg, JsonWriter& writer)
{
    writer.Key(KetKeyFieldNameV2_0);
    writer.String(DataSGroup::textOf(dsg.name));
    saveTextIfSet(KetKeyFieldTypeV2_0, dsg.description, writer);
    saveTextIfSet(KetKeyQueryTypeV2_0, dsg.querycode, writer);
    saveTextIfSet(KetKeyQueryOpV2_0, dsg.queryoper, writer);
}

// The display keys of KET 2.0 that dataDisplayInformation of KET 2.1 spells, as ket_keys.h pairs them: the position
// as x and y, display true for ATTACHED, placement false for RELATIVE, the tag, a character count other than all of
// them; none for a value without the object
void MoleculeJsonSaver::saveDataDisplayKeysV2_0(const Value& display_information, JsonWriter& writer)
{
    if (display_information.ObjectEmpty())
        return;
    const Value& position = display_information[KetKeyPosition];
    writer.Key(KetKeyXV2_0);
    writeFloat(writer, position[KetKeyX].GetFloat());
    writer.Key(KetKeyYV2_0);
    writeFloat(writer, position[KetKeyY].GetFloat());
    if (std::strcmp(display_information[KetKeyDisplay].GetString(), KetDisplayAttached) == 0)
    {
        writer.Key(KetKeyDisplayV2_0);
        writer.Bool(true);
    }
    if (std::strcmp(display_information[KetKeyPlacement].GetString(), KetPlacementRelative) == 0)
    {
        writer.Key(KetKeyPlacementV2_0);
        writer.Bool(false);
    }
    if (display_information.HasMember(KetKeyFieldTag))
    {
        writer.Key(KetKeyTagV2_0);
        writer.String(display_information[KetKeyFieldTag].GetString());
    }
    const int displayed_chars = display_information[KetKeyDisplayedChars].GetInt();
    if (displayed_chars > 0)
    {
        writer.Key(KetKeyDisplayedCharsV2_0);
        writer.Int(displayed_chars);
    }
}

void MoleculeJsonSaver::saveSGroup(BaseMolecule& mol, const SGroupInfo& info, JsonWriter& writer, int id, Value::AllocatorType& allocator)
{
    SGroup& sgroup = info.sgroup;
    writer.StartObject();
    writer.Key(KetKeyType);
    writer.String(SGroup::typeToString(sgroup.sgroup_type));
    writer.Key(KetKeyAtoms);
    // the atoms of a multiple group are those of its repeating unit
    saveSGroupAtoms(sgroup.sgroup_type == SGroup::SG_TYPE_MUL ? static_cast<MultipleGroup&>(sgroup).parent_atoms : sgroup.atoms, writer);

    switch (sgroup.sgroup_type)
    {
    case SGroup::SG_TYPE_GEN:
        break;
    case SGroup::SG_TYPE_DAT: {
        DataSGroup& dsg = (DataSGroup&)sgroup;
        saveTextIfSet(KetKeyFieldData, dsg.data, writer);
        saveTextIfSet(KetKeyContext, dsg.context, writer);

        Vec2f position = dsg.displayPosition();
        if (dsg.relative)
            position -= mol.getDataSGroupFirstAtomToCentre(info.sgroup_idx);
        // the display object only for a value with display information; the keys of KET 2.0 are what the objects spell
        const Value display_information = dsg.hasDisplayInformation() ? dataDisplayInformationOf(dsg, position, allocator) : Value(kObjectType);
        if (ket_version >= KETVersion2_1)
        {
            saveDataFieldDescription(dsg, writer);
            if (!display_information.ObjectEmpty())
            {
                writer.Key(KetKeyDataDisplayInformation);
                writeObject(writer, display_information);
            }
        }
        saveDataFieldKeysV2_0(dsg, writer);
        saveDataDisplayKeysV2_0(display_information, writer);
    }
    break;
    case SGroup::SG_TYPE_SUP: {
        Superatom& sa = (Superatom&)sgroup;
        writer.Key("name");
        writer.String(sgroup.label.size() ? sgroup.label.ptr() : "");
        if (sa.contracted == DisplayOption::Expanded)
        {
            writer.Key("expanded");
            writer.Bool(true);
        }

        if (sa.sa_class.size())
        {
            writer.Key("class");
            writer.String(sa.sa_class.ptr());
        }

        if (sa.attachment_points.size())
        {
            writer.Key("attachmentPoints");
            writer.StartArray();
            for (int i = sa.attachment_points.begin(); i != sa.attachment_points.end(); i = sa.attachment_points.next(i))
            {
                writer.StartObject();
                auto& atp = sa.attachment_points[i];
                std::string atp_id_str(atp.apid.ptr());
                writer.Key("attachmentAtom");
                writer.Int(atp.aidx);
                if (atp.lvidx != VALUE_UNKNOWN)
                {
                    writer.Key("leavingAtom");
                    writer.Int(atp.lvidx);
                }
                if (atp_id_str.length() > 0)
                {
                    writer.Key("attachmentId");
                    writer.String(convertAPToHELM(atp_id_str).c_str());
                }
                writer.EndObject();
            }
            writer.EndArray();
        }
    }
    break;
    case SGroup::SG_TYPE_SRU:
        if (sgroup.label.size())
        {
            writer.Key("subscript");
            writer.String(sgroup.label.ptr());
        }
        break;
    case SGroup::SG_TYPE_MUL: {
        MultipleGroup& mg = (MultipleGroup&)sgroup;
        writer.Key(KetKeyMultiplier);
        writer.Int(mg.multiplier.value_or(0));
    }
    break;
    case SGroup::SG_TYPE_COP: {
        const char* subtype = SGroup::subtypeToString(sgroup.sgroup_subtype.value_or(0));
        if (subtype != nullptr)
        {
            writer.Key(KetKeySubtype);
            writer.String(subtype);
        }
    }
    break;
    case SGroup::SG_TYPE_COM:
        if (sgroup.hasComponentOrder())
        {
            writer.Key(KetKeyComponentOrder);
            writer.Int(sgroup.component_order);
        }
        break;
    default:
        break;
    }

    if (SGroup::typeHasConnectivity(sgroup.sgroup_type))
    {
        writer.Key(KetKeyConnectivity);
        writer.String(SGroup::connectivityToString(sgroup.connectivity));
    }
    if (ketTypeHasBrackets(sgroup.sgroup_type))
        saveBrackets(sgroup, writer);

    if (id != NO_KET_ID)
    {
        writer.Key(KetKeyId);
        writer.Int(id);
    }

    if (info.new_parent_index != NO_KET_ID)
    {
        writer.Key(KetKeyParentId);
        writer.Int(info.new_parent_index);
    }

    if (sgroup.getBonds().size())
    {
        writer.Key(KetKeyBonds);
        writer.StartArray();
        for (int i = 0; i < sgroup.getBonds().size(); ++i)
            writer.Int(sgroup.getBonds()[i]);
        writer.EndArray();
    }

    writer.EndObject();
}

void MoleculeJsonSaver::saveBonds(BaseMolecule& mol, JsonWriter& writer)
{
    QS_DEF(Array<char>, buf);
    ArrayOutput out(buf);
    if (mol.edgeCount() > 0)
    {
        for (auto i : mol.edges())
        {
            int direction = BOND_ZERO;
            bool negative = false;
            writer.StartObject();
            if (_pmol)
            {
                int bond_order = mol.getBondOrder(i);

                if (bond_order == BOND_ZERO && _pmol)
                {
                    bond_order = _BOND_COORDINATION;
                    const Edge& edge = mol.getEdge(i);
                    if ((_pmol->getAtomNumber(edge.beg) == ELEM_H) || (_pmol->getAtomNumber(edge.end) == ELEM_H))
                        bond_order = _BOND_HYDROGEN;
                }

                writer.Key("type");
                writer.Uint(bond_order);
            }
            else if (_pqmol)
            {
                QueryMolecule::Bond& qbond = _pqmol->getBond(i);
                int bond_order = QueryMolecule::getQueryBondType(qbond, direction, negative);
                if (bond_order < 0 || negative || direction == BOND_UP_OR_UNSPECIFIED || direction == BOND_DOWN_OR_UNSPECIFIED)
                {
                    std::string customQuery = QueryMolecule::getSmartsBondStr(&qbond);
                    writer.Key("customQuery");
                    writer.String(customQuery.c_str());
                    direction = BOND_ZERO; // clean up to not override stereo
                }
                else
                {
                    writer.Key("type");
                    writer.Uint(bond_order);
                    // convert direction to Biovia constants, to override stereo later
                    switch (direction)
                    {
                    case BOND_UP:
                        direction = BIOVIA_STEREO_UP;
                        break;
                    case BOND_DOWN:
                        direction = BIOVIA_STEREO_DOWN;
                        break;
                    default:
                        direction = BOND_ZERO; // clean up to not override stereo
                        break;
                    }
                }
            }

            int topology = VALUE_UNKNOWN;
            if (_pqmol)
            {
                _pqmol->getBond(i).sureValue(QueryMolecule::BOND_TOPOLOGY, topology);
                if (topology > 0)
                {
                    writer.Key("topology");
                    writer.Uint(topology);
                }
            }

            if (i < mol.reaction_bond_reacting_center.size())
            {
                int rcenter = mol.reaction_bond_reacting_center[i];
                if (rcenter)
                {
                    writer.Key("center");
                    writer.Int(rcenter);
                }
            }

            if (mol.isBondSelected(i))
            {
                writer.Key("selected");
                writer.Bool(true);
            }

            const Edge& e1 = mol.getEdge(i);
            writer.Key("atoms");
            writer.StartArray();
            writer.Int(e1.beg);
            writer.Int(e1.end);
            writer.EndArray();

            int stereo = mol.getBondDirection(i);
            if (mol.cis_trans.isIgnored(i))
                stereo = 3;
            else
                switch (stereo)
                {
                case BOND_UP:
                    stereo = BIOVIA_STEREO_UP;
                    break;
                case BOND_EITHER:
                    stereo = BIOVIA_STEREO_ETHER;
                    break;
                case BOND_DOWN:
                    stereo = BIOVIA_STEREO_DOWN;
                    break;
                default: {
                    stereo = BIOVIA_STEREO_NO;
                }
                break;
                }

            if (stereo || direction)
            {
                writer.Key("stereo");
                writer.Uint(direction ? direction : stereo); // If have stored direction - override calculated
            }

            auto cip = mol.getBondCIP(i);
            if (cip != CIPDesc::NONE)
            {
                auto cip_str = CIPToString(cip);
                if (cip_str.size())
                {
                    writer.Key("cip");
                    writer.String(cip_str.c_str());
                }
            }

            writer.EndObject();
        }
    }
}

void MoleculeJsonSaver::saveAttachmentPoint(BaseMolecule& mol, int atom_idx, JsonWriter& writer)
{
    int val = 0;
    for (int idx = 1; idx <= mol.attachmentPointCount(); idx++)
    {
        for (int j = 0; mol.getAttachmentPoint(idx, j) != VALUE_UNKNOWN; j++)
        {
            if (mol.getAttachmentPoint(idx, j) == atom_idx)
            {
                val |= 1 << (idx - 1);
                break;
            }
        }
    }

    if (val > 0)
    {
        writer.Key("attachmentPoints");
        writer.Int(val);
    }
}

void MoleculeJsonSaver::saveStereoCenter(BaseMolecule& mol, int atom_idx, JsonWriter& writer)
{
    writer.Key("pyramid");
    writer.StartArray();
    const int* pyramid = mol.stereocenters.getPyramid(atom_idx);
    for (int i = 0; i < 4; ++i)
    {
        int prm = pyramid[i];
        if (prm == VALUE_UNKNOWN && i == 3)
            prm = atom_idx;
        writer.Int(prm);
    }
    writer.EndArray();
}

void MoleculeJsonSaver::saveHighlights(BaseMolecule& mol, JsonWriter& writer)
{
    int ca = mol.countHighlightedAtoms();
    int cb = mol.countHighlightedBonds();
    if (ca || cb)
    {
        writer.Key("highlight");
        writer.StartArray();

        if (ca)
        {
            writer.Key("entityType");
            writer.String("atom");
            writer.StartObject();
            writer.Key("items");
            writer.StartArray();
            for (int i = mol.vertexBegin(); i != mol.vertexEnd(); i = mol.vertexNext(i))
            {
                if (mol.isAtomHighlighted(i))
                {
                    writer.Int(i);
                }
            }
            writer.EndArray();
            writer.EndObject();
        }

        if (cb)
        {
            writer.Key("entityType");
            writer.String("bond");
            writer.StartObject();
            writer.Key("items");
            writer.StartArray();
            for (int i = mol.edgeBegin(); i != mol.edgeEnd(); i = mol.edgeNext(i))
            {
                if (mol.isBondHighlighted(i))
                {
                    writer.Int(i);
                }
            }
            writer.EndArray();
            writer.EndObject();
        }

        writer.EndArray();
    }
}

static void saveNativeFloat(JsonWriter& writer, float f_value, int precision = -1)
{
    std::string val;
    if (precision >= 0)
    {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(precision) << f_value;
        val = oss.str();
    }
    else
    {
        val = std::to_string(f_value);
    }
    writer.RawValue(val.c_str(), val.length(), kStringType);
}

void MoleculeJsonSaver::writeFloat(JsonWriter& writer, float f_value)
{
    if (use_native_precision)
        saveNativeFloat(writer, f_value, native_precision);
    else
        writer.Double(f_value);
}

void MoleculeJsonSaver::writePos(JsonWriter& writer, const Vec3f& pos)
{
    writer.StartObject();
    writer.Key("x");
    writeFloat(writer, pos.x);
    writer.Key("y");
    writeFloat(writer, pos.y);
    writer.Key("z");
    writeFloat(writer, pos.z);
    writer.EndObject();
}

// The hydrogen count of an atom that is not aromatic, set or left by the hydrogens that were removed from it, where a
// valence does not stand for it in KET. A valence of the source is written itself, with the count next to it only if it
// gives another one. The valence that follows from the count alone stands for it, unless the count is a property of the
// atom, the valence is zero, or a charge or a radical leaves readers to differ on the hydrogens the valence gives. Where
// the valence model finds none to write, the count is needed if a reader would work out another one.
static std::optional<int> hCountOfAliphaticAtom(Molecule& mol, int idx, int explicit_valence)
{
    const bool valence_is_given = mol.getGivenValence(idx) >= 0;
    const bool valence_follows_from_count = explicit_valence >= 0 && !valence_is_given;
    const int h_count = valence_follows_from_count ? mol.getImplicitH_NoThrow(idx, -1) : mol.getImplicitHIfSet(idx);
    if (h_count < 0)
        return std::nullopt;
    const int connectivity = mol.getAtomConnectivity_noImplH(idx); // negative for an aromatic atom
    if (connectivity < 0)
        return std::nullopt;

    const bool valence_gives_count = explicit_valence == connectivity + h_count;
    const bool has_radical = mol.getAtomRadical_NoThrow(idx, -1) > 0;
    bool count_is_needed;
    if (valence_is_given)
        count_is_needed = !valence_gives_count;
    else if (valence_gives_count)
        count_is_needed = explicit_valence == 0 || mol.isImplicitHProperty(idx) || mol.getAtomCharge(idx) != 0 || has_radical;
    else
        count_is_needed = explicit_valence < 0 && !has_radical && Molecule::shouldWriteHCount(mol, idx);
    return count_is_needed ? std::make_optional(h_count) : std::nullopt;
}

void MoleculeJsonSaver::saveAtoms(BaseMolecule& mol, JsonWriter& writer)
{
    QS_DEF(Array<char>, buf);
    ArrayOutput out(buf);
    for (auto i : mol.vertices())
    {
        buf.clear();
        int anum = mol.getAtomNumber(i);
        int isotope = mol.getAtomIsotope(i);
        int radical = 0;

        if (!mol.isPseudoAtom(i) && !mol.isTemplateAtom(i) && !mol.isRSite(i))
            radical = mol.getAtomRadical(i);

        writer.StartObject();
        if (mol.attachmentPointCount())
            saveAttachmentPoint(mol, i, writer);
        QS_DEF(Array<int>, rg_list);
        int query_atom_type = QueryMolecule::QUERY_ATOM_UNKNOWN;
        bool needCustomQuery = false;
        std::map<int, std::unique_ptr<QueryMolecule::Atom>> query_atom_properties;
        bool is_rSite = mol.isRSite(i);
        if (is_rSite)
        {
            mol.getAllowedRGroups(i, rg_list);
            writer.Key("type");
            writer.String("rg-label");
            writer.Key("$refs");
            writer.StartArray();
            for (int j = 0; j < rg_list.size(); ++j)
            {
                buf.clear();
                out.printf("rg-%d", rg_list[j]);
                buf.push(0);
                writer.String(buf.ptr());
            }
            writer.EndArray();
        }
        else
        {
            bool is_qatom_list = false;
            std::vector<std::unique_ptr<QueryMolecule::Atom>> atoms;
            if (_pqmol)
            {
                query_atom_type = QueryMolecule::parseQueryAtomSmarts(*_pqmol, i, atoms, query_atom_properties);
                needCustomQuery = query_atom_type == QueryMolecule::QUERY_ATOM_UNKNOWN;
                if (query_atom_properties.count(QueryMolecule::ATOM_CHIRALITY) &&
                    (query_atom_properties[QueryMolecule::ATOM_CHIRALITY]->value_min != QueryMolecule::CHIRALITY_GENERAL ||
                     query_atom_properties[QueryMolecule::ATOM_CHIRALITY]->value_max & QueryMolecule::CHIRALITY_OR_UNSPECIFIED))
                    needCustomQuery = true;
            }

            if (mol.isPseudoAtom(i))
            {
                buf.readString(mol.getPseudoAtom(i), true);
            }
            else if (mol.isTemplateAtom(i))
            {
                buf.readString(mol.getTemplateAtom(i), true);
            }
            else if (anum != VALUE_UNKNOWN)
            {
                buf.readString(Element::toString(anum, isotope), true);
            }
            else if (_pqmol)
            {
                if (query_atom_type != QueryMolecule::QUERY_ATOM_UNKNOWN)
                {
                    if (query_atom_type == QueryMolecule::QUERY_ATOM_LIST || query_atom_type == QueryMolecule::QUERY_ATOM_NOTLIST)
                    {
                        is_qatom_list = true;
                        writer.Key("type");
                        writer.String("atom-list");
                        if (query_atom_type == QueryMolecule::QUERY_ATOM_NOTLIST)
                        {
                            writer.Key("notList");
                            writer.Bool(true);
                        }
                        writer.Key("elements");
                        writer.StartArray();
                        for (auto& atom : atoms)
                            if (atom->type == QueryMolecule::ATOM_NUMBER)
                                writer.String(Element::toString(atom->value_max));
                            else if (atom->type == QueryMolecule::ATOM_PSEUDO)
                                writer.String(atom->alias.ptr());
                            else
                                throw Error("Wrong atom type %d", atom->type);
                        writer.EndArray();
                    }
                    else if (query_atom_type == QueryMolecule::QUERY_ATOM_SINGLE)
                    {
                        anum = (*atoms.begin()).get()->value_max;
                        buf.readString(Element::toString(anum), true);
                        if (anum == ELEM_H && query_atom_properties.count(QueryMolecule::ATOM_ISOTOPE) > 0)
                        {
                            int h_isotope = query_atom_properties[QueryMolecule::ATOM_ISOTOPE]->value_min;
                            if (h_isotope == DEUTERIUM)
                            {
                                buf.clear();
                                buf.appendString("D", true);
                            }
                            else if (h_isotope == TRITIUM)
                            {
                                buf.clear();
                                buf.appendString("T", true);
                            }
                        }
                    }
                    else
                    {
                        if (query_atom_type == QueryMolecule::QUERY_ATOM_AH && _pqmol->isAlias(i))
                        {
                            buf.readString(_pqmol->getAlias(i), true);
                        }

                        if (buf.size() != 2 || buf[0] != '*')
                        {
                            buf.clear();
                            QueryMolecule::getQueryAtomLabel(query_atom_type, buf);
                        }
                    }
                }
                else // query_atom_type == QueryMolecule::QUERY_ATOM_UNKNOWN
                {
                    needCustomQuery = true;
                }
            }

            if (needCustomQuery)
            {
                writer.Key("label");
                writer.String("A"); // Set label any atom
            }
            else if (!is_qatom_list)
            {
                writer.Key("label");
                writer.String(buf.ptr());
            }

            if (mol.isAlias(i))
            {
                writer.Key("alias");
                writer.String(mol.getAlias(i));
            }
        }

        if (mol.isAtomSelected(i))
        {
            writer.Key("selected");
            writer.Bool(true);
        }

        Vec3f coord = mol.getAtomXyz(i);
        writer.Key("location");
        writer.StartArray();
        writeFloat(writer, coord.x);
        writeFloat(writer, coord.y);
        writeFloat(writer, coord.z);
        writer.EndArray();

        int charge = mol.getAtomCharge(i);
        int evalence = mol.getExplicitValence(i);
        const std::optional<int> h_count = _pmol ? hCountOfAliphaticAtom(mol.asMolecule(), i, evalence) : std::nullopt;
        int mapping = mol.reaction_atom_mapping[i];
        int inv_ret = mol.reaction_atom_inversion[i];
        bool ecflag = mol.reaction_atom_exact_change[i];

        if (_pqmol && !is_rSite) // No custom query for RSite
        {
            std::map<int, const char*> qprops{{QueryMolecule::ATOM_SSSR_RINGS, "ringMembership"},
                                              {QueryMolecule::ATOM_SMALLEST_RING_SIZE, "ringSize"},
                                              {QueryMolecule::ATOM_CONNECTIVITY, "connectivity"}};
            bool hasQueryProperties =
                query_atom_properties.count(QueryMolecule::ATOM_AROMATICITY) > 0 || query_atom_properties.count(QueryMolecule::ATOM_CHIRALITY) > 0 ||
                std::any_of(qprops.cbegin(), qprops.cend(), [&query_atom_properties](auto p) { return query_atom_properties.count(p.first) > 0; });
            if (needCustomQuery || hasQueryProperties)
            {
                writer.Key("queryProperties");
                writer.StartObject();
                if (needCustomQuery)
                {
                    QueryMolecule::Atom& atom = _pqmol->getAtom(i);
                    std::string customQuery = QueryMolecule::getSmartsAtomStr(&atom, _pqmol->original_format, false);
                    writer.Key("customQuery");
                    writer.String(customQuery.c_str());
                }
                else
                {
                    int value = VALUE_UNKNOWN;

                    if (query_atom_properties.count(QueryMolecule::ATOM_AROMATICITY))
                    {
                        value = query_atom_properties[QueryMolecule::ATOM_AROMATICITY]->value_min;
                        writer.Key("aromaticity");
                        if (value == ATOM_AROMATIC)
                            writer.String(ATOM_AROMATIC_STR);
                        else if (value == ATOM_ALIPHATIC)
                            writer.String(ATOM_ALIPHATIC_STR);
                        else
                            throw "Wrong aromaticity value";
                    }
                    if (query_atom_properties.count(QueryMolecule::ATOM_CHIRALITY))
                    {
                        // This is CHIRALITY_GENERAL without CHIRALITY_OR_UNSPECIFIED
                        writer.Key("chirality");
                        value = query_atom_properties[QueryMolecule::ATOM_CHIRALITY]->value_max;
                        if (value == QueryMolecule::CHIRALITY_CLOCKWISE)
                            writer.String("clockwise");
                        else if (value == QueryMolecule::CHIRALITY_ANTICLOCKWISE)
                            writer.String("anticlockwise");
                        else
                            throw Error("Wrong chirality value %d", value);
                    }
                    for (auto p : qprops)
                    {
                        if (query_atom_properties.count(p.first) > 0)
                        {
                            writer.Key(p.second);
                            writer.Uint(query_atom_properties[p.first]->value_min);
                        }
                    }
                    // 2do add hirality
                    //*/
                }
                writer.EndObject();
            }

            int subst = 0, rbc = 0;
            if (MoleculeSavers::getRingBondCountFlagValue(*_pqmol, i, rbc))
            {
                writer.Key("ringBondCount");
                writer.Int(rbc);
            }
            if (MoleculeSavers::getSubstitutionCountFlagValue(*_pqmol, i, subst))
            {
                writer.Key("substitutionCount");
                writer.Int(subst);
            }

            int unsat = 0;
            if (_pqmol->getAtom(i).sureValue(QueryMolecule::ATOM_UNSATURATION, unsat))
            {
                writer.Key("unsaturatedAtom");
                writer.Bool(true);
            }

            int hcount = MoleculeSavers::getHCount(mol, i);
            if (hcount == VALUE_UNKNOWN)
                hcount = 0;
            else
                hcount++;
            if (hcount > 0)
            {
                writer.Key("hCount");
                writer.Int(hcount);
            }
            if (query_atom_type >= 0 && query_atom_properties.count(QueryMolecule::ATOM_IMPLICIT_H) > 0)
            {
                writer.Key(KetKeyImplicitHCount);
                writer.Int(query_atom_properties[QueryMolecule::ATOM_IMPLICIT_H]->value_min);
            }
        }
        else if (_pmol)
        {
            if (h_count)
            {
                writer.Key(KetKeyImplicitHCount);
                writer.Int(*h_count);
            }
            else if (Molecule::shouldWriteHCount(mol.asMolecule(), i))
            {
                const int hcount = MoleculeSavers::getHCount(mol, i);
                if (MoleculeSavers::isHCountWorthWriting(mol.asMolecule(), i, hcount))
                {
                    writer.Key(KetKeyImplicitHCount);
                    writer.Int(hcount);
                }
            }
        }

        if (mapping)
        {
            writer.Key("mapping");
            writer.Int(mapping);
        }

        if ((mol.isQueryMolecule() && charge != CHARGE_UNKNOWN) || (!mol.isQueryMolecule() && charge != 0))
        {
            writer.Key(KetKeyCharge);
            writer.Int(charge);
        }

        const bool valence_is_given = _pmol && mol.asMolecule().getGivenValence(i) >= 0;
        if (evalence >= 0 && (!h_count || valence_is_given))
        {
            writer.Key(KetKeyExplicitValence);
            writer.Int(evalence);
        }

        if (radical > 0)
        {
            writer.Key(KetKeyRadical);
            writer.Int(radical);
        }

        if (isotope > 0 && anum != ELEM_H)
        {
            writer.Key("isotope");
            writer.Int(isotope);
        }

        if (inv_ret > 0)
        {
            writer.Key("invRet");
            writer.Int(inv_ret);
        }

        if (ecflag)
        {
            writer.Key("exactChangeFlag");
            writer.Bool(ecflag);
        }

        int enh_stereo_type = mol.stereocenters.getType(i);
        if (enh_stereo_type > 1)
        {
            writer.Key("stereoLabel");
            switch (enh_stereo_type)
            {
            case MoleculeStereocenters::ATOM_ABS:
                writer.String("abs");
                break;
            case MoleculeStereocenters::ATOM_OR:
                writer.String((std::string("or") + std::to_string(mol.stereocenters.getGroup(i))).c_str());
                break;
            case MoleculeStereocenters::ATOM_AND:
                writer.String((std::string("&") + std::to_string(mol.stereocenters.getGroup(i))).c_str());
                break;
            default:
                throw Error("Unknows enhanced stereo type %d", enh_stereo_type);
                break;
            }
        }

        auto cip = mol.getAtomCIP(i);
        if (cip != CIPDesc::NONE)
        {
            auto cip_str = CIPToString(cip);
            if (cip_str.size())
            {
                writer.Key("cip");
                writer.String(cip_str.c_str());
            }
        }

        if (mol.isRSite(i) && !_checkAttPointOrder(mol, i))
        {
            const Vertex& vertex = mol.getVertex(i);
            writer.Key("attachmentOrder");
            writer.StartArray();
            for (int k = 0; k < vertex.degree(); k++)
            {
                writer.StartObject();
                writer.Key("attachmentAtom");
                writer.Int(mol.getRSiteAttachmentPointByOrder(i, k));
                writer.Key("attachmentId");
                writer.Int(k);
                writer.EndObject();
            }
            writer.EndArray();
        }

        if (mol.isTemplateAtom(i))
        {
            auto pclass = mol.getTemplateAtomClass(i);
            if (pclass && strlen(pclass))
            {
                writer.Key("class");
                if (strcasecmp(pclass, kMonomerClassLINKER) == 0)
                    writer.String(kMonomerClassCHEM);
                else
                    writer.String(pclass);
            }

            auto seqid = mol.getTemplateAtomSeqid(i);
            if (seqid != VALUE_UNKNOWN)
            {
                writer.Key("seqid");
                writer.Int(seqid);
            }

            if (mol.template_attachment_points.size())
            {
                if (mol.getTemplateAtomAttachmentPointsCount(i))
                {
                    writer.Key("attOrder");
                    writer.StartArray();
                    for (int j = mol.template_attachment_points.begin(); j != mol.template_attachment_points.end(); j = mol.template_attachment_points.next(j))
                    {
                        BaseMolecule::TemplateAttPoint& ap = mol.template_attachment_points.at(j);
                        if (ap.ap_occur_idx == i)
                        {
                            writer.StartObject();
                            writer.Key("index");
                            writer.Int(ap.ap_aidx);
                            writer.Key("id");
                            writer.String(ap.ap_id.ptr());
                            writer.EndObject();
                        }
                    }
                    writer.EndArray();
                }
            }
        }
        writer.EndObject();
    }
}

// [Sapio] FR-48004 Expose expandedMonomersToAtoms to Python API.
// Validates that a TGroup is safe to save to KET JSON.
// Returns true if the TGroup has all required data, false otherwise.
// Invalid TGroups should be skipped to prevent malformed JSON output.
static bool isValidTGroupForSaving(const TGroup& tg)
{
    // For non-ambiguous templates, fragment is required for saving template structure
    if (!tg.ambiguous && tg.fragment == nullptr)
        return false;

    // Template ID is required for template name and identification
    std::string tg_id = monomerId(tg);
    if (tg_id.empty())
        return false;

    return true;
}

void MoleculeJsonSaver::saveMonomerTemplate(TGroup& tg, JsonWriter& writer)
{
    std::string template_id("monomerTemplate-");
    std::string tg_id(monomerId(tg));
    std::string template_class(monomerKETClass(tg.tgroup_class.ptr()));
    std::string helm_class(monomerHELMClass(tg.tgroup_class.ptr()));
    template_id += tg_id;
    writer.Key(template_id.c_str());
    writer.StartObject();
    writer.Key("type");
    writer.String("monomerTemplate");
    writer.Key("id");
    writer.String(tg_id.c_str());
    if (tg.tgroup_class.size())
    {
        writer.Key("class");
        if (strcasecmp(template_class.c_str(), kMonomerClassLINKER) == 0)
            writer.String(kMonomerClassCHEM);
        else
            writer.String(template_class.c_str());
        writer.Key("classHELM");
        writer.String(helm_class.c_str());
    }

    writer.Key("alias");
    writer.String(monomerAlias(tg).c_str());

    if (tg.tgroup_name.size())
    {
        writer.Key("name");
        writer.String(tg.tgroup_name.ptr());
    }

    if (tg.tgroup_full_name.size())
    {
        writer.Key("fullName");
        writer.String(tg.tgroup_full_name.ptr());
    }

    std::string natreplace;
    if (tg.tgroup_natreplace.size() == 0)
    {
        auto alias = monomerAlias(tg);
        if (isBasicAminoAcid(template_class, alias))
        {
            natreplace = alias;
        }
        else if (tg.tgroup_name.size() > 0)
        {
            std::string name = tg.tgroup_name.ptr();
            alias = monomerAliasByName(tg.tgroup_class.ptr(), name);
            if (alias.size() > 0 && alias.size() != name.size())
                natreplace = alias;
        }
    }
    else
        natreplace = tg.tgroup_natreplace.ptr();

    if (natreplace.size())
    {
        auto analog = extractMonomerName(natreplace);
        auto nat_alias = monomerAliasByName(tg.tgroup_class.ptr(), analog);
        writer.Key("naturalAnalogShort");
        writer.String(nat_alias.c_str());
        if (analog.size() > 1)
        {
            writer.Key("naturalAnalog");
            writer.String(analog.c_str());
        }
    }

    if (tg.tgroup_comment.size())
    {
        writer.Key("comment");
        writer.String(tg.tgroup_comment.ptr());
    }

    if (tg.unresolved)
    {
        writer.Key("unresolved");
        writer.Bool(tg.unresolved);

        if (tg.idt_alias.size()) // Save IDT alias only for unresolved
        {
            writer.Key("idtAliases");
            writer.StartObject();
            writer.Key("base");
            writer.String(tg.idt_alias.ptr());
            writer.Key("modifications");
            writer.StartObject();
            writer.Key("endpoint5");
            writer.String(tg.idt_alias.ptr());
            writer.Key("internal");
            writer.String(tg.idt_alias.ptr());
            writer.Key("endpoint3");
            writer.String(tg.idt_alias.ptr());
            writer.EndObject();
            writer.EndObject();
        }
    }
    if (tg.modification_types.size() > 0)
    {
        writer.Key("modificationTypes");
        writer.StartArray();
        for (int i = 0; i < tg.modification_types.size(); i++)
        {
            writer.String(tg.modification_types[i].ptr());
        }
        writer.EndArray();
    }

    if (tg.different_aliasHELM)
    {
        writer.Key("aliasHELM");
        if (tg.aliasHELM.size() > 0)
            writer.String(tg.aliasHELM.ptr());
        else
            writer.String("");
    }

    if (tg.aliasAxoLabs.size() > 0)
    {
        writer.Key("aliasAxoLabs");
        writer.String(tg.aliasAxoLabs.ptr());
    }

    if (tg.aliasBILN.size() > 0)
    {
        writer.Key("aliasBILN");
        writer.String(tg.aliasBILN.ptr());
    }

    saveMonomerAttachmentPoints(tg, writer);
    saveFragment(*tg.fragment, writer);
    writer.EndObject();
}

void MoleculeJsonSaver::saveAmbiguousMonomerTemplate(TGroup& tg, JsonWriter& writer)
{
    std::string template_id("ambiguousMonomerTemplate-");
    std::string tg_id(monomerId(tg));
    std::string template_class(monomerKETClass(tg.tgroup_class.ptr()));
    std::string helm_class(monomerHELMClass(tg.tgroup_class.ptr()));
    template_id += tg_id;
    writer.Key(template_id.c_str());
    writer.StartObject();
    writer.Key("type");
    writer.String("ambiguousMonomerTemplate");
    writer.Key("subtype");
    writer.String(tg.mixture ? "mixture" : "alternatives");
    writer.Key("id");
    writer.String(tg_id.c_str());
    writer.Key("alias");
    writer.String(tg.tgroup_alias.ptr());
    writer.Key("options");
    writer.StartArray();
    const char* num_name = tg.mixture ? "ratio" : "probability";
    for (int i = 0; i < tg.aliases.size(); i++)
    {
        writer.StartObject();
        writer.Key("templateId");
        writer.String(tg.aliases[i].ptr());
        if (tg.ratios[i] >= 0)
        {
            writer.Key(num_name);
            saveNativeFloat(writer, tg.ratios[i], native_precision);
        }
        writer.EndObject();
    }
    writer.EndArray();
    writer.EndObject();
}

void MoleculeJsonSaver::saveSuperatomAttachmentPoints(Superatom& sa, JsonWriter& writer)
{
    std::map<std::string, int> sorted_attachment_points;
    if (sa.attachment_points.size())
    {
        for (int i = sa.attachment_points.begin(); i != sa.attachment_points.end(); i = sa.attachment_points.next(i))
        {
            auto& atp = sa.attachment_points[i];
            std::string atp_id_str(atp.apid.ptr());
            if (atp_id_str.size())
                sorted_attachment_points.insert(std::make_pair(atp_id_str, i));
        }

        if (sorted_attachment_points.size())
        {
            writer.Key("attachmentPoints");
            writer.StartArray();
            int order = 0;
            for (const auto& kvp : sorted_attachment_points)
            {
                writer.StartObject();
                auto& atp = sa.attachment_points[kvp.second];
                std::string atp_id_str(atp.apid.ptr());
                if (!isAttachmentPointsInOrder(order++, atp_id_str))
                {
                    if (atp_id_str.size())
                    {
                        writer.Key("id");
                        writer.String(atp_id_str.c_str());
                    }
                    writer.Key("type");
                    if (atp_id_str == kLeftAttachmentPoint || atp_id_str == kAttachmentPointR1)
                        writer.String("left");
                    else if (atp_id_str == kRightAttachmentPoint || atp_id_str == kAttachmentPointR2)
                        writer.String("right");
                    else
                        writer.String("side");
                    writer.Key("label");
                    writer.String(convertAPToHELM(atp_id_str).c_str());
                }
                writer.Key("attachmentAtom");
                writer.Int(atp.aidx);
                if (atp.lvidx >= 0)
                {
                    writer.Key("leavingGroup");
                    writer.StartObject();
                    writer.Key("atoms");
                    writer.StartArray();
                    writer.Int(atp.lvidx);
                    writer.EndArray();
                    writer.EndObject(); // leavingGroup
                }
                writer.EndObject(); // attachmentAtom
            }
            writer.EndArray();
        }
    }
}

void MoleculeJsonSaver::saveMonomerAttachmentPoints(TGroup& tg, JsonWriter& writer)
{
    auto& sgroups = tg.fragment->sgroups;
    for (int j = sgroups.begin(); j != sgroups.end(); j = sgroups.next(j))
    {
        SGroup& sg = sgroups.getSGroup(j);
        if (sg.sgroup_type == SGroup::SG_TYPE_SUP)
        {
            saveSuperatomAttachmentPoints((Superatom&)sg, writer);
            sgroups.remove(j);
        }
    }
}
void MoleculeJsonSaver::saveRGroup(RGroup& rgroup, int rgnum, JsonWriter& writer)
{
    QS_DEF(Array<char>, buf);
    ArrayOutput out(buf);

    if (rgroup.fragments.size() == 0 && rgroup.occurrence.size() == 0 && rgroup.if_then <= 0 && !rgroup.rest_h)
        return;

    buf.clear();
    out.printf("rg%d", rgnum);
    buf.push(0);

    writer.Key(buf.ptr());
    writer.StartObject();
    writer.Key("rlogic");
    writer.StartObject();
    writer.Key("number");
    writer.Int(rgnum);
    if (rgroup.occurrence.size() > 0)
    {
        buf.clear();
        rgroup.writeOccurrence(out);
        out.writeChar(0);
        writer.Key("range");
        writer.String(buf.ptr());
    }
    if (rgroup.if_then > 0)
    {
        writer.Key("ifthen");
        writer.Int(rgroup.if_then);
    }
    if (rgroup.rest_h)
    {
        writer.Key("resth");
        writer.Bool(rgroup.rest_h);
    }
    writer.EndObject(); // rlogic
    writer.Key("type");
    writer.String("rgroup");

    bool fmode = rgroup.fragments.size() > 1;
    if (fmode)
    {
        writer.Key("fragments");
        writer.StartArray();
    }

    for (int i = rgroup.fragments.begin(); i != rgroup.fragments.end(); i = rgroup.fragments.next(i))
    {
        if (fmode)
            writer.StartObject();
        saveFragment(rgroup.fragments[i], writer);
        if (fmode)
            writer.EndObject();
    }

    if (fmode)
        writer.EndArray();

    writer.EndObject();
}

bool MoleculeJsonSaver::_checkAttPointOrder(BaseMolecule& mol, int rsite)
{
    const Vertex& vertex = mol.getVertex(rsite);
    for (int i = 0; i < vertex.degree() - 1; i++)
    {
        int cur = mol.getRSiteAttachmentPointByOrder(rsite, i);
        int next = mol.getRSiteAttachmentPointByOrder(rsite, i + 1);

        if (cur == VALUE_UNKNOWN || next == VALUE_UNKNOWN)
            return true; // here we treat "undefined" as "ok"

        if (cur > next)
            return false;
    }

    return true;
}

int MoleculeJsonSaver::getMonomerNumber(int mon_idx)
{
    auto mon_it = _monomers_enum.find(mon_idx);
    if (mon_it != _monomers_enum.end())
        return mon_it->second;
    else
        throw Error("Monomer index: %d not found", mon_idx);
    return -1;
}

void MoleculeJsonSaver::saveEndpoint(BaseMolecule& mol, const std::string& ep, int beg_idx, int end_idx, JsonWriter& writer, bool hydrogen)
{
    if (!mol.isTemplateAtom(beg_idx))
    {
        saveAtomEndpoint(ep, beg_idx, writer);
        return;
    }

    writer.Key(ep.c_str());
    writer.StartObject();
    writer.Key("monomerId");
    writer.String((std::string("monomer") + std::to_string(getMonomerNumber(beg_idx))).c_str());
    auto conn_it = _monomer_connections.find(std::make_pair(beg_idx, end_idx));
    if (conn_it != _monomer_connections.end())
    {
        writer.Key("attachmentPointId");
        writer.String(convertAPToHELM(conn_it->second).c_str());
    }
    else if (!hydrogen) // Hydrogen connection has no attachment point
        throw Error("Attachment point not found!!!");
    writer.EndObject();
}

void MoleculeJsonSaver::saveAtomEndpoint(const std::string& ep, int atom_idx, JsonWriter& writer)
{
    const auto atom_mol_it = _atom_to_mol_id.find(atom_idx);
    if (atom_mol_it == _atom_to_mol_id.end())
        throw Error("Atom %d not found", atom_idx);

    const int mol_id = atom_mol_it->second;
    writer.Key(ep.c_str());
    writer.StartObject();
    writer.Key(KetKeyMoleculeId);
    writer.String((std::string(KetMoleculeRefPrefix) + std::to_string(mol_id)).c_str());
    writer.Key(KetKeyAtomId);
    writer.String(std::to_string(_mappings[mol_id][atom_idx]).c_str());
    writer.EndObject();
}

void MoleculeJsonSaver::collectAttachmentGroups(BaseMolecule& mol)
{
    _mol_attachment_groups.clear();
    _mol_attachment_groups.resize(_no_template_molecules.size());

    auto& groups = mol.attachment_groups;
    for (int i = groups.begin(); i != groups.end(); i = groups.next(i))
    {
        const auto& atoms = groups.group(i).atoms();
        if (atoms.empty())
            continue;

        // A group and its atoms are one component (collectExternalNeighbors), so the
        // node that took the first atom holds the whole group.
        const auto atom_mol_it = _atom_to_mol_id.find(atoms.front());
        if (atom_mol_it == _atom_to_mol_id.end())
            throw Error("Attachment group %d belongs to no saved molecule", i);
        _mol_attachment_groups[atom_mol_it->second].push_back(i);
    }
}

std::pair<int, int> MoleculeJsonSaver::attachmentGroupRef(int group_idx) const
{
    for (int mol_id = 0; mol_id < static_cast<int>(_mol_attachment_groups.size()); ++mol_id)
    {
        const auto& ids = _mol_attachment_groups[mol_id];
        const auto it = std::find(ids.begin(), ids.end(), group_idx);
        if (it != ids.end())
            return {mol_id, static_cast<int>(it - ids.begin())};
    }
    throw Error("Attachment group %d was not distributed over the saved molecules", group_idx);
}

void MoleculeJsonSaver::saveAttachmentGroups(BaseMolecule& mol, int mol_id, JsonWriter& writer)
{
    if (mol_id >= static_cast<int>(_mol_attachment_groups.size()) || _mol_attachment_groups[mol_id].empty())
        return;

    const Array<int>& mapping = _mappings[mol_id];
    const auto& group_indices = _mol_attachment_groups[mol_id];
    writer.Key(KetKeyAttachmentGroups);
    writer.StartArray();
    for (size_t position = 0; position < group_indices.size(); ++position)
    {
        // The KET id of a group is its position in the list of its own node.
        const int group_idx = group_indices[position];
        const AttachmentGroup& group = mol.attachment_groups.group(group_idx);
        writer.StartObject();
        writer.Key(KetKeyId);
        writer.String(std::to_string(position).c_str());
        if (group.charge() != 0)
        {
            writer.Key(KetKeyCharge);
            writer.Int(group.charge());
        }
        if (group.radical() != 0)
        {
            writer.Key(KetKeyRadical);
            writer.Int(group.radical());
        }
        writer.Key(KetKeyAtoms);
        writer.StartArray();
        for (int atom : group.atoms())
        {
            // A group whose atoms ended up in different nodes cannot be written at
            // all: the members are addressed by their index inside one node.
            if (mapping[atom] < 0)
                throw Error("Attachment group %d is split across molecules", group_idx);
            writer.Int(mapping[atom]);
        }
        writer.EndArray();
        writer.EndObject();
    }
    writer.EndArray();
}

void MoleculeJsonSaver::saveHapticEndpoint(const std::string& ep, const HapticBond::Endpoint& endpoint, JsonWriter& writer)
{
    if (!endpoint.isGroup())
    {
        saveAtomEndpoint(ep, endpoint.index(), writer);
        return;
    }

    const auto ref = attachmentGroupRef(endpoint.index());
    writer.Key(ep.c_str());
    writer.StartObject();
    writer.Key(KetKeyMoleculeId);
    writer.String((std::string(KetMoleculeRefPrefix) + std::to_string(ref.first)).c_str());
    writer.Key(KetKeyAttachmentGroupId);
    writer.String(std::to_string(ref.second).c_str());
    writer.EndObject();
}

bool MoleculeJsonSaver::hasHapticConnections(BaseMolecule& mol)
{
    const auto& bonds = mol.haptic_bonds;
    for (int i = bonds.begin(); i != bonds.end(); i = bonds.next(i))
        if (bonds.at(i).type() == _BOND_HAPTIC)
            return true;

    return false;
}

void MoleculeJsonSaver::saveHapticConnections(BaseMolecule& mol, JsonWriter& writer)
{
    const auto& bonds = mol.haptic_bonds;
    for (int i = bonds.begin(); i != bonds.end(); i = bonds.next(i))
    {
        const HapticBond& bond = bonds.at(i);
        // Only the haptic kind has a KET representation; a variable attachment
        // (#3731) would silently turn into one, so it is dropped like any other
        // construct the format cannot hold.
        if (bond.type() != _BOND_HAPTIC)
            continue;

        writer.StartObject();
        writer.Key(KetKeyType);
        writer.String(KetConnectionHaptic);
        saveHapticEndpoint(KetKeyEndpoint1, bond.begin(), writer);
        saveHapticEndpoint(KetKeyEndpoint2, bond.end(), writer);
        writer.EndObject();
    }
}

void MoleculeJsonSaver::saveMoleculeReference(int mol_id, JsonWriter& writer)
{
    writer.StartObject();
    writer.Key("$ref");
    std::string mol_node = std::string("mol") + std::to_string(mol_id);
    writer.String(mol_node.c_str());
    writer.EndObject();
    auto& mapping = _mappings[mol_id];
    // printf("mol id:%d\n", mol_id);
    for (auto atom_idx = 0; atom_idx < mapping.size(); ++atom_idx)
    {
        if (mapping[atom_idx] > -1)
        {
            // printf("%d ", atom_idx);
            _atom_to_mol_id.emplace(atom_idx, mol_id);
        }
    }
    // printf("\n");
}

void MoleculeJsonSaver::saveAnnotation(JsonWriter& writer, const KetObjectAnnotation& annotation)
{
    writer.Key("annotation");
    writer.StartObject();
    annotation.saveOptsToKet(writer);
    writer.EndObject();
}

// The atom sets a molecule node must not split: an S-group, a haptic bond, a query component, and - since a parentId
// refers to a group of its own node - an S-group together with its parent, even when they share no atom.
static void collectNodeNeighbors(BaseMolecule& mol, std::list<std::unordered_set<int>>& neighbors)
{
    mol.collectExternalNeighbors(neighbors);
    const std::vector<int> parents = mol.sgroups.resolveParents();
    for (int i = mol.sgroups.begin(); i != mol.sgroups.end(); i = mol.sgroups.next(i))
    {
        if (parents[i] < 0)
            continue;
        std::unordered_set<int> pair_atoms;
        for (int atom : mol.sgroups.getSGroup(i).atoms)
            pair_atoms.insert(atom);
        for (int atom : mol.sgroups.getSGroup(parents[i]).atoms)
            pair_atoms.insert(atom);
        neighbors.push_back(std::move(pair_atoms));
    }
}

void MoleculeJsonSaver::saveRoot(BaseMolecule& mol, JsonWriter& writer)
{
    // Everything the nodes are addressed by is rebuilt from scratch: the node
    // numbering below restarts at zero, so anything kept from a previous save would
    // send an endpoint to a node of that save.
    _no_template_molecules.clear();
    _mappings.clear();
    _atom_to_mol_id.clear();
    _monomers_enum.clear();
    QS_DEF(Array<char>, buf);
    ArrayOutput out(buf);
    writer.StartObject();

    // save KET version
    if (ket_version.major > KETVersion1.major)
    {
        writer.Key(KetKeyKetVersion);
        Array<char> version_str;
        saveFormatMode(ket_version, version_str);
        writer.String(version_str.ptr());
    }

    writer.Key("root");
    writer.StartObject();
    writer.Key("nodes");
    writer.StartArray();

    _s_neighbors.clear();
    collectNodeNeighbors(mol, _s_neighbors);
    // KET has no node for the data of the whole molecule: the copies that make the first molecule node take it, in its
    // place among the S-groups
    const auto molecule_data_until_first_node = [this]() { return _no_template_molecules.empty() ? COPY_MOLECULE_DATA : 0; };
    // save mol references
    // int mol_id = 0;
    for (int idx = 0; idx < mol.countComponents(_s_neighbors); ++idx)
    {
        Filter filt(mol.getDecomposition().ptr(), Filter::EQ, idx);
        std::unique_ptr<BaseMolecule> component(mol.neu());
        Array<int> mapping, inv_mapping;
        component->makeSubmolecule(mol, filt, &mapping, &inv_mapping, molecule_data_until_first_node());
        if (!component->countTemplateAtoms())
        {
            _no_template_molecules.emplace_back(std::move(component));
            _mappings.push().copy(inv_mapping);
            saveMoleculeReference((int)_no_template_molecules.size() - 1, writer);
        }
        else
        {
            // collect non-template atoms
            Array<int> vertices;
            for (int atom_idx = component->vertexBegin(); atom_idx != component->vertexEnd(); atom_idx = component->vertexNext(atom_idx))
            {
                if (!component->isTemplateAtom(atom_idx))
                    vertices.push(atom_idx);
            }

            if (vertices.size())
            {
                Array<int> sub_mapping;
                std::unique_ptr<BaseMolecule> sub_mol(component->neu());
                sub_mol->makeSubmolecule(*component, vertices, &sub_mapping, molecule_data_until_first_node());
                mergeMappings(inv_mapping, sub_mapping);
                // Without the monomers the atoms of an S-group may fall apart; the sets keep them in one node
                std::list<std::unordered_set<int>> sub_neighbors;
                collectNodeNeighbors(*sub_mol, sub_neighbors);
                for (int sub_idx = 0; sub_idx < sub_mol->countComponents(sub_neighbors); ++sub_idx)
                {
                    Array<int> sub_comp_mapping, mapping_cp, inv_sub_comp_mapping;
                    mapping_cp.copy(inv_mapping);
                    Filter filter(sub_mol->getDecomposition().ptr(), Filter::EQ, sub_idx);
                    std::unique_ptr<BaseMolecule> sub_mol_component(sub_mol->neu());
                    sub_mol_component->makeSubmolecule(*sub_mol, filter, &sub_comp_mapping, &inv_sub_comp_mapping, molecule_data_until_first_node());
                    _no_template_molecules.emplace_back(std::move(sub_mol_component));
                    mergeMappings(mapping_cp, inv_sub_comp_mapping);
                    _mappings.push().copy(mapping_cp);
                    saveMoleculeReference(static_cast<int>(_no_template_molecules.size()) - 1, writer);
                }
            }
        }
    }

    collectAttachmentGroups(mol);

    if (_rmd)
    {
        for (size_t i = 0; i < _rmd->get().reactionsInfo().size(); ++i)
        {
            writer.StartObject();
            writer.Key("$ref");
            std::string reaction_node = std::string("reaction") + std::to_string(i);
            writer.String(reaction_node.c_str());
            writer.EndObject();
        }
    }

    // save meta data
    saveMetaData(writer, mol.meta());

    // save rgroups
    for (int i = 1; i <= mol.rgroups.getRGroupCount(); ++i)
    {
        RGroup& rgroup = mol.rgroups.getRGroup(i);
        if (rgroup.fragments.size() == 0)
            continue;

        buf.clear();
        out.printf("rg%d", i);
        buf.push(0);
        writer.StartObject();
        writer.Key("$ref");
        writer.String(buf.ptr());
        writer.EndObject();
    }

    int mon_idx = 0;

    // save references to monomer's instances
    for (auto i : mol.vertices())
    {
        if (mol.isTemplateAtom(i))
        {
            writer.StartObject();
            writer.Key("$ref");
            writer.String((std::string("monomer") + std::to_string(mon_idx)).c_str());
            writer.EndObject();
            _monomers_enum.emplace(i, mon_idx++);
        }
    }

    // save references to monomer shapes
    for (int shape_idx = 0; shape_idx < mol.monomer_shapes.size(); ++shape_idx)
    {
        writer.StartObject();
        writer.Key("$ref");
        writer.String((KetMonomerShape::ref_prefix + std::to_string(shape_idx)).c_str());
        writer.EndObject();
    }

    writer.EndArray(); // nodes

    auto& annotation = mol.annotation();
    if (annotation.has_value())
    {
        writer.Key("annotation");
        writer.StartObject();
        annotation->saveOptsToKet(writer);
        auto& extended = annotation->extended();
        if (extended.has_value())
        {
            writer.Key("extended");
            extended->Accept(writer);
        }
        writer.EndObject();
    }

    // save connections and templates
    const bool has_templates = mol.tgroups.getTGroupCount() != 0;
    if (has_templates)
    {
        // collect attachment points into unordered map <key, val>. key - pair of from and destination atom. val - attachment point name.
        _monomer_connections.clear();
        for (int i = mol.template_attachment_points.begin(); i != mol.template_attachment_points.end(); i = mol.template_attachment_points.next(i))
        {
            auto& sap = mol.template_attachment_points.at(i);
            _monomer_connections.emplace(std::make_pair(sap.ap_occur_idx, sap.ap_aidx), sap.ap_id.ptr());
        }
    }

    // A haptic bond is a connection of the root as well, and it lives in a molecule
    // that has no templates at all.
    if (has_templates || hasHapticConnections(mol))
    {
        writer.Key(KetKeyConnections);
        writer.StartArray();
        if (has_templates)
        {
            auto& bond_annotations = mol.getBondAnnotations();
            for (auto i : mol.edges())
            {
                auto& e = mol.getEdge(i);
                if (mol.isTemplateAtom(e.beg) || mol.isTemplateAtom(e.end))
                {
                    // save connections between templates or atoms
                    writer.StartObject();
                    writer.Key(KetKeyConnectionType);
                    bool hydrogen = mol.getBondOrder(i) == _BOND_HYDROGEN;
                    writer.String(hydrogen ? "hydrogen" : "single");
                    // save endpoints
                    saveEndpoint(mol, KetKeyEndpoint1, e.beg, e.end, writer, hydrogen);
                    saveEndpoint(mol, KetKeyEndpoint2, e.end, e.beg, writer, hydrogen);
                    if (bond_annotations.count(i) > 0)
                        saveAnnotation(writer, bond_annotations.at(i));
                    writer.EndObject(); // connection
                }
            }
        }
        saveHapticConnections(mol, writer);
        writer.EndArray(); // connections
    }

    if (has_templates)
    {
        writer.Key("templates");
        writer.StartArray();

        for (int i = mol.tgroups.begin(); i != mol.tgroups.end(); i = mol.tgroups.next(i))
        {
            TGroup& tg = mol.tgroups.getTGroup(i);
            // [Sapio] FR-48004 Expose expandedMonomersToAtoms to Python API.
            // Validate TGroup before writing template reference to prevent malformed JSON.
            // Skip invalid TGroups (e.g., null fragment or empty ID).
            if (!isValidTGroupForSaving(tg))
                continue;

            auto template_name = std::string(tg.ambiguous ? "ambiguousMonomerTemplate-" : "monomerTemplate-") + monomerId(tg);
            writer.StartObject();
            writer.Key("$ref");
            writer.String(template_name.c_str());
            writer.EndObject();
        }

        writer.EndArray(); // templates
    }
    writer.EndObject(); // root
}

void MoleculeJsonSaver::saveMolecule(BaseMolecule& bmol, JsonWriter& writer)
{
    if (add_stereo_desc)
        bmol.addCIP();

    std::unique_ptr<BaseMolecule> mol(bmol.neu());
    mol->clone_KeepIndices(bmol);

    if (!BaseMolecule::hasCoord(*mol))
    {
        MoleculeLayout ml(*mol, false);
        ml.layout_orientation = UNSPECIFIED;
        ml.make();
    }

    BaseMolecule::collapse(*mol);

    mol->getTemplatesMap(_templates);

    // save root elements
    saveRoot(*mol, writer);

    // save monomers
    if (mol->tgroups.getTGroupCount())
        for (auto i : mol->vertices())
        {
            if (mol->isTemplateAtom(i))
            {
                int mon_id = getMonomerNumber(i);
                writer.Key((std::string("monomer") + std::to_string(mon_id)).c_str());
                writer.StartObject();
                writer.Key("type");
                int temp_idx = mol->getTemplateAtomTemplateIndex(i);
                writer.String(temp_idx > -1 && bmol.tgroups.getTGroup(temp_idx).ambiguous ? "ambiguousMonomer" : "monomer");
                writer.Key("id");
                writer.String(std::to_string(mon_id).c_str());
                auto seqid = mol->getTemplateAtomSeqid(i);
                if (seqid != VALUE_UNKNOWN)
                {
                    writer.Key("seqid");
                    writer.Int(seqid);
                }
                // location
                writer.Key("position");
                const auto& pos = mol->getAtomXyz(i);
                writer.StartObject();
                writer.Key("x");
                writeFloat(writer, pos.x);
                writer.Key("y");
                writeFloat(writer, pos.y);
                writer.EndObject(); // pos

                auto display = mol->getTemplateAtomDisplayOption(i);
                if (display != DisplayOption::Undefined)
                {
                    writer.Key("expanded");
                    writer.Bool(display == DisplayOption::Expanded);
                }
                if (mol->isAtomSelected(i))
                {
                    writer.Key("selected");
                    writer.Bool(true);
                }

                auto transform = mol->getTemplateAtomTransform(i);
                if (transform.hasTransformation())
                {
                    writer.Key("transformation");
                    writer.StartObject();
                    if (transform.rotate != 0)
                    {
                        writer.Key("rotate");
                        writeFloat(writer, transform.rotate);
                    }
                    if (transform.shift.x != 0 || transform.shift.y != 0)
                    {
                        writer.Key("shift");
                        writer.StartObject();
                        writer.Key("x");
                        writeFloat(writer, transform.shift.x);
                        writer.Key("y");
                        writeFloat(writer, transform.shift.y);
                        writer.EndObject(); // shift
                    }
                    if (transform.flip != Transformation::FlipType::none)
                    {
                        writer.Key("flip");
                        writer.String(transform.getFlip());
                    }
                    writer.EndObject(); // transform
                }

                // find template
                writer.Key("alias");
                auto alias = mol->getTemplateAtom(i);
                writer.String(alias);
                auto mon_class = mol->getTemplateAtomClass(i);
                if (temp_idx > -1)
                {
                    auto& tg = bmol.tgroups.getTGroup(temp_idx);
                    writer.Key("templateId");
                    writer.String(monomerId(tg).c_str());
                }
                else
                {
                    auto tg_ref = findTemplateInMap(alias, mon_class, _templates);
                    if (tg_ref.has_value())
                    {
                        writer.Key("templateId");
                        writer.String(monomerId(tg_ref.value().get()).c_str());
                    }
                }
                if (mol->hasTemplateAtomAnnotation(i))
                    saveAnnotation(writer, mol->getTemplateAtomAnnotation(i));
                writer.EndObject(); // monomer
            }
        }

    // save templates
    for (int i = mol->tgroups.begin(); i != mol->tgroups.end(); i = mol->tgroups.next(i))
    {
        TGroup& tg = mol->tgroups.getTGroup(i);
        // [Sapio] FR-48004 Expose expandedMonomersToAtoms to Python API.
        // Validate TGroup before writing template node to prevent malformed JSON.
        // Skip invalid TGroups (e.g., null fragment or empty ID).
        if (!isValidTGroupForSaving(tg))
            continue;

        if (tg.ambiguous)
            saveAmbiguousMonomerTemplate(tg, writer);
        else
            saveMonomerTemplate(tg, writer);
    }

    // save molecules
    for (int i = 0; i < static_cast<int>(_no_template_molecules.size()); ++i)
    {
        auto& component = _no_template_molecules[i];
        if (component->vertexCount())
        {
            std::string mol_node = std::string("mol") + std::to_string(i);
            writer.Key(mol_node.c_str());
            writer.StartObject();
            writer.Key("type");
            writer.String("molecule");
            saveFragment(*component, writer);
            // The groups were distributed over the components of the clone, whose
            // group indices need not match those of bmol.
            saveAttachmentGroups(*mol, i, writer);
            // TODO: the code below needs refactoring
            Vec3f flag_pos;
            if (bmol.getStereoFlagPosition(i, flag_pos))
            {
                writer.Key("stereoFlagPosition");
                writer.StartObject();
                writer.Key("x");
                writeFloat(writer, flag_pos.x);
                writer.Key("y");
                writeFloat(writer, flag_pos.y);
                writer.Key("z");
                writeFloat(writer, flag_pos.z);
                writer.EndObject();
            }
            writer.EndObject();
        }
    }

    // save R-Groups
    for (int i = 1; i <= mol->rgroups.getRGroupCount(); i++)
    {
        saveRGroup(mol->rgroups.getRGroup(i), i, writer);
    }

    // save reactions
    if (_rmd && add_reaction_data)
    {
        auto& reactions_info = _rmd->get().reactionsInfo();
        auto& summ_blocks = _rmd->get().summBlocks();
        auto& components = _rmd->get().molComponents();
        auto& complex_molecules_info = _rmd->get().complexMoleculesInfo();
        auto& special_conditions = _rmd->get().specialConditions();

        for (size_t i = 0; i < reactions_info.size(); ++i)
        {
            writer.Key((std::string("reaction") + std::to_string(i)).c_str());
            writer.StartObject();
            writer.Key("type");
            writer.String("reaction");

            bool has_groups = false;
            for (auto csb_idx : reactions_info[i].first)
            {
                auto& csb = summ_blocks[csb_idx];
                if (csb.indexes.size() > 1)
                {
                    if (!has_groups)
                    {
                        writer.Key("reactionGroups");
                        writer.StartArray();
                        has_groups = true;
                    }
                    writer.StartObject();
                    writer.Key("id");
                    writer.String((std::string("group") + std::to_string(csb_idx)).c_str());
                    writer.Key("components");
                    writer.StartArray();
                    for (auto& comp_idx : csb.indexes)
                    {
                        auto& mi = components[comp_idx].merged_indexes;
                        if (mi.size() > 1) // complex molecule
                        {
                            auto it_comp = complex_molecules_info.find(comp_idx);
                            if (it_comp != complex_molecules_info.end())
                                writer.String((std::string("complexMol") + std::to_string(it_comp->second.first)).c_str());
                        }
                        else if (mi.size() > 0) // single molecule
                            writer.String((std::string("mol") + std::to_string(mi.front())).c_str());
                    }
                    writer.EndArray();
                    if (csb.plus_indexes.size())
                    {
                        writer.Key("pluses");
                        writer.StartArray();
                        for (auto& plus_idx : csb.plus_indexes)
                            writer.String((std::string("plus") + std::to_string(plus_idx)).c_str());
                        writer.EndArray();
                    }
                    writer.EndObject();
                }
            }
            if (has_groups)
                writer.EndArray(); // participantGroups
            // collect steps
            writer.Key("steps");
            writer.StartArray();
            for (auto& kvp : reactions_info[i].second)
            {
                writer.StartObject();
                writer.Key("arrow");
                writer.String((std::string("arrow") + std::to_string(kvp.first)).c_str());
                std::vector<std::string> reactants, agents, products, conditions;
                std::string component_str;
                for (auto& pr : kvp.second)
                {
                    auto& csb = summ_blocks[pr.second];
                    if (csb.indexes.size() > 1)
                    {
                        component_str = (std::string("group") + std::to_string(pr.second));
                    }
                    else
                    {
                        auto& mi = components[csb.indexes.front()].merged_indexes;
                        if (mi.size() > 1) // complex molecule
                        {
                            auto it_comp = complex_molecules_info.find(csb.indexes.front());
                            if (it_comp != complex_molecules_info.end())
                                component_str = std::string("complexMol") + std::to_string(it_comp->second.first);
                        }
                        else if (mi.size() > 0) // single molecule
                            component_str = std::string("mol") + std::to_string(mi.front());
                    }
                    if (component_str.size())
                        switch (pr.first)
                        {
                        case BaseReaction::REACTANT:
                            reactants.push_back(component_str);
                            break;
                        case BaseReaction::PRODUCT:
                            products.push_back(component_str);
                            break;
                        case BaseReaction::CATALYST:
                            agents.push_back(component_str);
                            break;
                        }
                }
                if (reactants.size())
                {
                    writer.Key("reactants");
                    writer.StartArray();
                    for (auto& r : reactants)
                        writer.String(r.c_str());
                    writer.EndArray();
                }
                if (products.size())
                {
                    writer.Key("product");
                    writer.String(products.front().c_str());
                }
                if (agents.size())
                {
                    writer.Key("agents");
                    writer.StartArray();
                    for (auto& a : agents)
                        writer.String(a.c_str());
                    writer.EndArray();
                }
                auto spec_it = special_conditions.find(kvp.first);
                if (spec_it != special_conditions.end())
                {
                    auto& spec_cond = spec_it->second;
                    if (spec_cond.size())
                    {
                        writer.Key("conditions");
                        writer.StartArray();
                        for (auto& cond : spec_cond)
                            writer.String(std::string("text") + std::to_string(cond));
                        writer.EndArray();
                    }
                }

                writer.EndObject();
            }
            writer.EndArray();  // steps
            writer.EndObject(); // reaction
        }
    }

    // save monomer shapes
    for (int shape_idx = 0; shape_idx < mol->monomer_shapes.size(); ++shape_idx)
    {
        auto& monomer_shape = mol->monomer_shapes[shape_idx];
        writer.Key((KetMonomerShape::ref_prefix + std::to_string(shape_idx)).c_str());
        writer.StartObject();
        writer.Key("type");
        writer.String("monomerShape");
        writer.Key("id");
        writer.String(monomer_shape.id());
        writer.Key("collapsed");
        writer.Bool(monomer_shape.collapsed());
        writer.Key("shape");
        writer.String(KetMonomerShape::shapeTypeToStr(monomer_shape.shape()).c_str());
        writer.Key("position");
        Vec2f pos = monomer_shape.position();
        writer.StartObject();
        writer.Key("x");
        saveNativeFloat(writer, pos.x, native_precision);
        writer.Key("y");
        saveNativeFloat(writer, pos.y, native_precision);
        writer.EndObject();
        writer.Key("monomers");
        writer.StartArray();
        for (auto& monomer_id : monomer_shape.monomers())
            writer.String(monomer_id);
        writer.EndArray();
        writer.EndObject();
    }

    writer.EndObject();
}

void MoleculeJsonSaver::saveFragment(BaseMolecule& fragment, JsonWriter& writer)
{
    _pmol = nullptr;
    _pqmol = nullptr;
    if (fragment.isQueryMolecule())
        _pqmol = &fragment.asQueryMolecule();
    else
        _pmol = &fragment.asMolecule();

    if (_pmol)
        _pmol->setIgnoreBadValenceFlag(true);

    writer.Key("atoms");
    writer.StartArray();
    saveAtoms(fragment, writer);
    writer.EndArray();

    writer.Key("bonds");
    writer.StartArray();
    saveBonds(fragment, writer);
    writer.EndArray();

    saveSGroups(fragment, writer);
    saveHighlights(fragment, writer);
    if (fragment.properties().size())
    {
        auto& props = fragment.properties().value(0);
        writer.Key("properties");
        writer.StartArray();
        for (auto it = props.elements().begin(); it != props.elements().end(); ++it)
        {
            writer.StartObject();
            writer.Key("key");
            writer.String(props.key(*it));
            writer.Key("value");
            writer.String(props.value(*it));
            writer.EndObject();
        }
        writer.EndArray();
    }
}

void MoleculeJsonSaver::saveMolecule(BaseMolecule& bmol)
{
    StringBuffer s;
    auto writer_ptr = JsonWriter::createJsonWriter(pretty_json);
    JsonWriter& writer = *writer_ptr;
    writer.Reset(s);
    saveMolecule(bmol, writer);
    std::stringstream result;
    result << s.GetString();
    _output.printf("%s", result.str().c_str());
}

void MoleculeJsonSaver::saveMetaData(JsonWriter& writer, const MetaDataStorage& meta)
{
    static const std::unordered_map<int, std::string> _arrow_type2string = {
        {ReactionComponent::ARROW_BASIC, "open-angle"},
        {ReactionComponent::ARROW_FILLED_TRIANGLE, "filled-triangle"},
        {ReactionComponent::ARROW_FILLED_BOW, "filled-bow"},
        {ReactionComponent::ARROW_DASHED, "dashed-open-angle"},
        {ReactionComponent::ARROW_FAILED, "failed"},
        {ReactionComponent::ARROW_BOTH_ENDS_FILLED_TRIANGLE, "both-ends-filled-triangle"},
        {ReactionComponent::ARROW_EQUILIBRIUM_FILLED_HALF_BOW, "equilibrium-filled-half-bow"},
        {ReactionComponent::ARROW_EQUILIBRIUM_FILLED_TRIANGLE, "equilibrium-filled-triangle"},
        {ReactionComponent::ARROW_EQUILIBRIUM_OPEN_ANGLE, "equilibrium-open-angle"},
        {ReactionComponent::ARROW_UNBALANCED_EQUILIBRIUM_FILLED_HALF_BOW, "unbalanced-equilibrium-filled-half-bow"},
        {ReactionComponent::ARROW_UNBALANCED_EQUILIBRIUM_LARGE_FILLED_HALF_BOW, "unbalanced-equilibrium-large-filled-half-bow"},
        {ReactionComponent::ARROW_BOTH_ENDS_FILLED_TRIANGLE, "unbalanced-equilibrium-filled-half-triangle"},
        {ReactionComponent::ARROW_RETROSYNTHETIC, "retrosynthetic"}};

    const auto& meta_objects = meta.metaData();
    int arrow_id = 0, plus_id = 0, text_id = 0, multi_arrow_id = meta.getMetaCount(ReactionArrowObject::CID);
    for (int meta_index = 0; meta_index < meta_objects.size(); meta_index++)
    {
        const MetaObject& obj = meta_objects[meta_index];
        switch (obj._class_id)
        {
        case ReactionArrowObject::CID: {
            const ReactionArrowObject& ar = (const ReactionArrowObject&)obj;
            writer.StartObject();
            if (add_reaction_data)
            {
                writer.Key("id");
                writer.String(std::string("arrow") + std::to_string(arrow_id++));
            }
            writer.Key("type");
            writer.String("arrow");
            writer.Key("data");
            writer.StartObject();
            // arrow mode
            writer.Key("mode");
            std::string arrow_mode = "open-angle";
            auto at_it = _arrow_type2string.find(ar.getArrowType());
            if (at_it != _arrow_type2string.end())
                arrow_mode = at_it->second.c_str();
            writer.String(arrow_mode.c_str());

            // arrow coordinates
            writer.Key("pos");
            writer.StartArray();
            writer.StartObject();
            writer.Key("x");
            writeFloat(writer, ar.getTail().x);
            writer.Key("y");
            writeFloat(writer, ar.getTail().y);
            writer.Key("z");
            writer.Double(0);
            writer.EndObject();

            writer.StartObject();
            writer.Key("x");
            writeFloat(writer, ar.getHead().x);
            writer.Key("y");
            writeFloat(writer, ar.getHead().y);
            writer.Key("z");
            writer.Double(0);
            writer.EndObject();

            writer.EndArray();  // arrow coordinates
            writer.EndObject(); // end data
            writer.EndObject(); // end node
        }
        break;
        case ReactionMultitailArrowObject::CID: {
            const ReactionMultitailArrowObject& ar = (const ReactionMultitailArrowObject&)obj;
            writer.StartObject();
            if (add_reaction_data)
            {
                writer.Key("id");
                writer.String(std::string("arrow") + std::to_string(multi_arrow_id++));
            }

            writer.Key("type");
            writer.String("multi-tailed-arrow");
            writer.Key("data");
            writer.StartObject();

            writer.Key("head");
            writer.StartObject();
            writer.Key("position");
            writer.StartObject();
            writer.Key("x");
            writeFloat(writer, ar.getHead().x);
            writer.Key("y");
            writeFloat(writer, ar.getHead().y);
            writer.Key("z");
            writer.Double(0);
            writer.EndObject();
            writer.EndObject();

            writer.Key("spine");
            writer.StartObject();
            writer.Key("pos");
            writer.StartArray();

            writer.StartObject();
            writer.Key("x");
            writeFloat(writer, ar.getSpineBegin().x);
            writer.Key("y");
            writeFloat(writer, ar.getSpineBegin().y);
            writer.Key("z");
            writer.Double(0);
            writer.EndObject();

            writer.StartObject();
            writer.Key("x");
            writeFloat(writer, ar.getSpineEnd().x);
            writer.Key("y");
            writeFloat(writer, ar.getSpineEnd().y);
            writer.Key("z");
            writer.Double(0);
            writer.EndObject();

            writer.EndArray();
            writer.EndObject();

            writer.Key("tails");
            writer.StartObject();
            writer.Key("pos");
            writer.StartArray();

            for (auto& t : ar.getTails())
            {
                writer.StartObject();
                writer.Key("x");
                writeFloat(writer, t.x);
                writer.Key("y");
                writeFloat(writer, t.y);
                writer.Key("z");
                writer.Double(0);
                writer.EndObject();
            }

            writer.EndArray();
            writer.EndObject();

            writer.Key("zOrder");
            writer.Int(0);

            writer.EndObject();
            writer.EndObject();
        }
        break;
        case ReactionPlusObject::CID: {
            const ReactionPlusObject& rp = (const ReactionPlusObject&)obj;
            writer.StartObject();
            if (add_reaction_data)
            {
                writer.Key("id");
                writer.String(std::string("plus") + std::to_string(plus_id++));
            }
            writer.Key("type");
            writer.String("plus");
            writer.Key("location");
            writer.StartArray();
            writeFloat(writer, rp.getPos().x);
            writeFloat(writer, rp.getPos().y);
            writer.Double(0);
            writer.EndArray();
            writer.EndObject();
        }
        break;
        case SimpleGraphicsObject::CID: {
            auto simple_obj = (const SimpleGraphicsObject*)&obj;
            writer.StartObject();
            writer.Key("type");
            writer.String("simpleObject");
            writer.Key("data");
            writer.StartObject();
            writer.Key("mode");
            switch (simple_obj->_mode)
            {
            case SimpleGraphicsObject::EEllipse:
                writer.String("ellipse");
                break;
            case SimpleGraphicsObject::ERectangle:
                writer.String("rectangle");
                break;
            case SimpleGraphicsObject::ELine:
                writer.String("line");
                break;
            }
            writer.Key("pos");
            writer.StartArray();
            auto& coords = simple_obj->_coordinates;
            writer.WritePoint(coords.first);
            writer.WritePoint(coords.second);
            writer.EndArray();

            // end data
            writer.EndObject();
            // end node
            writer.EndObject();
            break;
        }
        case SimpleTextObject::CID: {
            auto ptext_obj = (const SimpleTextObject*)&obj;
            writer.StartObject();
            if (add_reaction_data)
            {
                writer.Key("id");
                writer.String(std::string("text") + std::to_string(text_id++));
            }
            writer.Key("type");
            writer.String("text");
            if (ket_version.major == KETVersion1.major)
                saveTextV1(writer, *ptext_obj);
            else
                saveTextV2(writer, *ptext_obj);
            writer.EndObject(); // end node
            break;
        }
        case EmbeddedImageObject::CID: {
            auto image_obj = static_cast<const EmbeddedImageObject*>(&obj);
            auto& bbox = image_obj->getBoundingBox();
            writer.StartObject(); // start node
            writer.Key("type");
            writer.String("image");
            writer.Key("format");
            switch (image_obj->getFormat())
            {
            case EmbeddedImageObject::EKETPNG:
                writer.String(KImagePNG);
                break;
            case EmbeddedImageObject::EKETSVG:
                writer.String(KImageSVG);
                break;
            default:
                throw Exception("Bad image format: %d", image_obj->getFormat());
            }

            writer.Key("boundingBox");

            writer.StartObject(); // start bbox
            writer.Key("x");
            writeFloat(writer, bbox.left());
            writer.Key("y");
            writeFloat(writer, bbox.top());
            writer.Key("z");
            writer.Double(0);

            writer.Key("width");
            writeFloat(writer, bbox.width());
            writer.Key("height");
            writeFloat(writer, bbox.height());
            writer.EndObject(); // end bbox

            writer.Key("data");
            writer.String(image_obj->getBase64().c_str());
            writer.EndObject(); // end node
            break;
        }
        }
    }

    if (_rmd)
    {
        auto& complex_molecules_info = _rmd->get().complexMoleculesInfo();
        for (auto& cmol : complex_molecules_info)
        {
            writer.StartObject();
            writer.Key("id");
            std::string complex_mol_id = "complexMol" + std::to_string(cmol.second.first);
            writer.String(complex_mol_id.c_str());
            writer.Key("type");
            writer.String("complexMol");
            writer.Key("molecules");
            writer.StartArray();
            for (auto mol_idx : cmol.second.second)
            {
                std::string mol_id = "mol" + std::to_string(mol_idx);
                writer.String(mol_id.c_str());
            }
            writer.EndArray();
            writer.EndObject();
        }
    }
}

void MoleculeJsonSaver::saveTextV1(JsonWriter& writer, const SimpleTextObject& text_obj)
{
    std::string content = text_obj.content();
    if (content.empty() && text_obj.block().size())
    {
        // generate text from paragraphs
        SimpleTextObjectBuilder tob;
        auto default_fss = text_obj.fontStyles();
        for (const auto& paragraph : text_obj.block())
        {
            // merge font styles: default_fss + paragraph.font_style
            auto paragraph_fss = default_fss;
            paragraph_fss += paragraph.font_style;
            SimpleTextLine line;
            line.text = paragraph.text; // single part
            std::replace(line.text.begin(), line.text.end(), '\r', '\n');
            std::string_view text_view = std::string_view(line.text);
            KETFontStatusMap style_status_map;
            if (paragraph.font_styles.size() > 1)
                for (auto it_fss_kvp = paragraph.font_styles.rbegin(); it_fss_kvp != paragraph.font_styles.rend(); ++it_fss_kvp)
                {
                    auto current_part_fss = paragraph_fss;
                    auto prev_part_fss = paragraph_fss;

                    current_part_fss += it_fss_kvp->second; // current font state

                    auto it_fss_kvp_prev = it_fss_kvp != paragraph.font_styles.rbegin() ? std::prev(it_fss_kvp) : it_fss_kvp;

                    if (it_fss_kvp != it_fss_kvp_prev)
                        prev_part_fss += it_fss_kvp_prev->second; // previous font state

                    auto text_part = it_fss_kvp != it_fss_kvp_prev ? text_view.substr(it_fss_kvp->first, it_fss_kvp_prev->first - it_fss_kvp->first)
                                                                   : text_view.substr(it_fss_kvp->first);

                    for (auto& fss : current_part_fss)
                    {
                        auto fs = fss.first.getFontStyle();
                        auto fs_it = style_status_map.find(fs);
                        // check if font style is already in the map or values are different
                        if (fs_it == style_status_map.end())
                        {
                            // just add new font style with offset and size
                            style_status_map.emplace(
                                std::piecewise_construct, std::forward_as_tuple(fs),
                                std::forward_as_tuple(std::initializer_list<KETFontStyleStatus>{{it_fss_kvp->first, text_part.size(), fss.first.getVal()}}));
                        }
                        else // here we should update offset, size and val
                        {
                            // if val differs from previous or there is an offset gap
                            if (fs_it->second.front().val != fss.first.getVal() || fs_it->second.front().offset != it_fss_kvp_prev->first)
                                fs_it->second.emplace_front(it_fss_kvp->first, text_part.size(), fss.first.getVal());
                            else // extend font style
                            {
                                fs_it->second.front().offset = it_fss_kvp->first;
                                fs_it->second.front().size += text_part.size();
                            }
                        }
                    }
                }
            else
            {
                // add default font styles
            }
            if (style_status_map.size())
            {
                for (auto& [fs, ss_queue] : style_status_map)
                {
                    for (auto& ss : ss_queue)
                    {
                        SimpleTextStyle sts;
                        sts.offset = ss.offset;
                        sts.size = ss.size;
                        if (fs == KETFontStyle::FontStyle::ESize)
                        {
                            if (auto pval = std::get_if<uint32_t>(&ss.val))
                                sts.styles.push_back(std::string(KFontCustomSizeStrV1) + "_" + std::to_string(*pval) + "px");
                        }
                        else
                        {
                            auto it_fs = SimpleTextObject::textStyleMapInvV1().find(fs);
                            if (it_fs != SimpleTextObject::textStyleMapInvV1().end())
                                sts.styles.push_back(it_fs->second);
                        }
                        line.text_styles.push_back(sts);
                    }
                }
            }
            tob.addLine(line);
        }
        if (tob.getLineCounter())
            tob.finalize();
        content = tob.getJsonString();
    }

    writer.Key("data");
    writer.StartObject();
    writer.Key("content");
    writer.String(content.c_str());
    writer.Key("position");
    writer.WritePoint(text_obj.boundingBox().leftTop());
    writer.Key("pos");
    writer.StartArray();
    writer.WritePoint(text_obj.boundingBox().leftTop());
    writer.WritePoint(text_obj.boundingBox().leftBottom());
    writer.WritePoint(text_obj.boundingBox().rightBottom());
    writer.WritePoint(text_obj.boundingBox().rightTop());
    writer.EndArray();
    writer.EndObject();
}

void MoleculeJsonSaver::saveTextV2(JsonWriter& writer, const SimpleTextObject& text_obj)
{
    writer.Key("boundingBox");
    writer.WriteRect(text_obj.boundingBox());
    if (text_obj.alignment().has_value())
        saveAlignment(writer, text_obj.alignment().value());
    if (text_obj.indent().has_value())
    {
        writer.Key("indent");
        writer.Double(text_obj.indent().value());
    }
    if (text_obj.fontStyles().size())
        saveFontStyles(writer, text_obj.fontStyles());
    if (text_obj.block().size())
        saveParagraphs(writer, text_obj);
}

void MoleculeJsonSaver::saveFontStyles(JsonWriter& writer, const FONT_STYLE_SET& fss)
{
    std::vector<std::reference_wrapper<const std::pair<KETFontStyle, bool>>> font_fields;
    for (auto& fs : fss)
    {
        switch (fs.first.getFontStyle())
        {
        case KETFontStyle::FontStyle::EBold:
            writer.Key(KFontBoldStr);
            writer.Bool(fs.second);
            break;
        case KETFontStyle::FontStyle::EItalic:
            writer.Key(KFontItalicStr);
            writer.Bool(fs.second);
            break;
        case KETFontStyle::FontStyle::ESubScript:
            writer.Key(KFontSubscriptStr);
            writer.Bool(fs.second);
            break;
        case KETFontStyle::FontStyle::ESuperScript:
            writer.Key(KFontSuperscriptStr);
            writer.Bool(fs.second);
            break;
        case KETFontStyle::FontStyle::ENone:
            // default style
            break;
        default:
            if (fs.second)
                font_fields.push_back(std::ref(fs));
            break;
        }
    }

    if (font_fields.size())
    {
        writer.Key("font");
        writer.StartObject();
        for (auto& fs_ref : font_fields)
        {
            auto& fs_font = fs_ref.get();
            if (fs_font.second && fs_font.first.hasValue())
                switch (fs_font.first.getFontStyle())
                {
                case KETFontStyle::FontStyle::EColor: {
                    writer.Key(KFontColorStr);
                    std::stringstream ss;
                    ss << "#" << std::hex << fs_font.first.getUInt().value();
                    writer.String(ss.str());
                }
                break;
                case KETFontStyle::FontStyle::EFamily:
                    writer.Key(KFontFamilyStr);
                    writer.String(fs_font.first.getString().value());
                    break;
                case KETFontStyle::FontStyle::ESize:
                    writer.Key(KFontSizeStr);
                    writer.Uint(fs_font.first.getUInt().value());
                    break;
                }
        }
        writer.EndObject();
    }
}

void MoleculeJsonSaver::saveParagraphs(JsonWriter& writer, const SimpleTextObject& text_obj)
{
    const auto& paragraphs = text_obj.block();
    writer.Key("paragraphs");
    writer.StartArray();
    for (const auto& paragraph : paragraphs)
    {
        writer.StartObject();
        if (paragraph.alignment.has_value())
            saveAlignment(writer, paragraph.alignment.value());
        if (paragraph.indent.has_value())
        {
            writer.Key("indent");
            writer.Double(paragraph.indent.value());
        }

        auto def_fss = text_obj.fontStyles();
        def_fss &= paragraph.font_style;

        if (def_fss.size())
            saveFontStyles(writer, def_fss);

        if (paragraph.font_styles.size())
            saveParts(writer, paragraph, def_fss);
        if (paragraph.line_starts.has_value() && paragraph.line_starts.value().size())
        {
            writer.Key("lineStarts");
            writer.StartArray();
            for (auto ls : paragraph.line_starts.value())
                writer.Uint(ls);
            writer.EndArray();
        }
        writer.EndObject();
    }
    writer.EndArray();
}

void MoleculeJsonSaver::saveParts(JsonWriter& writer, const SimpleTextObject::KETTextParagraph& paragraph, const FONT_STYLE_SET& def_fss)
{
    if (paragraph.font_styles.size() > 1)
    {
        std::string_view text_view = std::string_view(paragraph.text);
        writer.Key("parts");
        writer.StartArray();
        for (auto it_fss_kvp = paragraph.font_styles.begin(); it_fss_kvp != std::prev(paragraph.font_styles.end()); ++it_fss_kvp)
        {
            writer.StartObject();
            auto next_it = std::next(it_fss_kvp);
            auto text_part = text_view.substr(it_fss_kvp->first, next_it->first - it_fss_kvp->first);
            writer.Key("text");
            writer.String(std::string(text_part).c_str());
            auto current_part_fss = def_fss;
            current_part_fss &= it_fss_kvp->second;
            if (current_part_fss.size())
                saveFontStyles(writer, current_part_fss);
            writer.EndObject();
        }
        writer.EndArray();
    }
}

void MoleculeJsonSaver::saveAlignment(JsonWriter& writer, SimpleTextObject::TextAlignment alignment)
{
    std::string alignment_str;
    switch (alignment)
    {
    case SimpleTextObject::TextAlignment::ELeft:
        alignment_str = KAlignmentLeft;
        break;
    case SimpleTextObject::TextAlignment::ERight:
        alignment_str = KAlignmentRight;
        break;
    case SimpleTextObject::TextAlignment::ECenter:
        alignment_str = KAlignmentCenter;
        break;
    case SimpleTextObject::TextAlignment::EFull:
        alignment_str = KAlignmentFull;
        break;
    }
    writer.Key("alignment");
    writer.String(alignment_str.c_str());
}
#ifdef _MSC_VER
#pragma warning(pop)
#endif
