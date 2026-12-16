#include <algorithm>
#include <charconv>
#include <cstring>
#include <iterator>
#include <string>
#include <unordered_map>
#include <vector>

#include "base_cpp/output.h"
#include "base_cpp/scanner.h"
#include "layout/molecule_layout.h"
#include "molecule/elements.h"
#include "molecule/ket_document.h"
#include "molecule/ket_document_json_loader.h"
#include "molecule/ket_keys.h"
#include "molecule/meta_commons.h"
#include "molecule/molecule.h"
#include "molecule/molecule_json_loader.h"
#include "molecule/molecule_sgroups.h"
#include "molecule/monomer_commons.h"
#include "molecule/monomers_lib.h"
#include "molecule/monomers_template_library.h"
#include "molecule/query_molecule.h"
#include "molecule/smiles_loader.h"

#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

#ifdef _MSC_VER
#pragma warning(push, 4)
#endif

using namespace rapidjson;
using namespace indigo;
using namespace std;

IMPL_ERROR(MoleculeJsonLoader, "molecule json loader");

namespace
{
    // Whether an S-group of the node, or of an R-group fragment under it, names its parent
    bool nodeNamesSGroupParent(const Value& node)
    {
        if (!node.IsObject())
            return false;
        if (node.HasMember(KetKeySGroups) && node[KetKeySGroups].IsArray())
        {
            const Value& sgroups = node[KetKeySGroups];
            for (SizeType i = 0; i < sgroups.Size(); ++i)
            {
                if (sgroups[i].IsObject() && sgroups[i].HasMember(KetKeyParentId))
                    return true;
            }
        }
        if (node.HasMember(KetKeyFragments) && node[KetKeyFragments].IsArray())
        {
            const Value& fragments = node[KetKeyFragments];
            for (SizeType i = 0; i < fragments.Size(); ++i)
            {
                if (nodeNamesSGroupParent(fragments[i]))
                    return true;
            }
        }
        return false;
    }

    // A KET document as an object of nodes, or the array of nodes a nested loader gets
    bool documentNamesSGroupParent(const Value& document)
    {
        if (document.IsArray())
        {
            for (SizeType i = 0; i < document.Size(); ++i)
            {
                if (nodeNamesSGroupParent(document[i]))
                    return true;
            }
        }
        else if (document.IsObject())
        {
            for (auto member = document.MemberBegin(); member != document.MemberEnd(); ++member)
            {
                if (nodeNamesSGroupParent(member->value))
                    return true;
            }
        }
        return false;
    }
}

MoleculeJsonLoader::MoleculeJsonLoader(Document& ket)
    : _mol_array(kArrayType), _mol_nodes(_mol_array), _meta_objects(kArrayType), _templates(kArrayType), _monomer_array(kArrayType),
      _connection_array(kArrayType), _monomer_shapes(kArrayType), _pmol(0), _pqmol(0), ignore_noncritical_query_features(false),
      valence_mode(ValenceMode::BIOVIA_2009), ignore_bad_valence(false), _components_count(0), _parsed(false), _document(), _annotation(kArrayType)
{
    parse_ket(ket);
    _parsed = true;
}

void MoleculeJsonLoader::parse_ket(Document& ket)
{
    _derive_sgroup_parents = !documentNamesSGroupParent(ket);
    if (ket.HasMember(KetKeyKetVersion))
    {
        const Value& ket_version = ket[KetKeyKetVersion];
        if (!ket_version.IsString())
            throw Error("%s must be a string", KetKeyKetVersion);
        _ket_version = parseKETVersion(ket_version.GetString());
    }

    Value& root = ket["root"];
    if (root.HasMember("nodes"))
    {
        Value& nodes = root["nodes"];

        // rewind to first molecule node
        for (rapidjson::SizeType i = 0; i < nodes.Size(); ++i)
        {
            if (nodes[i].HasMember("$ref"))
            {
                std::string node_name = nodes[i]["$ref"].GetString();
                Value& node = ket[node_name.c_str()];
                std::string node_type = node["type"].GetString();
                if (node_type.compare("molecule") == 0)
                {
                    _mol_ref_to_index.emplace(node_name, static_cast<int>(_mol_nodes.Size()));
                    _mol_nodes.PushBack(node, ket.GetAllocator());
                }
                else if (node_type.compare("rgroup") == 0 && node_name.size() > 2)
                {
                    std::string rg = "rg";
                    int rg_num = std::atoi(node_name.substr(rg.size()).c_str());
                    _rgroups.emplace_back(rg_num, node);
                }
                else if (node_type.compare("monomer") == 0)
                {
                    _monomer_ref_to_id.emplace(node_name, std::atoi(node["id"].GetString()));
                    _monomer_array.PushBack(node, ket.GetAllocator());
                }
                else if (node_type.compare("ambiguousMonomer") == 0)
                {
                    _monomer_ref_to_id.emplace(node_name, std::atoi(node["id"].GetString()));
                    _monomer_array.PushBack(node, ket.GetAllocator());
                }
                else if (node_type == "monomerShape")
                {
                    _monomer_shapes.PushBack(node, ket.GetAllocator());
                }
                else if (node_type == "reaction")
                {
                    // just ignore it
                }
                else
                    throw Error("Unknows node type: %s", node_type.c_str());
            }
            else if (nodes[i].HasMember("type"))
            {
                _meta_objects.PushBack(nodes[i], ket.GetAllocator());
            }
            else
                throw Error("Unsupported node for molecule");
        }
    }

    if (root.HasMember("templates"))
    {
        Value& templates = root["templates"];
        for (rapidjson::SizeType i = 0; i < templates.Size(); ++i)
        {
            std::string template_ref = templates[i]["$ref"].GetString();
            if (ket.HasMember(template_ref.c_str()))
            {
                Value& template_node = ket[template_ref.c_str()];
                // [Sapio] FR-48004 Expose expandedMonomersToAtoms to Python API.
                // Skip null template nodes - they indicate the template was not saved
                // (e.g., due to invalid TGroup data). This allows loading to continue
                // with valid templates while gracefully handling invalid ones.
                if (template_node.IsNull())
                {
                    // Template reference points to null - skip it
                    // This can occur when invalid TGroups are skipped during saving
                    continue;
                }
                // [Sapio] FR-48004 Expose expandedMonomersToAtoms to Python API.
                // Validate template node before accessing to provide clear error messages.
                // This prevents crashes and gives users actionable feedback about corrupted data.
                if (!template_node.IsObject())
                {
                    const char* type_name = "unknown";
                    if (template_node.IsBool())
                        type_name = "boolean";
                    else if (template_node.IsNumber())
                        type_name = "number";
                    else if (template_node.IsString())
                        type_name = "string";
                    else if (template_node.IsArray())
                        type_name = "array";
                    throw Error("Template reference '%s' points to invalid value (expected object, got %s). "
                                "This may indicate corrupted KET JSON data.",
                                template_ref.c_str(), type_name);
                }
                if (!template_node.HasMember("id"))
                {
                    throw Error("Template reference '%s' points to object missing required 'id' field. "
                                "This may indicate corrupted KET JSON data.",
                                template_ref.c_str());
                }
                std::string id = template_node["id"].GetString();
                // [Sapio] FR-48004 Expose expandedMonomersToAtoms to Python API.
                // Use actual index in _templates array, not loop index, to handle skipped null templates.
                // When null templates are skipped with continue, the loop index i doesn't match
                // the actual position in _templates array, causing out-of-bounds access later.
                // This ensures _id_to_template maps template IDs to correct indices in _templates.
                rapidjson::SizeType template_index = _templates.Size();
                _templates.PushBack(template_node, ket.GetAllocator());
                _id_to_template.emplace(id, template_index);
                _template_ref_to_id.emplace(template_ref, id);
            }
        }
    }

    if (root.HasMember("annotation"))
    {
        _annotation.PushBack(root["annotation"], ket.GetAllocator());
    }

    if (root.HasMember(KetKeyConnections))
    {
        Value& connections = root[KetKeyConnections];
        for (rapidjson::SizeType i = 0; i < connections.Size(); ++i)
            _connection_array.PushBack(connections[i], ket.GetAllocator());
    }
}

MoleculeJsonLoader::MoleculeJsonLoader(Scanner& scanner)
    : _mol_array(kArrayType), _mol_nodes(_mol_array), _meta_objects(kArrayType), _templates(kArrayType), _monomer_array(kArrayType),
      _connection_array(kArrayType), _monomer_shapes(kArrayType), _pmol(0), _pqmol(0), ignore_noncritical_query_features(false),
      valence_mode(ValenceMode::BIOVIA_2009), ignore_bad_valence(false), _components_count(0), _parsed(false), _document(), _annotation(kArrayType)
{
    if (scanner.lookNext() == '{')
    {
        Array<char> buf;
        scanner.readAll(buf);
        buf.push(0);
        char* ptr = buf.ptr();
        if (!_document.Parse(ptr).HasParseError())
        {
            if (_document.HasMember("root"))
            {
                parse_ket(_document);
                _parsed = true;
            }
        }
    }
}

MoleculeJsonLoader::MoleculeJsonLoader(Value& mol_nodes)
    : _mol_nodes(mol_nodes), _meta_objects(kArrayType), _templates(kArrayType), _monomer_array(kArrayType), _connection_array(kArrayType),
      _monomer_shapes(kArrayType), _pmol(0), _pqmol(0), ignore_noncritical_query_features(false), ignore_no_chiral_flag(false), skip_3d_chirality(false),
      treat_x_as_pseudoatom(false), treat_stereo_as(0), valence_mode(ValenceMode::BIOVIA_2009), ignore_bad_valence(false), _components_count(0), _parsed(true),
      _document(), _annotation(kArrayType)
{
    _derive_sgroup_parents = !documentNamesSGroupParent(mol_nodes);
}

void MoleculeJsonLoader::setOptions(const LoaderOptions& opts)
{
    stereochemistry_options = opts.stereochemistry_options;
    valence_mode = opts.valence_mode;
    ignore_bad_valence = opts.ignore_bad_valence;
    ignore_no_chiral_flag = opts.ignore_no_chiral_flag;
    ignore_noncritical_query_features = opts.ignore_noncritical_query_features;
    skip_3d_chirality = opts.skip_3d_chirality;
    treat_x_as_pseudoatom = opts.treat_x_as_pseudoatom;
}

LoaderOptions MoleculeJsonLoader::getOptions() const
{
    LoaderOptions opts;
    opts.stereochemistry_options = stereochemistry_options;
    opts.valence_mode = valence_mode;
    opts.ignore_bad_valence = ignore_bad_valence;
    opts.ignore_no_chiral_flag = ignore_no_chiral_flag;
    opts.ignore_noncritical_query_features = ignore_noncritical_query_features;
    opts.skip_3d_chirality = skip_3d_chirality;
    opts.treat_x_as_pseudoatom = treat_x_as_pseudoatom;
    return opts;
}

bool MoleculeJsonLoader::isParsed() const
{
    return _parsed;
}

int MoleculeJsonLoader::addBondToMoleculeQuery(int beg, int end, int order, int topology, int direction)
{
    return _pqmol->addBond(beg, end, QueryMolecule::createQueryMoleculeBond(order, topology, direction));
}

int MoleculeJsonLoader::addAtomToMoleculeQuery(const char* label, int element, int charge, int valence, int radical, int isotope)
{
    std::unique_ptr<QueryMolecule::Atom> atom = std::make_unique<QueryMolecule::Atom>();
    int atom_type = QueryMolecule::QUERY_ATOM_UNKNOWN;
    if (element != -1 && element < ELEM_MAX)
        atom = std::make_unique<QueryMolecule::Atom>(QueryMolecule::ATOM_NUMBER, element);
    else if (element == ELEM_ATOMLIST)
    {
        atom = std::make_unique<QueryMolecule::Atom>(); // ATOM_LIST
    }
    else
    {
        atom_type = QueryMolecule::getAtomType(label);
        switch (atom_type)
        {
        case _ATOM_PSEUDO:
            atom = std::make_unique<QueryMolecule::Atom>(QueryMolecule::ATOM_PSEUDO, label);
            break;
        case _ATOM_A:
            atom.reset(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_H)));
            break;
        case _ATOM_STAR:
            atom->type = QueryMolecule::ATOM_STAR;
            break;
        case _ATOM_AH:
            atom->type = QueryMolecule::OP_NONE;
            break;
        case _ATOM_QH:
            atom.reset(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_C)));
            break;
        case _ATOM_Q:
            atom.reset(QueryMolecule::Atom::und(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_H)),
                                                QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_C))));
            break;
        case _ATOM_XH:
            atom->children.add(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_H));
            atom->type = QueryMolecule::OP_OR;
        case _ATOM_X:
            atom->type = QueryMolecule::OP_OR;
            atom->children.add(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_F));
            atom->children.add(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Cl));
            atom->children.add(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Br));
            atom->children.add(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_I));
            atom->children.add(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_At));
            break;
        case _ATOM_MH:
            atom->type = QueryMolecule::OP_AND;
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_C)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_N)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_O)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_F)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_P)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_S)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Cl)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Se)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Br)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_I)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_At)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_He)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Ne)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Ar)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Kr)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Xe)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Rn)));
            break;
        case _ATOM_M:
            atom->type = QueryMolecule::OP_AND;
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_C)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_N)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_O)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_F)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_P)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_S)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Cl)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Se)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Br)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_I)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_At)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_He)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Ne)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Ar)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Kr)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Xe)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_Rn)));
            atom->children.add(QueryMolecule::Atom::nicht(new QueryMolecule::Atom(QueryMolecule::ATOM_NUMBER, ELEM_H)));
            break;
        case _ATOM_R:
            atom = std::make_unique<QueryMolecule::Atom>(QueryMolecule::ATOM_RSITE, 0);
            break;
        }
    }

    if (charge != 0)
        atom.reset(QueryMolecule::Atom::und(atom.release(), new QueryMolecule::Atom(QueryMolecule::ATOM_CHARGE, charge)));

    if (valence > 0)
        atom.reset(QueryMolecule::Atom::und(atom.release(), new QueryMolecule::Atom(QueryMolecule::ATOM_TOTAL_BOND_ORDER, valence)));

    if (isotope != 0)
        atom.reset(QueryMolecule::Atom::und(atom.release(), new QueryMolecule::Atom(QueryMolecule::ATOM_ISOTOPE, isotope)));
    if (radical != 0)
        atom.reset(QueryMolecule::Atom::und(atom.release(), new QueryMolecule::Atom(QueryMolecule::ATOM_RADICAL, radical)));

    auto atom_idx = _pqmol->addAtom(atom.release());
    // if (label != nullptr && label[0] == '*' && label[1] == 0)
    //     _pqmol->setAlias(atom_idx, label);
    return atom_idx;
}

void MoleculeJsonLoader::validateMoleculeBond(int order)
{
    if (order == BOND_SINGLE || order == BOND_DOUBLE || order == BOND_TRIPLE || order == BOND_AROMATIC || order == _BOND_COORDINATION ||
        order == _BOND_HYDROGEN)
        return;
    else if (order == _BOND_SINGLE_OR_DOUBLE)
        throw Error("'single or double' bonds are allowed only for queries");
    else if (order == _BOND_SINGLE_OR_AROMATIC)
        throw Error("'single or aromatic' bonds are allowed only for queries");
    else if (order == _BOND_DOUBLE_OR_AROMATIC)
        throw Error("'double or aromatic' bonds are allowed only for queries");
    else if (order == _BOND_ANY)
        throw Error("'any' bonds are allowed only for queries");
    else
        throw Error("unknown bond type: %d", order);
}

void MoleculeJsonLoader::parseAtoms(const rapidjson::Value& atoms, BaseMolecule& mol, std::vector<EnhancedStereoCenter>& stereo_centers)
{
    mol.reaction_atom_mapping.clear_resize(atoms.Size());
    mol.reaction_atom_mapping.zerofill();
    mol.reaction_atom_inversion.clear_resize(atoms.Size());
    mol.reaction_atom_inversion.zerofill();
    mol.reaction_atom_exact_change.clear_resize(atoms.Size());
    mol.reaction_atom_exact_change.zerofill();

    std::vector<int> hcounts;
    hcounts.resize(atoms.Size(), 0);
    for (SizeType i = 0; i < atoms.Size(); i++)
    {
        std::string label;
        int atom_idx = 0, charge = 0, valence = -1, radical = 0, isotope = 0, elem = 0, rsite_idx = 0;
        bool is_not_list = false;
        std::unique_ptr<QueryMolecule::Atom> atomlist;
        const Value& a = atoms[i];
        if (a.HasMember("isotope"))
            isotope = a["isotope"].GetInt();
        if (a.HasMember("attachmentPoints"))
        {
            int val = a["attachmentPoints"].GetInt();
            for (int att_idx = 0; (1 << att_idx) <= val; att_idx++)
                if (val & (1 << att_idx))
                    mol.addAttachmentPoint(att_idx + 1, i);
        }

        if (a.HasMember("type"))
        {
            std::string atom_type = a["type"].GetString();
            if (atom_type == "rg-label" && a.HasMember("$refs") && a["$refs"].Size())
            {
                std::string ref = a["$refs"][0].GetString();
                if (ref.find("rg-") == 0 && ref.erase(0, 3).size())
                {
                    rsite_idx = std::stoi(ref);
                    elem = ELEM_RSITE;
                    label = "R";
                    if (a.HasMember("attachmentOrder"))
                    {
                        const auto& rattachments = a["attachmentOrder"];
                        for (SizeType j = 0; j < rattachments.Size(); ++j)
                        {
                            const auto& rattachment = rattachments[j];
                            if (rattachment.HasMember("attachmentAtom"))
                            {
                                auto attindex = rattachment["attachmentAtom"].GetInt();
                                int attid = -1;
                                if (rattachment.HasMember("attachmentId"))
                                {
                                    attid = rattachment["attachmentId"].GetInt();
                                }
                                mol.setRSiteAttachmentOrder(i, attindex, attid);
                            }
                        }
                    }
                }
                else
                    throw Error("invalid refs: %s", ref.c_str());
            }
            else if (atom_type == "atom-list")
            {
                if (!_pqmol)
                    throw Error("atom-list is allowed only for queries");
                is_not_list = a.HasMember("notList") ? a["notList"].GetBool() : false;
                const Value& elements = a["elements"];
                int pseudo_count = 0;
                elem = ELEM_ATOMLIST;
                for (rapidjson::SizeType j = 0; j < elements.Size(); ++j)
                {
                    auto elem_label = elements[j].GetString();
                    int list_elem = Element::fromString2(elem_label);
                    std::unique_ptr<QueryMolecule::Atom> cur_atom;
                    if (list_elem != -1)
                    {
                        cur_atom = std::make_unique<QueryMolecule::Atom>(QueryMolecule::ATOM_NUMBER, list_elem);
                    }
                    else
                    {
                        pseudo_count++;
                        if (pseudo_count > 1)
                            throw Error("%s inside atom list, if present, must be single", elem_label);
                        cur_atom = std::make_unique<QueryMolecule::Atom>(QueryMolecule::ATOM_PSEUDO, elem_label);
                    }

                    if (atomlist.get() == 0)
                        atomlist.reset(cur_atom.release());
                    else
                        atomlist.reset(QueryMolecule::Atom::oder(atomlist.release(), cur_atom.release()));
                }

                if (is_not_list)
                    atomlist.reset(QueryMolecule::Atom::nicht(atomlist.release()));
            }
            else
                throw Error("invalid atom type: %s", atom_type.c_str());
        }
        else
        {
            label = a["label"].GetString();
            if (label == "D")
            {
                elem = ELEM_H;
                isotope = DEUTERIUM;
            }
            else if (label == "T")
            {
                elem = ELEM_H;
                isotope = TRITIUM;
            }
            else
            {
                elem = Element::fromString2(label.c_str());
                if (elem == -1)
                {
                    const int query_atom_type = QueryMolecule::getAtomType(label.c_str());
                    const bool is_molecule_pseudoatom = query_atom_type == _ATOM_PSEUDO || query_atom_type == _ATOM_STAR;
                    if (!_pqmol && !is_molecule_pseudoatom)
                        throw Error("'%s' label is allowed only for queries", label.c_str());
                    elem = ELEM_PSEUDO;
                }
            }
        }

        if (a.HasMember(KetKeyCharge))
            charge = a[KetKeyCharge].GetInt();
        if (a.HasMember("explicitValence"))
            valence = a["explicitValence"].GetInt();
        if (a.HasMember(KetKeyRadical))
            radical = a[KetKeyRadical].GetInt();

        if (_pmol)
        {
            atom_idx = _pmol->addAtom(elem);
            _pmol->setAtomCharge_Silent(atom_idx, charge);
            _pmol->setAtomRadical(atom_idx, radical);
            _pmol->setAtomIsotope(atom_idx, isotope);
            if (valence >= 0 && valence <= 14)
                _pmol->setExplicitValence(atom_idx, valence);
            if (valence == 15)
                _pmol->setExplicitValence(atom_idx, 0);
            if (elem == ELEM_PSEUDO)
            {
                _pmol->setPseudoAtom(atom_idx, label.c_str());
            }
        }
        else
        {
            atom_idx = addAtomToMoleculeQuery(label.c_str(), elem, charge, valence, radical, isotope);

            if (atomlist.get())
                _pqmol->resetAtom(atom_idx, QueryMolecule::Atom::und(_pqmol->releaseAtom(atom_idx), atomlist.release()));
        }

        if (a.HasMember("selected") && a["selected"].GetBool())
        {
            if (_pmol)
                _pmol->selectAtom(atom_idx);
            else
                _pqmol->selectAtom(atom_idx);
        }

        if (a.HasMember("ringBondCount"))
        {
            if (_pqmol)
            {
                int rbcount = a["ringBondCount"].GetInt();
                if (rbcount == -1) // no ring bonds
                    _pqmol->resetAtom(atom_idx,
                                      QueryMolecule::Atom::und(_pqmol->releaseAtom(atom_idx), new QueryMolecule::Atom(QueryMolecule::ATOM_RING_BONDS, 0)));
                else if (rbcount == -2) // as drawn
                {
                    int k, rbonds = 0;
                    const Vertex& vertex = _pqmol->getVertex(atom_idx);

                    for (k = vertex.neiBegin(); k != vertex.neiEnd(); k = vertex.neiNext(k))
                        if (_pqmol->getEdgeTopology(vertex.neiEdge(k)) == TOPOLOGY_RING)
                            rbonds++;

                    _pqmol->resetAtom(atom_idx, QueryMolecule::Atom::und(_pqmol->releaseAtom(atom_idx),
                                                                         new QueryMolecule::Atom(QueryMolecule::ATOM_RING_BONDS_AS_DRAWN, rbonds)));
                }
                else if (rbcount > 1)
                    _pqmol->resetAtom(atom_idx, QueryMolecule::Atom::und(_pqmol->releaseAtom(atom_idx),
                                                                         new QueryMolecule::Atom(QueryMolecule::ATOM_RING_BONDS, rbcount, rbcount)));
                else
                    throw Error("ring bond count = %d makes no sense", rbcount);
            }
            else if (!ignore_noncritical_query_features)
                throw Error("ring bond count is allowed only for queries");
        }

        if (a.HasMember("substitutionCount"))
        {
            if (!_pqmol)
                throw Error("substitution counts are allowed only for queries");
            int sub_count = a["substitutionCount"].GetInt();

            if (sub_count == -1) // no substitution
                _pqmol->resetAtom(atom_idx,
                                  QueryMolecule::Atom::und(_pqmol->releaseAtom(atom_idx), new QueryMolecule::Atom(QueryMolecule::ATOM_SUBSTITUENTS, 0)));
            else if (sub_count == -2)
            {
                _pqmol->resetAtom(atom_idx,
                                  QueryMolecule::Atom::und(_pqmol->releaseAtom(atom_idx), new QueryMolecule::Atom(QueryMolecule::ATOM_SUBSTITUENTS_AS_DRAWN,
                                                                                                                  _pqmol->getVertex(atom_idx).degree())));
            }
            else if (sub_count > 0)
                _pqmol->resetAtom(
                    atom_idx, QueryMolecule::Atom::und(_pqmol->releaseAtom(atom_idx), new QueryMolecule::Atom(QueryMolecule::ATOM_SUBSTITUENTS, sub_count)));
            else
                throw Error("invalid SUB value: %d", sub_count);
        }

        if (a.HasMember("hCount"))
        {
            if (!_pqmol)
            {
                if (!ignore_noncritical_query_features)
                    throw Error("H count is allowed only for queries");
            }
            hcounts[atom_idx] = a["hCount"].GetInt();
        }

        if (a.HasMember("implicitHCount"))
        {
            if (_pmol)
                _pmol->setImplicitH(atom_idx, a["implicitHCount"].GetInt());
            else
            {
                int count = a["implicitHCount"].GetInt();
                if (count < 0)
                    throw Error("Wrong value for implicitHCount: %d", count);
                _pqmol->resetAtom(atom_idx,
                                  QueryMolecule::Atom::und(_pqmol->releaseAtom(atom_idx), new QueryMolecule::Atom(QueryMolecule::ATOM_IMPLICIT_H, count)));
            }
        }

        if (a.HasMember("invRet"))
        {
            mol.reaction_atom_inversion[atom_idx] = a["invRet"].GetInt();
        }

        if (a.HasMember("unsaturatedAtom"))
        {
            if (_pqmol)
            {
                if (a["unsaturatedAtom"].GetBool())
                    _pqmol->resetAtom(atom_idx, QueryMolecule::Atom::und(_pqmol->releaseAtom(i), new QueryMolecule::Atom(QueryMolecule::ATOM_UNSATURATION, 0)));
            }
            else if (!ignore_noncritical_query_features)
                throw Error("unsaturation flag is allowed only for queries");
        }

        if (a.HasMember("exactChangeFlag"))
        {
            mol.reaction_atom_exact_change[atom_idx] = a["exactChangeFlag"].GetBool();
        }

        if (a.HasMember("mapping"))
        {
            mol.reaction_atom_mapping[atom_idx] = a["mapping"].GetInt();
        }

        if (rsite_idx)
            mol.allowRGroupOnRSite(atom_idx, rsite_idx);

        if (a.HasMember("stereoLabel"))
        {
            std::string sl = a["stereoLabel"].GetString();
            if (sl.find("abs") != std::string::npos)
            {
                stereo_centers.emplace_back(atom_idx, MoleculeStereocenters::ATOM_ABS, 1);
            }
            else if (sl.find("or") != std::string::npos)
            {
                int grp = std::stoi(sl.substr(2));
                if (grp)
                    stereo_centers.emplace_back(atom_idx, MoleculeStereocenters::ATOM_OR, grp);
            }
            else if (sl.find("&") != std::string::npos)
            {
                int grp = std::stoi(sl.substr(1));
                if (grp)
                    stereo_centers.emplace_back(atom_idx, MoleculeStereocenters::ATOM_AND, grp);
            }
        }

        if (a.HasMember("location"))
        {
            const Value& coords = a["location"];
            if (coords.Size() > 0)
            {
                Vec3f a_pos;
                a_pos.x = coords[0].GetFloat();
                a_pos.y = coords[1].GetFloat();
                a_pos.z = coords[2].GetFloat();
                mol.setAtomXyz(atom_idx, a_pos);
            }
        }

        if (a.HasMember("alias"))
        {
            mol.setAlias(atom_idx, a["alias"].GetString());
        }

        if (a.HasMember("cip"))
        {
            std::string cip_str = a["cip"].GetString();
            auto cip = stringToCIP(cip_str);
            if (cip != CIPDesc::NONE)
                mol.setAtomCIP(atom_idx, cip);
        }

        if (a.HasMember("queryProperties"))
        {
            if (_pqmol)
            {
                auto qProps = a["queryProperties"].GetObject();
                if (qProps.HasMember("customQuery"))
                {
                    std::string customQuery = qProps["customQuery"].GetString();
                    std::unique_ptr<QueryMolecule::Atom> atom = make_unique<QueryMolecule::Atom>();
                    SmilesLoader::readSmartsAtomStr(customQuery, atom);
                    _pqmol->resetAtom(atom_idx, atom.release());
                }
                else
                {
                    if (qProps.HasMember("aromaticity"))
                    {
                        std::string arom = qProps["aromaticity"].GetString();
                        int aromatic;
                        if (arom == ATOM_AROMATIC_STR)
                            aromatic = ATOM_AROMATIC;
                        else if (arom == ATOM_ALIPHATIC_STR)
                            aromatic = ATOM_ALIPHATIC;
                        else
                            throw Error("Wrong value for aromaticity.");
                        _pqmol->resetAtom(atom_idx, QueryMolecule::Atom::und(_pqmol->releaseAtom(atom_idx),
                                                                             new QueryMolecule::Atom(QueryMolecule::ATOM_AROMATICITY, aromatic)));
                    }
                    if (qProps.HasMember("ringMembership"))
                    {
                        int rmem = qProps["ringMembership"].GetInt();
                        _pqmol->resetAtom(
                            atom_idx, QueryMolecule::Atom::und(_pqmol->releaseAtom(atom_idx), new QueryMolecule::Atom(QueryMolecule::ATOM_SSSR_RINGS, rmem)));
                    }
                    if (qProps.HasMember("ringSize"))
                    {
                        int rsize = qProps["ringSize"].GetInt();
                        _pqmol->resetAtom(atom_idx, QueryMolecule::Atom::und(_pqmol->releaseAtom(atom_idx),
                                                                             new QueryMolecule::Atom(QueryMolecule::ATOM_SMALLEST_RING_SIZE, rsize)));
                    }
                    if (qProps.HasMember("connectivity"))
                    {
                        int conn = qProps["connectivity"].GetInt();
                        _pqmol->resetAtom(
                            atom_idx, QueryMolecule::Atom::und(_pqmol->releaseAtom(atom_idx), new QueryMolecule::Atom(QueryMolecule::ATOM_CONNECTIVITY, conn)));
                    }
                    if (qProps.HasMember("chirality"))
                    {
                        std::string chirality_value = qProps["chirality"].GetString();
                        int chirality;
                        if (chirality_value == "clockwise")
                            chirality = QueryMolecule::CHIRALITY_CLOCKWISE;
                        else if (chirality_value == "anticlockwise")
                            chirality = QueryMolecule::CHIRALITY_ANTICLOCKWISE;
                        else
                            throw Error("Wrong value for chirality.");
                        _pqmol->resetAtom(atom_idx, QueryMolecule::Atom::und(
                                                        _pqmol->releaseAtom(atom_idx),
                                                        new QueryMolecule::Atom(QueryMolecule::ATOM_CHIRALITY, QueryMolecule::CHIRALITY_GENERAL, chirality)));
                    }
                }
            }
            else
                throw Error("queryProperties is allowed only for queries");
        }
    }

    if (_pqmol)
        for (int k = 0; k < static_cast<int>(hcounts.size()); k++)
        {
            int expl_h = 0;

            if (hcounts[k] >= 0)
            {
                // count explicit hydrogens
                const Vertex& vertex = mol.getVertex(k);
                int i;

                for (i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
                {
                    if (mol.getAtomNumber(vertex.neiVertex(i)) == ELEM_H)
                        expl_h++;
                }
            }

            if (hcounts[k] == 1)
            {
                // no hydrogens unless explicitly drawn
                _pqmol->resetAtom(k, QueryMolecule::Atom::und(_pqmol->releaseAtom(k), new QueryMolecule::Atom(QueryMolecule::ATOM_TOTAL_H, expl_h)));
            }
            else if (hcounts[k] > 1)
            {
                // no hydrogens unless explicitly drawn
                _pqmol->resetAtom(
                    k, QueryMolecule::Atom::und(_pqmol->releaseAtom(k), new QueryMolecule::Atom(QueryMolecule::ATOM_TOTAL_H, expl_h + hcounts[k] - 1, 100)));
            }
        }
}

void MoleculeJsonLoader::parseBonds(const rapidjson::Value& bonds, BaseMolecule& mol)
{
    mol.reaction_bond_reacting_center.clear_resize(bonds.Size());
    mol.reaction_bond_reacting_center.zerofill();

    for (SizeType i = 0; i < bonds.Size(); i++)
    {
        const Value& b = bonds[i];
        const Value& refs = b["atoms"];
        int bond_idx = 0;
        if (b.HasMember("customQuery"))
        {
            if (!_pqmol)
                throw Error("customQuery is allowed only for queries");
            std::string customQuery = b["customQuery"].GetString();
            std::unique_ptr<QueryMolecule::Bond> bond = make_unique<QueryMolecule::Bond>();
            SmilesLoader::readSmartsBondStr(customQuery, bond);
            if (refs.Size() == 2)
            {
                int begin = refs[0].GetInt();
                int end = refs[1].GetInt();
                bond_idx = _pqmol->addBond(begin, end, bond.release());
            }
            else
            {
                throw Error("Wrong bond atoms count");
            }
        }
        else
        {
            int stereo = 0;
            if (b.HasMember("stereo"))
            {
                stereo = b["stereo"].GetInt();
            }

            int topology = 0;
            if (b.HasMember("topology"))
            {
                topology = b["topology"].GetInt();
                if (topology != 0 && _pmol)
                    if (!ignore_noncritical_query_features)
                        throw Error("bond topology is allowed only for queries");
            }

            int rcenter = 0;
            if (b.HasMember("center"))
            {
                rcenter = b["center"].GetInt();
            }

            int order = b["type"].GetInt();
            if (_pmol)
                validateMoleculeBond(order);
            if (refs.Size() > 1)
            {
                int a1 = refs[0].GetInt();
                int a2 = refs[1].GetInt();
                int direction = BOND_ZERO;
                if (_pqmol && stereo && order == BOND_SINGLE)
                {
                    if (stereo == BIOVIA_STEREO_UP)
                        direction = BOND_UP;
                    else if (stereo == BIOVIA_STEREO_DOWN)
                        direction = BOND_DOWN;
                }
                bond_idx = _pmol ? _pmol->addBond_Silent(a1, a2, order) : addBondToMoleculeQuery(a1, a2, order, topology, direction);
                if (stereo)
                {
                    switch (stereo)
                    {
                    case BIOVIA_STEREO_UP:
                        mol.setBondDirection(bond_idx, BOND_UP);
                        break;
                    case BIOVIA_STEREO_DOUBLE_CISTRANS:
                        mol.cis_trans.ignore(bond_idx);
                        mol.setBondDirection(bond_idx, BOND_EITHER);
                        break;
                    case BIOVIA_STEREO_ETHER:
                        mol.setBondDirection(bond_idx, BOND_EITHER);
                        break;
                    case BIOVIA_STEREO_DOWN:
                        mol.setBondDirection(bond_idx, BOND_DOWN);
                        break;
                    default:
                        break;
                    }
                }

                if (b.HasMember("cip"))
                {
                    std::string cip_str = b["cip"].GetString();
                    auto cip = stringToCIP(cip_str);
                    if (cip != CIPDesc::NONE)
                        mol.setBondCIP(bond_idx, cip);
                }

                if (rcenter)
                {
                    mol.reaction_bond_reacting_center[i] = rcenter;
                }
            }
            else
            {
                // TODO:
            }
        }
        if (b.HasMember("selected"))
        {
            if (b["selected"].GetBool())
            {
                if (_pmol)
                    _pmol->selectBond(bond_idx);
                else
                    _pqmol->selectBond(bond_idx);
            }
        }
    }
}

void MoleculeJsonLoader::parseHighlight(const rapidjson::Value& highlight, BaseMolecule& mol)
{
    for (rapidjson::SizeType i = 0; i < highlight.Size(); ++i)
    {
        const rapidjson::Value& val = highlight[i];
        if (val.HasMember("entityType") && val.HasMember("items"))
        {
            const rapidjson::Value& items = val["items"];
            std::string et = val["entityType"].GetString();
            if (et == "atoms")
            {
                for (rapidjson::SizeType j = 0; j < items.Size(); ++j)
                    mol.highlightAtom(items[j].GetInt());
            }
            else if (et == "bonds")
            {
                for (rapidjson::SizeType j = 0; j < items.Size(); ++j)
                    mol.highlightBond(items[j].GetInt());
            }
        }
    }
}

void MoleculeJsonLoader::handleSGroup(SGroup& sgroup, const std::unordered_set<int>& atoms, BaseMolecule& bmol)
{
    int start = -1;
    int end = -1;
    int end_bond = -1, start_bond = -1;

    for (auto j : bmol.edges())
    {
        if (!bmol.hasEdge(j))
            continue;

        const Edge& edge = bmol.getEdge(j);
        auto itbeg = atoms.find(edge.beg);
        auto itend = atoms.find(edge.end);

        if (itbeg == atoms.end() && itend == atoms.end())
            continue;
        if (itbeg != atoms.end() && itend != atoms.end())
            continue;
        else
        {
            // bond going out of the sgroup
            if (start_bond == -1)
            {
                start_bond = j;
                start = itbeg != atoms.end() ? *itbeg : *itend;
            }
            else if (end_bond == -1)
            {
                end_bond = j;
                end = itbeg != atoms.end() ? *itbeg : *itend;
            }
        }
    }

    if (sgroup.sgroup_type == SGroup::SG_TYPE_MUL)
    {
        // A repeat copies the groups inside the unit, repeating units and multiple groups aside. A group around the unit
        // is not copied: the repeats join it in addRepeatsToEnclosingGroups.
        std::unique_ptr<BaseMolecule> unit_source(bmol.neu());
        unit_source->clone_KeepIndices(bmol);
        std::vector<int> not_repeated;
        for (int i = unit_source->sgroups.begin(); i != unit_source->sgroups.end(); i = unit_source->sgroups.next(i))
        {
            const SGroup& group = unit_source->sgroups.getSGroup(i);
            const bool inside = std::all_of(group.atoms.begin(), group.atoms.end(), [&atoms](int atom) { return atoms.count(atom) > 0; });
            if (!inside || group.sgroup_type == SGroup::SG_TYPE_SRU || group.sgroup_type == SGroup::SG_TYPE_MUL)
                not_repeated.push_back(i);
        }
        for (int i : not_repeated)
            unit_source->sgroups.remove(i);

        QS_DEF(Array<int>, mapping);
        std::unique_ptr<BaseMolecule> rep(bmol.neu());
        rep->makeSubmolecule(*unit_source, sgroup.atoms, &mapping, 0);

        int rep_start{-1};
        if (start != -1)
            rep_start = mapping[start];

        int rep_end{-1};
        if (end != -1)
            rep_end = mapping[end];

        MultipleGroup& mg = (MultipleGroup&)sgroup;
        const int multiplier = mg.multiplier.value_or(0);
        if (multiplier > 1)
        {
            int start_order = start_bond >= 0 ? bmol.getBondOrder(start_bond) : -1;
            int end_order = end_bond >= 0 ? bmol.getBondOrder(end_bond) : -1;
            for (int j = 0; j < multiplier - 1; j++)
            {
                bmol.mergeWithMolecule(*rep, &mapping, 0);
                int k;
                for (k = rep->vertexBegin(); k != rep->vertexEnd(); k = rep->vertexNext(k))
                    sgroup.atoms.push(mapping[k]);
                if (rep_end >= 0 && end_bond >= 0)
                {
                    int external = bmol.getEdge(end_bond).findOtherEnd(end);
                    bmol.removeBond(end_bond);
                    if (_pmol != 0)
                    {
                        _pmol->addBond(end, mapping[rep_start], start_order);
                        end_bond = _pmol->addBond(mapping[rep_end], external, end_order);
                    }
                    else
                    {
                        _pqmol->addBond(end, mapping[rep_start], new QueryMolecule::Bond(QueryMolecule::BOND_ORDER, start_order));
                        end_bond = _pqmol->addBond(mapping[rep_end], external, new QueryMolecule::Bond(QueryMolecule::BOND_ORDER, end_order));
                    }
                    end = mapping[rep_end];
                }
            }
        }
    }
}

void MoleculeJsonLoader::setStereoFlagPosition(const rapidjson::Value& pos, int fragment_index, BaseMolecule& mol)
{
    Vec3f s_pos;
    if (pos.HasMember("x"))
        s_pos.x = pos["x"].GetFloat();

    if (pos.HasMember("y"))
        s_pos.y = pos["y"].GetFloat();

    if (pos.HasMember("z"))
        s_pos.z = pos["z"].GetFloat();

    mol.setStereoFlagPosition(fragment_index, s_pos);
}

// A molfile stores a multiple group expanded, and a group around it lists the repeats among its atoms
static void addRepeatsToEnclosingGroups(BaseMolecule& mol)
{
    for (int i = mol.sgroups.begin(); i != mol.sgroups.end(); i = mol.sgroups.next(i))
    {
        const SGroup& sgroup = mol.sgroups.getSGroup(i);
        if (sgroup.sgroup_type != SGroup::SG_TYPE_MUL)
            continue;
        const Array<int>& unit = ((const MultipleGroup&)sgroup).parent_atoms;
        if (unit.size() == 0 || sgroup.atoms.size() == unit.size())
            continue;
        const std::unordered_set<int> unit_atoms(unit.begin(), unit.end());
        for (int j = mol.sgroups.begin(); j != mol.sgroups.end(); j = mol.sgroups.next(j))
        {
            SGroup& other = mol.sgroups.getSGroup(j);
            if (other.sgroup_type == SGroup::SG_TYPE_MUL || other.sgroup_type == SGroup::SG_TYPE_DAT || other.atoms.size() <= unit.size())
                continue;
            const std::unordered_set<int> atoms(other.atoms.begin(), other.atoms.end());
            if (!std::all_of(unit.begin(), unit.end(), [&atoms](int atom) { return atoms.count(atom) > 0; }))
                continue;
            for (int atom : sgroup.atoms)
                if (unit_atoms.count(atom) == 0)
                    other.atoms.push(atom);
        }
    }
}

static void setCrossingBonds(SGroup& sgroup, BaseMolecule& mol)
{
    const std::unordered_set<int> atoms(sgroup.atoms.begin(), sgroup.atoms.end());
    sgroup.xbonds.clear();
    for (int atom : atoms)
    {
        const Vertex& vertex = mol.getVertex(atom);
        for (int i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
            if (atoms.count(vertex.neiVertex(i)) == 0)
                sgroup.xbonds.push(vertex.neiEdge(i));
    }
    std::sort(sgroup.xbonds.begin(), sgroup.xbonds.end());
}

namespace
{
    // The KET contract bounds "mul": a multiple group repeats its unit at least once and at most a thousand times
    const int MIN_MULTIPLIER = 1;
    const int MAX_MULTIPLIER = 1000;
    const int NO_SGROUP = -1;

    // What the reader knows about one item of "sgroups" before it creates any group
    struct KetSGroupEntry
    {
        std::string name; // for messages
        bool query_component = false;
        int sg_type = NO_SGROUP;
        int brk_style = SGroup::BRACKET_STYLE_SQUARE;
        std::unordered_set<int> atoms;
        int parent = NO_SGROUP;  // position of the parent in "sgroups"
        int created = NO_SGROUP; // the S-group made of the item
    };

    // The pool of bonds does not check the range of an index in the release WebAssembly build; the pool of atoms does
    bool isBondOf(BaseMolecule& mol, int idx)
    {
        return idx >= 0 && idx < mol.edgeEnd() && mol.hasEdge(idx);
    }

    // A name is spelled exactly as its table in SGroup spells it; the table itself ignores case. -1 for anything else
    int exactCode(int (*codeOf)(const char*), const char* (*nameOf)(int), const char* name)
    {
        const int code = codeOf(name);
        return code >= 0 && std::strcmp(nameOf(code), name) == 0 ? code : -1;
    }

    int exactSGroupType(const char* name)
    {
        return exactCode(SGroup::getType, SGroup::typeToString, name);
    }

    int exactConnectivity(const char* name)
    {
        return exactCode(SGroup::getConnectivity, SGroup::connectivityToString, name);
    }

    int exactSubtype(const char* name)
    {
        return exactCode(SGroup::getSubtype, SGroup::subtypeToString, name);
    }

    std::string jsonText(const Value& value)
    {
        StringBuffer buffer;
        Writer<StringBuffer> writer(buffer);
        value.Accept(writer);
        return buffer.GetString();
    }

    // "S-group #2 (id 5) of molecule #0": positions count from 0, as KET indices do
    std::string sgroupName(int node_idx, SizeType position, const Value& s)
    {
        std::string name = "S-group #" + std::to_string(position);
        if (s.IsObject() && s.HasMember(KetKeyId))
            name += " (id " + jsonText(s[KetKeyId]) + ")";
        return name + " of molecule #" + std::to_string(node_idx);
    }

    bool isNonNegativeInt(const Value& value)
    {
        return value.IsInt() && value.GetInt() >= 0;
    }

    const char* const NOT_A_STRING = "is not a string";
    const char* const NOT_A_BOOLEAN = "is not a boolean";
    const char* const NOT_AN_OBJECT = "is not an object";
    const char* const NOT_A_SINGLE_CHARACTER = "is not a single character";

    // "S-group #0 of molecule #0 has 'brackets.opening' "curly", which is not an object"
    void rejectKey(const std::string& sgroup_name, const char* key, const Value& value, const char* reason)
    {
        throw MoleculeJsonLoader::Error("%s has '%s' %s, which %s", sgroup_name.c_str(), key, jsonText(value).c_str(), reason);
    }

    // A key of a data S-group, when present, holds what the contract says it holds
    void checkDataKey(const Value& holder, const char* key, const std::string& sgroup_name, bool (*holds)(const Value&), const char* reason)
    {
        if (holder.HasMember(key) && !holds(holder[key]))
            rejectKey(sgroup_name, key, holder[key], reason);
    }

    // "dataDisplayInformation.daspPosition": a field of a KET 2.1 object, as a message names it
    std::string objectField(const char* object_key, const char* field)
    {
        return std::string(object_key) + "." + field;
    }

    void checkObjectField(const Value& object, const char* object_key, const char* field, const std::string& sgroup_name, bool (*holds)(const Value&),
                          const char* reason)
    {
        if (object.HasMember(field) && !holds(object[field]))
            rejectKey(sgroup_name, objectField(object_key, field).c_str(), object[field], reason);
    }

    bool isString(const Value& value)
    {
        return value.IsString();
    }

    bool isBool(const Value& value)
    {
        return value.IsBool();
    }

    bool isObject(const Value& value)
    {
        return value.IsObject();
    }

    bool isSingleCharacter(const Value& value)
    {
        return value.IsString() && value.GetStringLength() == 1;
    }

    bool isOneOf(const Value& value, const char* first, const char* second)
    {
        return value.IsString() && (std::strcmp(value.GetString(), first) == 0 || std::strcmp(value.GetString(), second) == 0);
    }

    bool isDisplay(const Value& value)
    {
        return isOneOf(value, KetDisplayAttached, KetDisplayDetached);
    }

    bool isPlacement(const Value& value)
    {
        return isOneOf(value, KetPlacementAbsolute, KetPlacementRelative);
    }

    bool isDaspPosition(const Value& value)
    {
        return value.IsInt() && DataSGroup::isValidDaspPosition(value.GetInt());
    }

    // The coordinate of the value of a data S-group, kept to four decimals
    void checkDisplayCoordinate(const Value& value, const char* key, const std::string& sgroup_name)
    {
        if (!value.IsNumber())
            rejectKey(sgroup_name, key, value, "is not a number");
        if (!DataSGroup::keepsDisplayCoordinate(value.GetDouble()))
            rejectKey(sgroup_name, key, value, DataSGroup::NOT_KEPT_DISPLAY_COORDINATE);
    }

    // The contexts of a data S-group in the KET contract, in their exact case
    const char* const DATA_CONTEXTS[] = {"Fragment", "Multifragment", "Bond", "Atom", "Group"};

    // The keys of KET 2.0 for the field of a data S-group, each a string. KET does not take the limits of the molfile
    // format: an operator or a query type the molfile does not allow is kept as it is.
    void checkDataFieldKeysV2_0(const Value& s, const std::string& sgroup_name)
    {
        for (const char* key : {KetKeyFieldNameV2_0, KetKeyFieldTypeV2_0, KetKeyQueryTypeV2_0, KetKeyQueryOpV2_0})
            checkDataKey(s, key, sgroup_name, isString, NOT_A_STRING);
    }

    // The keys of KET 2.0 for the display of a data S-group, each of its JSON type; a character count or a coordinate
    // the molfile does not allow is kept as it is
    void checkDataDisplayKeysV2_0(const Value& s, const std::string& sgroup_name)
    {
        for (const char* key : {KetKeyPlacementV2_0, KetKeyDisplayV2_0, KetKeyDataDetachedV2_0})
            checkDataKey(s, key, sgroup_name, isBool, NOT_A_BOOLEAN);
        for (const char* key : {KetKeyXV2_0, KetKeyYV2_0})
            if (s.HasMember(key))
                checkDisplayCoordinate(s[key], key, sgroup_name);
        checkDataKey(s, KetKeyDisplayedCharsV2_0, sgroup_name, isNonNegativeInt, DataSGroup::INVALID_DISPLAYED_CHARS);
        checkDataKey(s, KetKeyTagV2_0, sgroup_name, isString, NOT_A_STRING);
        checkDataKey(s, KetKeyTagV2_0, sgroup_name, isSingleCharacter, NOT_A_SINGLE_CHARACTER);
    }

    // dataFieldDescription of KET 2.1: an object whose fields are strings; a value outside the enum names is kept
    // as it is (the ticket: KET keeps such a value), and a molfile refuses it when it is written
    void checkDataFieldDescription(const Value& s, const std::string& sgroup_name)
    {
        checkDataKey(s, KetKeyDataFieldDescription, sgroup_name, isObject, NOT_AN_OBJECT);
        const Value& object = s[KetKeyDataFieldDescription];
        for (const char* field : {KetKeyFieldName, KetKeyFieldValueType, KetKeyFieldUnits, KetKeyQueryType, KetKeyQueryOperator})
            checkObjectField(object, KetKeyDataFieldDescription, field, sgroup_name, isString, NOT_A_STRING);
    }

    // dataDisplayInformation of KET 2.1, the same way; the DASP position is one of its nine
    void checkDataDisplayInformation(const Value& s, const std::string& sgroup_name)
    {
        checkDataKey(s, KetKeyDataDisplayInformation, sgroup_name, isObject, NOT_AN_OBJECT);
        const Value& object = s[KetKeyDataDisplayInformation];
        checkObjectField(object, KetKeyDataDisplayInformation, KetKeyPosition, sgroup_name, isObject, NOT_AN_OBJECT);
        if (object.HasMember(KetKeyPosition))
        {
            const std::string position_key = objectField(KetKeyDataDisplayInformation, KetKeyPosition);
            for (const char* axis : {KetKeyX, KetKeyY})
                if (object[KetKeyPosition].HasMember(axis))
                    checkDisplayCoordinate(object[KetKeyPosition][axis], objectField(position_key.c_str(), axis).c_str(), sgroup_name);
        }
        checkObjectField(object, KetKeyDataDisplayInformation, KetKeyDisplay, sgroup_name, isDisplay, "is not a valid display");
        checkObjectField(object, KetKeyDataDisplayInformation, KetKeyPlacement, sgroup_name, isPlacement, "is not a valid placement");
        checkObjectField(object, KetKeyDataDisplayInformation, KetKeyDisplayUnits, sgroup_name, isBool, NOT_A_BOOLEAN);
        checkObjectField(object, KetKeyDataDisplayInformation, KetKeyDisplayedChars, sgroup_name, isNonNegativeInt, DataSGroup::INVALID_DISPLAYED_CHARS);
        checkObjectField(object, KetKeyDataDisplayInformation, KetKeyFieldTag, sgroup_name, isString, NOT_A_STRING);
        checkObjectField(object, KetKeyDataDisplayInformation, KetKeyFieldTag, sgroup_name, isSingleCharacter, NOT_A_SINGLE_CHARACTER);
        checkObjectField(object, KetKeyDataDisplayInformation, KetKeyDaspPosition, sgroup_name, isDaspPosition, DataSGroup::INVALID_DASP_POSITION);
    }

    // The keys of a data S-group: fieldData, context, and its field and its display each from the KET 2.1 object when
    // the document has one, else from the keys of KET 2.0 that object replaces. An object wins over those keys, which
    // are then neither read nor checked.
    void checkDataSGroupKeys(const Value& s, const std::string& sgroup_name)
    {
        for (const char* key : {KetKeyFieldData, KetKeyContext})
            checkDataKey(s, key, sgroup_name, isString, NOT_A_STRING);
        if (s.HasMember(KetKeyContext) && std::none_of(std::begin(DATA_CONTEXTS), std::end(DATA_CONTEXTS),
                                                       [&](const char* context) { return std::strcmp(context, s[KetKeyContext].GetString()) == 0; }))
            rejectKey(sgroup_name, KetKeyContext, s[KetKeyContext], "is not a valid context");
        if (s.HasMember(KetKeyDataFieldDescription))
            checkDataFieldDescription(s, sgroup_name);
        else
            checkDataFieldKeysV2_0(s, sgroup_name);
        if (s.HasMember(KetKeyDataDisplayInformation))
            checkDataDisplayInformation(s, sgroup_name);
        else
            checkDataDisplayKeysV2_0(s, sgroup_name);
    }

    // A text of the model from a KET value: blank for an empty one, as the model keeps a field that is not set
    void setText(Array<char>& field, const char* text)
    {
        if (text != nullptr && *text != 0)
            field.readString(text, true);
        else
            field.clear();
    }

    // The position of the value from the x and y of a position object, 0 for an absent one
    void readDisplayPosition(const Value& position, DataSGroup& dsg)
    {
        dsg.display_pos.set(
            Vec2f(position.HasMember(KetKeyX) ? position[KetKeyX].GetFloat() : 0.0f, position.HasMember(KetKeyY) ? position[KetKeyY].GetFloat() : 0.0f));
    }

    // Copies the key of KET 2.0, when the holder has it, into an object of KET 2.1 as the field that replaces it
    void copyKeyV2_0(const Value& holder, const char* key, Value& object, const char* field, Value::AllocatorType& allocator)
    {
        if (holder.HasMember(key))
            object.AddMember(rapidjson::StringRef(field), Value(holder[key], allocator), allocator);
    }

    // dataFieldDescription of KET 2.1 from the keys of KET 2.0 it replaces, each text as it is: the reader of 2.1 keeps
    // a value outside its enum names, and gives a name the text it names
    Value dataFieldDescriptionFromKeysV2_0(const Value& s, Value::AllocatorType& allocator)
    {
        Value object(rapidjson::kObjectType);
        copyKeyV2_0(s, KetKeyFieldNameV2_0, object, KetKeyFieldName, allocator);
        copyKeyV2_0(s, KetKeyFieldTypeV2_0, object, KetKeyFieldUnits, allocator);
        copyKeyV2_0(s, KetKeyQueryTypeV2_0, object, KetKeyQueryType, allocator);
        copyKeyV2_0(s, KetKeyQueryOpV2_0, object, KetKeyQueryOperator, allocator);
        return object;
    }

    // dataDisplayInformation of KET 2.1 from the keys of KET 2.0 it replaces, as ket_keys.h pairs them: x and y the
    // position, placement true ABSOLUTE and false RELATIVE, display true ATTACHED and false DETACHED, without display
    // dataDetached false ATTACHED and true DETACHED; an empty object when none of them is there
    Value dataDisplayInformationFromKeysV2_0(const Value& s, Value::AllocatorType& allocator)
    {
        Value object(rapidjson::kObjectType);
        if (s.HasMember(KetKeyXV2_0) || s.HasMember(KetKeyYV2_0))
        {
            Value position(rapidjson::kObjectType);
            copyKeyV2_0(s, KetKeyXV2_0, position, KetKeyX, allocator);
            copyKeyV2_0(s, KetKeyYV2_0, position, KetKeyY, allocator);
            object.AddMember(rapidjson::StringRef(KetKeyPosition), position, allocator);
        }
        if (s.HasMember(KetKeyPlacementV2_0))
            object.AddMember(rapidjson::StringRef(KetKeyPlacement),
                             rapidjson::StringRef(s[KetKeyPlacementV2_0].GetBool() ? KetPlacementAbsolute : KetPlacementRelative), allocator);
        if (s.HasMember(KetKeyDisplayV2_0))
            object.AddMember(rapidjson::StringRef(KetKeyDisplay),
                             rapidjson::StringRef(s[KetKeyDisplayV2_0].GetBool() ? KetDisplayAttached : KetDisplayDetached), allocator);
        else if (s.HasMember(KetKeyDataDetachedV2_0))
            object.AddMember(rapidjson::StringRef(KetKeyDisplay),
                             rapidjson::StringRef(s[KetKeyDataDetachedV2_0].GetBool() ? KetDisplayDetached : KetDisplayAttached), allocator);
        copyKeyV2_0(s, KetKeyDisplayedCharsV2_0, object, KetKeyDisplayedChars, allocator);
        copyKeyV2_0(s, KetKeyTagV2_0, object, KetKeyFieldTag, allocator);
        return object;
    }

    // The text the model keeps for a name of KET: a value outside the names as it is
    static const char* modelText(const char* (*textOfName)(const char*), const char* name)
    {
        const char* text = textOfName(name);
        return text != nullptr ? text : name;
    }

    // The field of a data S-group from dataFieldDescription of KET 2.1: an enum name by the text the model keeps for
    // it, a value outside the names as it is; an absent field is its default, the blank of the model
    void readDataFieldDescription(const Value& object, DataSGroup& dsg)
    {
        if (object.HasMember(KetKeyFieldName))
            dsg.name.readString(object[KetKeyFieldName].GetString(), true);
        if (object.HasMember(KetKeyFieldValueType))
            setText(dsg.type, modelText(DataSGroup::fieldTypeText, object[KetKeyFieldValueType].GetString()));
        if (object.HasMember(KetKeyFieldUnits))
            dsg.description.readString(object[KetKeyFieldUnits].GetString(), true);
        if (object.HasMember(KetKeyQueryType))
            setText(dsg.querycode, modelText(DataSGroup::queryTypeText, object[KetKeyQueryType].GetString()));
        if (object.HasMember(KetKeyQueryOperator))
            dsg.queryoper.readString(modelText(DataSGroup::queryOperatorText, object[KetKeyQueryOperator].GetString()), true);
    }

    // The display of a data S-group from dataDisplayInformation of KET 2.1: the object gives the value display
    // information, an absent field is its default. A relative position is left as the offset from the centre of the
    // atoms: the ancestor it may count from is not set yet.
    void readDataDisplayInformation(const Value& object, DataSGroup& dsg)
    {
        dsg.setDisplayInformationDefaults();
        if (object.HasMember(KetKeyPosition))
            readDisplayPosition(object[KetKeyPosition], dsg);
        if (object.HasMember(KetKeyDisplay))
            dsg.detached = std::strcmp(object[KetKeyDisplay].GetString(), KetDisplayAttached) != 0;
        if (object.HasMember(KetKeyPlacement))
            dsg.relative = std::strcmp(object[KetKeyPlacement].GetString(), KetPlacementRelative) == 0;
        if (object.HasMember(KetKeyDisplayUnits))
            dsg.display_units = object[KetKeyDisplayUnits].GetBool();
        if (object.HasMember(KetKeyDisplayedChars))
            dsg.num_chars = object[KetKeyDisplayedChars].GetInt();
        if (object.HasMember(KetKeyFieldTag))
            dsg.tag = object[KetKeyFieldTag].GetString()[0];
        if (object.HasMember(KetKeyDaspPosition))
            dsg.dasp_pos = object[KetKeyDaspPosition].GetInt();
    }

    bool isBracketType(const Value& value)
    {
        return value.IsString() && ketBracketStyle(value.GetString()) >= 0;
    }

    void checkBracket(const Value& brackets, const char* key, const std::string& sgroup_name)
    {
        checkObjectField(brackets, KetKeyBrackets, key, sgroup_name, isObject, NOT_AN_OBJECT);
        if (!brackets.HasMember(key))
            return;
        const std::string bracket_key = objectField(KetKeyBrackets, key);
        checkObjectField(brackets[key], bracket_key.c_str(), KetKeyType, sgroup_name, isString, NOT_A_STRING);
        checkObjectField(brackets[key], bracket_key.c_str(), KetKeyType, sgroup_name, isBracketType, "is not a bracket type");
    }

    int checkedBracketStyle(const Value& brackets, const char* key, const std::string& sgroup_name)
    {
        checkBracket(brackets, key, sgroup_name);
        if (!brackets.HasMember(key) || !brackets[key].HasMember(KetKeyType))
            return SGroup::BRACKET_STYLE_SQUARE;
        return ketBracketStyle(brackets[key][KetKeyType].GetString());
    }

    // An S-group holds one bracket style, so brackets of different types read as square; bracket positions are not read
    int readBracketStyle(const Value& brackets, const std::string& sgroup_name)
    {
        if (!brackets.IsObject())
            rejectKey(sgroup_name, KetKeyBrackets, brackets, NOT_AN_OBJECT);
        const int opening = checkedBracketStyle(brackets, KetKeyOpening, sgroup_name);
        const int closing = checkedBracketStyle(brackets, KetKeyClosing, sgroup_name);
        checkBracket(brackets, KetKeyBranch, sgroup_name);
        return opening == closing ? opening : SGroup::BRACKET_STYLE_SQUARE;
    }

    KetSGroupEntry readSGroupEntry(const Value& s, std::string name, BaseMolecule& mol)
    {
        using Error = MoleculeJsonLoader::Error;
        KetSGroupEntry entry;
        entry.name = std::move(name);
        if (!s.IsObject() || !s.HasMember(KetKeyType) || !s[KetKeyType].IsString())
            throw Error("%s has no '%s' string", entry.name.c_str(), KetKeyType);
        const char* type_name = s[KetKeyType].GetString();
        entry.query_component = std::strcmp(type_name, KetSGroupQueryComponent) == 0;
        if (!entry.query_component)
        {
            entry.sg_type = exactSGroupType(type_name);
            if (entry.sg_type < 0)
                throw Error("%s has type '%s', which is not a KET S-group type", entry.name.c_str(), type_name);
        }

        if (!s.HasMember(KetKeyAtoms) || !s[KetKeyAtoms].IsArray())
            throw Error("%s has no '%s' array", entry.name.c_str(), KetKeyAtoms);
        const Value& atoms = s[KetKeyAtoms];
        for (SizeType i = 0; i < atoms.Size(); ++i)
        {
            if (!atoms[i].IsInt() || !mol.hasVertex(atoms[i].GetInt()))
                throw Error("%s refers to atom %s, which the molecule does not have", entry.name.c_str(), jsonText(atoms[i]).c_str());
            if (!entry.atoms.insert(atoms[i].GetInt()).second)
                throw Error("%s refers to atom %d twice", entry.name.c_str(), atoms[i].GetInt());
        }
        if (entry.atoms.empty() && !entry.query_component && entry.sg_type != SGroup::SG_TYPE_DAT)
            throw Error("%s has an empty '%s' array, which only a data S-group may have", entry.name.c_str(), KetKeyAtoms);

        if (s.HasMember(KetKeyBonds))
        {
            const Value& bonds = s[KetKeyBonds];
            if (!bonds.IsArray())
                throw Error("%s has '%s' that is not an array", entry.name.c_str(), KetKeyBonds);
            for (SizeType i = 0; i < bonds.Size(); ++i)
            {
                if (!bonds[i].IsInt() || !isBondOf(mol, bonds[i].GetInt()))
                    throw Error("%s refers to bond %s, which the molecule does not have", entry.name.c_str(), jsonText(bonds[i]).c_str());
            }
        }

        if (entry.sg_type == SGroup::SG_TYPE_MUL)
        {
            if (!s.HasMember(KetKeyMultiplier))
                throw Error("%s has no '%s' integer", entry.name.c_str(), KetKeyMultiplier);
            const Value& multiplier = s[KetKeyMultiplier];
            if (!multiplier.IsInt() || multiplier.GetInt() < MIN_MULTIPLIER || multiplier.GetInt() > MAX_MULTIPLIER)
                throw Error("%s has '%s' %s, which is not an integer from %d to %d", entry.name.c_str(), KetKeyMultiplier, jsonText(multiplier).c_str(),
                            MIN_MULTIPLIER, MAX_MULTIPLIER);
        }

        for (const char* key : {KetKeyId, KetKeyParentId})
        {
            if (!s.HasMember(key))
                continue;
            if (entry.query_component)
                throw Error("%s is a query component, which takes no '%s'", entry.name.c_str(), key);
            if (!isNonNegativeInt(s[key]))
                throw Error("%s has '%s' %s, which is not a non-negative integer", entry.name.c_str(), key, jsonText(s[key]).c_str());
        }

        if (s.HasMember(KetKeyComponentOrder))
        {
            const Value& order = s[KetKeyComponentOrder];
            if (entry.sg_type != SGroup::SG_TYPE_COM)
                throw Error("%s has '%s', which only a component takes", entry.name.c_str(), KetKeyComponentOrder);
            if (!order.IsInt() || order.GetInt() < 1)
                throw Error("%s has '%s' %s, which is not a positive integer", entry.name.c_str(), KetKeyComponentOrder, jsonText(order).c_str());
        }

        for (const char* key : {KetKeyConnectivity, KetKeySubtype})
        {
            if (s.HasMember(key) && !s[key].IsString())
                throw Error("%s has '%s' %s, which is not a string", entry.name.c_str(), key, jsonText(s[key]).c_str());
        }
        // Only where the type takes the key: elsewhere it is outside the contract and dropped, as any such key
        if (SGroup::typeHasConnectivity(entry.sg_type) && s.HasMember(KetKeyConnectivity) && exactConnectivity(s[KetKeyConnectivity].GetString()) < 0)
            throw Error("%s has '%s' %s, which is not a repeat pattern", entry.name.c_str(), KetKeyConnectivity, jsonText(s[KetKeyConnectivity]).c_str());
        if (entry.sg_type == SGroup::SG_TYPE_COP && s.HasMember(KetKeySubtype) && exactSubtype(s[KetKeySubtype].GetString()) < 0)
            throw Error("%s has '%s' %s, which is not a copolymer subtype", entry.name.c_str(), KetKeySubtype, jsonText(s[KetKeySubtype]).c_str());
        if (entry.sg_type == SGroup::SG_TYPE_DAT)
            checkDataSGroupKeys(s, entry.name);
        if (!entry.query_component && ketTypeHasBrackets(entry.sg_type) && s.HasMember(KetKeyBrackets))
            entry.brk_style = readBracketStyle(s[KetKeyBrackets], entry.name);
        return entry;
    }

    // Every item checked before the first group is created; explicit parents resolved, cycles refused
    std::vector<KetSGroupEntry> readSGroupEntries(const Value& sgroups, int node_idx, BaseMolecule& mol)
    {
        using Error = MoleculeJsonLoader::Error;
        if (!sgroups.IsArray())
            throw Error("'%s' of molecule #%d is not an array", KetKeySGroups, node_idx);

        std::vector<KetSGroupEntry> entries;
        std::unordered_map<int, SizeType> position_by_id;
        for (SizeType i = 0; i < sgroups.Size(); ++i)
        {
            entries.push_back(readSGroupEntry(sgroups[i], sgroupName(node_idx, i, sgroups[i]), mol));
            if (!sgroups[i].HasMember(KetKeyId))
                continue;
            const auto inserted = position_by_id.emplace(sgroups[i][KetKeyId].GetInt(), i);
            if (!inserted.second)
                throw Error("%s has '%s' %d, which S-group #%u has too", entries[i].name.c_str(), KetKeyId, inserted.first->first, inserted.first->second);
        }

        for (SizeType i = 0; i < sgroups.Size(); ++i)
        {
            if (!sgroups[i].HasMember(KetKeyParentId))
                continue;
            const int parent_id = sgroups[i][KetKeyParentId].GetInt();
            const auto parent = position_by_id.find(parent_id);
            if (parent == position_by_id.end())
                throw Error("%s has '%s' %d, which is the id of no S-group of the molecule", entries[i].name.c_str(), KetKeyParentId, parent_id);
            entries[i].parent = static_cast<int>(parent->second);
        }

        for (SizeType i = 0; i < entries.size(); ++i)
        {
            int ancestor = entries[i].parent;
            for (std::size_t steps = 0; ancestor != NO_SGROUP; ancestor = entries[ancestor].parent)
            {
                if (ancestor == static_cast<int>(i))
                    throw Error("%s is its own ancestor through '%s'", entries[i].name.c_str(), KetKeyParentId);
                // the chain runs into a cycle that does not pass through this group; a member of it reports the cycle
                if (++steps > entries.size())
                    break;
            }
        }
        return entries;
    }

    // A document that names no parent: the parent of a group is the smallest group whose atoms strictly contain its atoms,
    // the first in the array of two equal ones. A group without atoms has no parent this way, a data S-group is nobody's
    // parent, and a query component is not an S-group.
    void deriveParentsFromAtoms(std::vector<KetSGroupEntry>& entries)
    {
        std::unordered_map<int, std::vector<int>> containers_of_atom;
        for (int i = 0; i < static_cast<int>(entries.size()); ++i)
        {
            if (entries[i].query_component || entries[i].sg_type == SGroup::SG_TYPE_DAT)
                continue;
            for (int atom : entries[i].atoms)
                containers_of_atom[atom].push_back(i);
        }

        for (int i = 0; i < static_cast<int>(entries.size()); ++i)
        {
            KetSGroupEntry& child = entries[i];
            if (child.query_component || child.atoms.empty())
                continue;
            int smallest = NO_SGROUP;
            for (int candidate : containers_of_atom[*child.atoms.begin()])
            {
                const std::unordered_set<int>& atoms = entries[candidate].atoms;
                if (atoms.size() <= child.atoms.size())
                    continue;
                if (smallest != NO_SGROUP && atoms.size() >= entries[smallest].atoms.size())
                    continue;
                if (std::all_of(child.atoms.begin(), child.atoms.end(), [&atoms](int atom) { return atoms.count(atom) > 0; }))
                    smallest = candidate;
            }
            child.parent = smallest;
        }
    }
}

void MoleculeJsonLoader::parseSGroups(const rapidjson::Value& sgroups, BaseMolecule& mol, int node_idx)
{
    std::vector<KetSGroupEntry> entries = readSGroupEntries(sgroups, node_idx, mol);
    if (_derive_sgroup_parents)
        deriveParentsFromAtoms(entries);

    // holds the objects of KET 2.1 that the keys of KET 2.0 of the data S-groups spell, for the whole array
    Value::AllocatorType allocator;
    for (SizeType i = 0; i < sgroups.Size(); i++)
    {
        const Value& s = sgroups[i];
        const Value& atoms = s[KetKeyAtoms];
        KetSGroupEntry& entry = entries[i];
        if (entry.query_component)
        {
            if (_pqmol)
            {
                _pqmol->components.expandFill(_pqmol->components.size() + atoms.Size(), 0);
                _components_count++;
                for (rapidjson::SizeType j = 0; j < atoms.Size(); ++j)
                {
                    int atom_idx = atoms[j].GetInt();
                    _pqmol->components[atom_idx] = _components_count;
                }
            }
            else
                throw Error("queryProperties is allowed only for queries");
            continue;
        }
        const int sg_type = entry.sg_type;
        int grp_idx = mol.sgroups.addSGroup(sg_type);
        entry.created = grp_idx;
        SGroup& sgroup = mol.sgroups.getSGroup(grp_idx);
        // add atoms
        for (rapidjson::SizeType j = 0; j < atoms.Size(); ++j)
        {
            int atom_idx = atoms[j].GetInt();
            sgroup.atoms.push(atom_idx);
            if (sg_type == SGroup::SG_TYPE_MUL)
            {
                MultipleGroup& mg = (MultipleGroup&)sgroup;
                if (mg.multiplier != 0)
                    mg.parent_atoms.push(atom_idx);
            }
        }

        // add brackets
        Vec2f* p = sgroup.brackets.push();
        p[0].set(0, 0);
        p[1].set(0, 0);
        p = sgroup.brackets.push();
        p[0].set(0, 0);
        p[1].set(0, 0);

        if (SGroup::typeHasConnectivity(sg_type) && s.HasMember(KetKeyConnectivity))
            sgroup.connectivity = SGroup::getConnectivity(s[KetKeyConnectivity].GetString());
        sgroup.brk_style = entry.brk_style;

        // add specific parameters
        switch (sg_type)
        {
        case SGroup::SG_TYPE_MUL: {
            MultipleGroup& mg = (MultipleGroup&)sgroup;
            mg.multiplier = s[KetKeyMultiplier].GetInt();
        }
        break;
        case SGroup::SG_TYPE_SRU:
            if (s.HasMember("subscript"))
            {
                sgroup.label.readString(s["subscript"].GetString(), true);
            }
            break;
        case SGroup::SG_TYPE_SUP: {
            Superatom& sg = (Superatom&)sgroup;
            if (s.HasMember("name"))
                sgroup.label.readString(s["name"].GetString(), true);
            if (s.HasMember("expanded"))
                sg.contracted = s["expanded"].GetBool() ? DisplayOption::Expanded : DisplayOption::Contracted;
            if (s.HasMember("class"))
                sg.sa_class.readString(s["class"].GetString(), true);
            if (s.HasMember("attachmentPoints"))
            {
                const Value& attachmentPoints = s["attachmentPoints"];
                assert(attachmentPoints.IsArray());
                int attachmentAtom{-1};
                int leavingAtom{-1};
                std::string attachmentId{""};

                for (SizeType j = 0; j < attachmentPoints.Size(); ++j)
                {
                    if (!attachmentPoints[j].HasMember("attachmentAtom"))
                        throw Error("Attachment atom in a superatom is mandatory. Check input ket-file");
                    attachmentAtom = attachmentPoints[j]["attachmentAtom"].GetInt();
                    if (attachmentPoints[j].HasMember("leavingAtom"))
                    {
                        leavingAtom = attachmentPoints[j]["leavingAtom"].GetInt();
                    }
                    if (attachmentPoints[j].HasMember("attachmentId"))
                    {
                        attachmentId = attachmentPoints[j]["attachmentId"].GetString();
                    }
                    int ap_idx = sg.attachment_points.add();
                    Superatom::_AttachmentPoint& ap = sg.attachment_points.at(ap_idx);
                    ap.aidx = attachmentAtom;
                    ap.lvidx = leavingAtom;
                    ap.apid.readString(attachmentId.c_str(), true);
                }
            }
        }
        break;
        case SGroup::SG_TYPE_DAT: {
            DataSGroup& dsg = (DataSGroup&)sgroup;
            if (s.HasMember(KetKeyFieldData))
                dsg.data.readString(s[KetKeyFieldData].GetString(), true);
            if (s.HasMember(KetKeyContext))
                dsg.context.readString(s[KetKeyContext].GetString(), true);
            // the keys of KET 2.0 are read as the objects of KET 2.1 they spell; an object in the document wins over them
            if (s.HasMember(KetKeyDataFieldDescription))
                readDataFieldDescription(s[KetKeyDataFieldDescription], dsg);
            else
                readDataFieldDescription(dataFieldDescriptionFromKeysV2_0(s, allocator), dsg);
            if (s.HasMember(KetKeyDataDisplayInformation))
                readDataDisplayInformation(s[KetKeyDataDisplayInformation], dsg);
            else if (const Value display = dataDisplayInformationFromKeysV2_0(s, allocator); !display.ObjectEmpty())
                readDataDisplayInformation(display, dsg);
            else
                dsg.setDisplayDefaults();
        }
        break;
        case SGroup::SG_TYPE_COP:
            if (s.HasMember(KetKeySubtype))
                sgroup.sgroup_subtype = SGroup::getSubtype(s[KetKeySubtype].GetString());
            break;
        case SGroup::SG_TYPE_COM:
            if (s.HasMember(KetKeyComponentOrder))
                sgroup.component_order = s[KetKeyComponentOrder].GetInt();
            break;
        default:
            break;
        }

        if (sg_type != SGroup::SG_TYPE_DAT)
            handleSGroup(sgroup, entry.atoms, mol);

        if (s.HasMember(KetKeyBonds) && sg_type == SGroup::SG_TYPE_DAT)
        {
            const Value& bonds = s[KetKeyBonds];
            for (rapidjson::SizeType j = 0; j < bonds.Size(); ++j)
            {
                sgroup.getBonds().push(bonds[j].GetInt());
            }
        }
    }

    // After the groups exist: the repeats of a multiple group are created without parents
    for (const KetSGroupEntry& entry : entries)
    {
        if (entry.parent != NO_SGROUP)
            mol.sgroups.getSGroup(entry.created).parent_idx = entries[entry.parent].created;
    }

    // Once the parents are set: data without atoms of its own counts a relative position from those of an ancestor
    for (const KetSGroupEntry& entry : entries)
    {
        if (entry.query_component || entry.sg_type != SGroup::SG_TYPE_DAT)
            continue;
        DataSGroup& dsg = static_cast<DataSGroup&>(mol.sgroups.getSGroup(entry.created));
        if (dsg.relative)
            dsg.display_pos.set(dsg.display_pos.value() + mol.getDataSGroupFirstAtomToCentre(entry.created));
    }

    addRepeatsToEnclosingGroups(mol);
}

// Ids of the KET contract are numbers inside strings. Neither obvious route reports
// a malformed one: atoi() reads "abc" as 0, and the stoi() inside extract_id()
// throws a std::exception rather than an Indigo one. from_chars does the range
// check itself, so there is no accumulator here to overflow.
// Returns -1 for anything that is not a plain non-negative decimal in int range.
static int parseNumericId(const char* text)
{
    if (text == nullptr || *text == '\0')
        return -1;

    const char* const end = text + std::strlen(text);
    int value = 0;
    const auto result = std::from_chars(text, end, value);

    // errc{} rules out overflow and a non-digit start; `ptr == end` rules out
    // trailing rubbish ("12abc"); from_chars would take a leading '-', ids do not.
    if (result.ec != std::errc{} || result.ptr != end || value < 0)
        return -1;

    return value;
}

HapticBond::Endpoint MoleculeJsonLoader::resolveHapticEndpoint(const rapidjson::Value& endpoint, const PtrArray<Array<int>>& mol_mappings,
                                                               const std::vector<std::map<std::string, int>>& ag_mappings) const
{
    if (!endpoint.HasMember(KetKeyMoleculeId) || !endpoint[KetKeyMoleculeId].IsString())
        throw Error("Haptic connection endpoint requires a string '%s'", KetKeyMoleculeId);

    // The reference is the name of a node, which carries no position: the producer
    // names its nodes as it likes and lists them in any order.
    const char* mol_ref = endpoint[KetKeyMoleculeId].GetString();
    const auto named = _mol_ref_to_index.find(mol_ref);
    if (named == _mol_ref_to_index.end() || named->second >= mol_mappings.size())
        throw Error("Haptic connection refers to an unknown molecule '%s'", mol_ref);
    const int mol_id = named->second;

    if (endpoint.HasMember(KetKeyAttachmentGroupId))
    {
        if (!endpoint[KetKeyAttachmentGroupId].IsString())
            throw Error("'%s' of a haptic connection must be a string", KetKeyAttachmentGroupId);

        const std::string ag_id = endpoint[KetKeyAttachmentGroupId].GetString();
        const auto& ag_mapping = ag_mappings[mol_id];
        const auto it = ag_mapping.find(ag_id);
        if (it == ag_mapping.end())
            throw Error("Haptic connection refers to an unknown attachment group '%s'", ag_id.c_str());
        return HapticBond::Endpoint::group(it->second);
    }

    if (endpoint.HasMember(KetKeyAtomId))
    {
        if (!endpoint[KetKeyAtomId].IsString())
            throw Error("'%s' of a haptic connection must be a string", KetKeyAtomId);

        const Array<int>& atoms = mol_mappings[mol_id];
        const char* atom_ref = endpoint[KetKeyAtomId].GetString();
        const int atom_id = parseNumericId(atom_ref);
        if (atom_id < 0 || atom_id >= atoms.size())
            throw Error("Haptic connection refers to a non-existent atom '%s' of '%s'", atom_ref, mol_ref);
        return HapticBond::Endpoint::atom(atoms[atom_id]);
    }

    throw Error("Haptic connection endpoint requires '%s' or '%s'", KetKeyAtomId, KetKeyAttachmentGroupId);
}

void MoleculeJsonLoader::loadHapticConnection(const rapidjson::Value& connection, BaseMolecule& mol, const PtrArray<Array<int>>& mol_mappings,
                                              const std::vector<std::map<std::string, int>>& ag_mappings)
{
    if (!connection.HasMember(KetKeyEndpoint1) || !connection.HasMember(KetKeyEndpoint2))
        throw Error("Haptic connection requires '%s' and '%s'", KetKeyEndpoint1, KetKeyEndpoint2);

    // The pairs the endpoints may not form - two groups, an atom with itself, an
    // atom with its own group - are rejected by addHapticBond for every producer.
    mol.addHapticBond(resolveHapticEndpoint(connection[KetKeyEndpoint1], mol_mappings, ag_mappings),
                      resolveHapticEndpoint(connection[KetKeyEndpoint2], mol_mappings, ag_mappings), _BOND_HAPTIC);
}

// An optional integer key of an attachment group object; an absent key reads as 0.
static int parseOptionalGroupInt(const rapidjson::Value& group, const char* key, const char* id)
{
    if (!group.HasMember(key))
        return 0;

    const rapidjson::Value& value = group[key];
    if (value.IsInt())
        return value.GetInt();

    if (value.IsInt64() || value.IsUint64())
        throw MoleculeJsonLoader::Error("Attachment group '%s' has '%s' outside the range of an integer", id, key);
    throw MoleculeJsonLoader::Error("Attachment group '%s' has a non-integer '%s'", id, key);
}

std::map<std::string, int> MoleculeJsonLoader::parseAttachmentGroups(const rapidjson::Value& groups, BaseMolecule& mol, const Array<int>& atom_mapping)
{
    std::map<std::string, int> ids;

    if (!groups.IsArray())
        throw Error("'%s' must be an array", KetKeyAttachmentGroups);

    for (rapidjson::SizeType i = 0; i < groups.Size(); ++i)
    {
        const auto& group = groups[i];
        if (!group.IsObject() || !group.HasMember(KetKeyId) || !group.HasMember(KetKeyAtoms))
            throw Error("Attachment group requires '%s' and '%s'", KetKeyId, KetKeyAtoms);

        if (!group[KetKeyId].IsString())
            throw Error("'%s' of an attachment group must be a string", KetKeyId);

        const char* id = group[KetKeyId].GetString();
        if (ids.count(id) != 0)
            throw Error("Duplicate attachment group id '%s'", id);

        const auto& atoms = group[KetKeyAtoms];
        if (!atoms.IsArray() || atoms.Size() == 0)
            throw Error("Attachment group '%s' has no atoms", id);

        std::vector<int> members;
        members.reserve(atoms.Size());
        for (rapidjson::SizeType j = 0; j < atoms.Size(); ++j)
        {
            if (!atoms[j].IsInt())
                throw Error("Attachment group '%s' has a non-integer atom index", id);

            const int atom_idx = atoms[j].GetInt();
            if (atom_idx < 0 || atom_idx >= atom_mapping.size() || atom_mapping[atom_idx] < 0)
                throw Error("Attachment group '%s' refers to a non-existent atom %d", id, atom_idx);
            members.push_back(atom_mapping[atom_idx]);
        }

        const int charge = parseOptionalGroupInt(group, KetKeyCharge, id);
        const int radical = parseOptionalGroupInt(group, KetKeyRadical, id);
        if (!AttachmentGroup::isValidRadical(radical))
            throw Error("Attachment group '%s' has '%s' %d, which is none of %s", id, KetKeyRadical, radical, AttachmentGroup::VALID_RADICALS);

        const int group_idx = mol.attachment_groups.addGroup();
        AttachmentGroup& created = mol.attachment_groups.group(group_idx);
        created.setAtoms(members);
        created.setCharge(charge);
        created.setRadical(radical);
        ids.emplace(id, group_idx);
    }

    return ids;
}

void MoleculeJsonLoader::parseProperties(const rapidjson::Value& props, BaseMolecule& mol)
{
    auto& properties = mol.properties().insert(0);
    for (SizeType i = 0; i < props.Size(); i++)
    {
        const Value& prop = props[i];
        if (prop.HasMember("key") && prop.HasMember("value"))
            properties.insert(prop["key"].GetString(), prop["value"].GetString());
    }
}

void MoleculeJsonLoader::fillXBondsAndBrackets(Superatom& sa, BaseMolecule& mol)
{
    std::unordered_set<int> atoms;
    std::vector<Vec2f> brackets;
    for (auto val : sa.atoms)
        atoms.insert(val);

    // fill crossing bonds

    for (auto src_atom : sa.atoms)
    {
        const auto& vx = mol.getVertex(src_atom);
        const auto& src_pos = mol.getAtomXyz(src_atom);
        for (int i = vx.neiBegin(); i != vx.neiEnd(); i = vx.neiNext(i))
        {
            auto target_atom = vx.neiVertex(i);
            if (atoms.find(target_atom) == atoms.end())
            {
                const auto& target_pos = mol.getAtomXyz(target_atom);
                sa.xbonds.push(vx.neiEdge(i));
                brackets.emplace_back((target_pos.x - src_pos.x) / 2, (target_pos.y - src_pos.y) / 2);
            }
        }
    }

    // fill brackets

    for (size_t i = 0; i < brackets.size(); i += 2)
    {
        Vec2f* brk_pos = sa.brackets.push();
        brk_pos[0].copy(brackets[i]);
        if (i + 1 == brackets.size())
            brk_pos[1].set(0, 0);
        else
            brk_pos[1].copy(brackets[i + 1]);
    }
}

static void parseIdtAlias(const rapidjson::Value& parent, std::string& idt_alias_base, bool& idt_has_modifications, std::string& idt_five_prime_end,
                          std::string& idt_internal, std::string& idt_three_prime_end)
{
    auto& idt_alias_node = parent["idtAliases"];
    if (idt_alias_node.HasMember("base"))
        idt_alias_base = idt_alias_node["base"].GetString();
    if (idt_alias_node.HasMember("modifications"))
    {
        idt_has_modifications = true;
        auto& idt_modifications_node = idt_alias_node["modifications"];
        if (idt_modifications_node.HasMember("endpoint5"))
            idt_five_prime_end = idt_modifications_node["endpoint5"].GetString();
        if (idt_modifications_node.HasMember("internal"))
            idt_internal = idt_modifications_node["internal"].GetString();
        if (idt_modifications_node.HasMember("endpoint3"))
            idt_three_prime_end = idt_modifications_node["endpoint3"].GetString();
    }
}

static IdtAlias parseIdtAlias(const rapidjson::Value& parent)
{
    std::string template_class, idt_alias_base, idt_five_prime_end, idt_internal, idt_three_prime_end;
    bool idt_has_modifications = false;
    parseIdtAlias(parent, idt_alias_base, idt_has_modifications, idt_five_prime_end, idt_internal, idt_three_prime_end);
    if (idt_has_modifications)
        return IdtAlias(idt_alias_base, idt_five_prime_end, idt_internal, idt_three_prime_end);
    else
        return IdtAlias(idt_alias_base);
}

void MoleculeJsonLoader::addToLibMonomerGroupTemplate(MonomerTemplateLibrary& library, const rapidjson::Value& monomer_group_template)
{
    MonomerGroupTemplate* parsed_mgt = nullptr;
    KetDocumentJsonLoader::parseMonomerGroupTemplate(
        monomer_group_template,
        [&library, &parsed_mgt](const std::string& id, const std::string& name, const std::string& monomer_class, IdtAlias idt_alias,
                                const std::vector<std::string>& template_refs) -> MonomerGroupTemplate& {
            library.addMonomerGroupTemplate(MonomerGroupTemplate(id, name, monomer_class, idt_alias));
            auto& mgt = library.getMonomerGroupTemplateById(id);
            for (const auto& template_ref : template_refs)
                mgt.addTemplate(library, template_ref);
            parsed_mgt = &mgt;
            return mgt;
        },
        [this](const std::string& template_ref_or_id) {
            const auto it = _template_ref_to_id.find(template_ref_or_id);
            if (it != _template_ref_to_id.end())
                return it->second;
            if (template_ref_or_id.rfind(MonomerTemplate::ref_prefix, 0) == 0)
                return template_ref_or_id.substr(MonomerTemplate::ref_prefix.size());
            return template_ref_or_id;
        });

    if (parsed_mgt != nullptr && monomer_group_template.HasMember("id"))
    {
        const std::string id = monomer_group_template["id"].GetString();
        for (const auto& [template_ref, ref_id] : _template_ref_to_id)
        {
            if (ref_id == id && template_ref.rfind(MonomerGroupTemplate::ref_prefix, 0) == 0)
            {
                parsed_mgt->setRef(template_ref);
                break;
            }
        }
    }
}

void MoleculeJsonLoader::loadMonomerLibrary(MonomerTemplateLibrary& library)
{
    if (!_parsed)
        throw Error("Invalid JSON input");

    // Add monomer teplates
    for (SizeType i = 0; i < _templates.Size(); i++)
    {
        auto& mt = _templates[i];
        if (mt.HasMember("type") && mt["type"].GetString() == std::string("monomerTemplate"))
        {
            MonomerTemplate* parsed_mt = nullptr;
            KetDocumentJsonLoader::parseMonomerTemplate(
                mt, [&library, &parsed_mt](const std::string& id, const std::string& monomer_class, IdtAlias idt_alias, bool unresolved) -> MonomerTemplate& {
                    auto& monomer_template = library.addMonomerTemplate(id, monomer_class, idt_alias, unresolved);
                    parsed_mt = &monomer_template;
                    return monomer_template;
                });

            if (parsed_mt != nullptr && mt.HasMember("id"))
            {
                const std::string id = mt["id"].GetString();
                for (const auto& [template_ref, ref_id] : _template_ref_to_id)
                {
                    if (ref_id == id && template_ref.rfind(MonomerTemplate::ref_prefix, 0) == 0)
                    {
                        parsed_mt->setRef(template_ref);
                        break;
                    }
                }
            }
        }
    }

    // Monomer group templates add after adding all monomers
    for (SizeType i = 0; i < _templates.Size(); i++)
    {
        auto& mt = _templates[i];
        // int tp = mt.GetType();
        // Parse library
        if (mt.HasMember("type") && mt["type"].GetString() == std::string("monomerGroupTemplate"))
            addToLibMonomerGroupTemplate(library, mt);
    }
}

std::string MoleculeJsonLoader::monomerTemplateClass(const rapidjson::Value& monomer_template)
{
    std::string result;
    if (monomer_template.HasMember("class"))
        result = monomer_template["class"].GetString();
    else if (monomer_template.HasMember("classHELM"))
    {
        result = monomer_template["classHELM"].GetString();
        if (result == kMonomerClassPEPTIDE)
            result = kMonomerClassAA;
    }
    else
        result = kMonomerClassCHEM;
    return result;
}

int MoleculeJsonLoader::parseMonomerTemplate(const rapidjson::Value& monomer_template, BaseMolecule& mol, StereocentersOptions stereochemistry_options)
{
    auto tg_idx = mol.tgroups.addTGroup();
    TGroup& tg = mol.tgroups.getTGroup(tg_idx);
    tg.tgroup_id = tg_idx + 1;
    tg.ambiguous = false;
    Value one_tgroup(kArrayType);
    Document data;
    rapidjson::Value monomer_template_cp;
    monomer_template_cp.CopyFrom(monomer_template, data.GetAllocator());
    one_tgroup.PushBack(monomer_template_cp, data.GetAllocator());
    MoleculeJsonLoader loader(one_tgroup);
    // Static entry point, so only the stereo options are in scope. Monomer
    // templates are C/N/O/P fragments, where both valence tables agree.
    loader.stereochemistry_options = stereochemistry_options;
    loader.ignore_noncritical_query_features = true;
    tg.fragment.reset(mol.neu());
    loader.loadMolecule(*tg.fragment);
    auto& monomer_mol = *tg.fragment;
    std::string mclass, alias, natreplace;
    std::unordered_set<int> leaving_atoms;
    if (monomer_template.HasMember("id"))
    {
        std::string id = monomer_template["id"].GetString();
        tg.tgroup_text_id.appendString(id.c_str(), true);

        mclass = monomerTemplateClass(monomer_template);

        if (mclass.size())
        {
            if (mclass == kMonomerClassAminoAcid)
                mclass = kMonomerClassAA;
            else if (mclass == kMonomerClassDAminoAcid)
                mclass = kMonomerClassdAA;
            else
                std::transform(mclass.begin(), mclass.end(), mclass.begin(), ::toupper);

            std::string analog_alias;
            if (monomer_template.HasMember("naturalAnalog"))
                analog_alias = monomerAliasByName(mclass, monomer_template["naturalAnalog"].GetString());
            else if (monomer_template.HasMember("naturalAnalogShort"))
                analog_alias = monomer_template["naturalAnalogShort"].GetString();

            if (analog_alias.size())
            {
                std::string natrep_class = mclass == kMonomerClassdAA ? kMonomerClassAA : mclass;
                natreplace = natrep_class + "/" + analog_alias;
                tg.tgroup_natreplace.appendString(natreplace.c_str(), true);
            }

            tg.tgroup_class.appendString(mclass.c_str(), true);
            if (monomer_template.HasMember("alias"))
            {
                alias = monomer_template["alias"].GetString();
                if (mclass == kMonomerClassdAA && alias.find(kPrefix_d) == 0)
                {
                    alias.erase(0, 1);
                    mclass = kMonomerClassAA;
                }
                tg.tgroup_alias.readString(alias.c_str(), true);
                tg.tgroup_name.readString(monomerNameByAlias(mclass, alias).c_str(), true);
            }

            if (monomer_template.HasMember("name"))
            {
                std::string tg_name = monomer_template["name"].GetString();
                if (mclass == kMonomerClassdAA && tg_name.find(kPrefix_d) == 0)
                {
                    tg_name.erase(0, 1);
                    mclass = kMonomerClassAA;
                }
                tg.tgroup_name.readString(tg_name.c_str(), true);
            }
            if (monomer_template.HasMember("unresolved"))
                tg.unresolved = monomer_template["unresolved"].GetBool();
            if (monomer_template.HasMember("modificationTypes"))
            {
                auto& mod_types = monomer_template["modificationTypes"];
                for (SizeType i = 0; i < mod_types.Size(); i++)
                {
                    std::string mod_type = mod_types[i].GetString();
                    tg.modification_types.push().readString(mod_type.c_str(), true);
                }
            }
        }

        if (monomer_template.HasMember("fullName"))
        {
            std::string tg_full_name = monomer_template["fullName"].GetString();
            tg.tgroup_full_name.readString(tg_full_name.c_str(), true);
        }

        if (monomer_template.HasMember("idtAliases"))
        {

            tg.idt_alias.readString(parseIdtAlias(monomer_template).getBase().c_str(), true);
        }

        if (monomer_template.HasMember("aliasHELM"))
        {
            tg.different_aliasHELM = true;
            tg.aliasHELM.readString(monomer_template["aliasHELM"].GetString(), true);
        }

        if (monomer_template.HasMember("aliasAxoLabs"))
        {
            tg.aliasAxoLabs.readString(monomer_template["aliasAxoLabs"].GetString(), true);
        }

        if (monomer_template.HasMember("aliasBILN"))
        {
            tg.aliasBILN.readString(monomer_template["aliasBILN"].GetString(), true);
        }

        if (monomer_template.HasMember("attachmentPoints"))
        {
            auto& att_points = monomer_template["attachmentPoints"];
            std::vector<MonomerAttachmentPoint> attachment_descs;
            int att_index = 0;
            for (SizeType i = 0; i < att_points.Size(); i++)
            {
                auto& ap = att_points[i];
                std::string att_label(1, 'A' + static_cast<char>(att_index));
                MonomerAttachmentPoint att_desc = {-1, -1, att_label + (att_index > 0 ? (att_index > 1 ? 'x' : 'r') : 'l')};
                if (ap.HasMember("leavingGroup"))
                {
                    int grp_idx = monomer_mol.sgroups.addSGroup(SGroup::SG_TYPE_SUP);
                    auto& sa = (Superatom&)monomer_mol.sgroups.getSGroup(grp_idx);
                    auto& atoms = ap["leavingGroup"]["atoms"];
                    std::string group_name;
                    for (SizeType j = 0; j < atoms.Size(); j++)
                    {
                        auto la = atoms[j].GetInt();
                        sa.atoms.push(la);
                        leaving_atoms.insert(la);
                        int total_h = 0;
                        if (!monomer_mol.isRSite(la) && !monomer_mol.isPseudoAtom(la) && !monomer_mol.isTemplateAtom(la))
                            total_h = monomer_mol.getAtomTotalH(la);
                        Array<char> label;
                        monomer_mol.getAtomSymbol(la, label);
                        if (label.size())
                        {
                            group_name += label.ptr();
                            if (total_h)
                            {
                                group_name += 'H';
                                if (total_h > 1)
                                    group_name += std::to_string(total_h);
                            }
                        }
                    }
                    sa.sa_class.appendString("LGRP", true);
                    sa.label.appendString(group_name.c_str(), true);

                    att_desc.leaving_group = grp_idx;
                    fillXBondsAndBrackets(sa, monomer_mol);
                }

                if (ap.HasMember("attachmentAtom"))
                    att_desc.attachment_atom = ap["attachmentAtom"].GetInt();

                if (ap.HasMember("label"))
                {
                    std::string label = ap["label"].GetString();
                    if (label.size() > 1)
                        att_desc.id = convertAPFromHELM(label);
                }

                if (ap.HasMember("type"))
                {
                    std::string label_type = ap["type"].GetString();
                    if (label_type == "left")
                        att_desc.id = kLeftAttachmentPoint;
                    else if (label_type == "right")
                    {
                        att_index = 1;
                        att_desc.id = kRightAttachmentPoint;
                    }
                    else if (att_index < 2)
                        att_index = 2;
                }

                attachment_descs.push_back(att_desc);
                att_index++;
            }

            int grp_idx = monomer_mol.sgroups.addSGroup(SGroup::SG_TYPE_SUP);
            auto& sa = (Superatom&)monomer_mol.sgroups.getSGroup(grp_idx);

            if (mclass.size())
                sa.sa_class.appendString(mclass.c_str(), true);

            if (alias.size())
                sa.label.appendString(alias.c_str(), true);

            if (natreplace.size())
                sa.sa_natreplace.appendString(natreplace.c_str(), true);

            for (const auto& att_desc : attachment_descs)
            {
                int atp_index = sa.attachment_points.add();
                auto& atp = sa.attachment_points[atp_index];
                atp.aidx = att_desc.attachment_atom;
                if (att_desc.leaving_group >= 0)
                {
                    auto& lgrp = (Superatom&)monomer_mol.sgroups.getSGroup(att_desc.leaving_group);
                    if (lgrp.atoms.size())
                        atp.lvidx = lgrp.atoms[0];
                }
                atp.apid.appendString(att_desc.id.c_str(), true);
            }

            for (int i = monomer_mol.vertexBegin(); i != monomer_mol.vertexEnd(); i = monomer_mol.edgeNext(i))
            {
                if (leaving_atoms.find(i) == leaving_atoms.end())
                    sa.atoms.push(i);
            }

            fillXBondsAndBrackets(sa, monomer_mol);
        }
    }
    return tg_idx;
}

void MoleculeJsonLoader::parseAmbiguousMonomerTemplate(const rapidjson::Value& monomer_template, BaseMolecule& mol)
{
    auto tg_idx = mol.tgroups.addTGroup();
    TGroup& tg = mol.tgroups.getTGroup(tg_idx);
    tg.tgroup_id = tg_idx + 1;
    tg.ambiguous = true;
    if (monomer_template.HasMember("id"))
    {
        std::string id = monomer_template["id"].GetString();
        tg.tgroup_text_id.appendString(id.c_str(), true);
    }
    if (monomer_template.HasMember("idtAliases"))

        tg.idt_alias.readString(parseIdtAlias(monomer_template).getBase().c_str(), true);
    if (monomer_template.HasMember("subtype"))
        tg.mixture = strcmp(monomer_template["subtype"].GetString(), "mixture") == 0;
    else
        tg.mixture = true;
    if (monomer_template.HasMember("alias"))
        tg.tgroup_alias.readString(monomer_template["alias"].GetString(), true);

    if (monomer_template.HasMember("options"))
    {
        auto& options = monomer_template["options"];
        const char* num_name = tg.mixture ? "ratio" : "probability";
        for (SizeType i = 0; i < options.Size(); i++)
        {
            auto& option = options[i];
            auto& alias = tg.aliases.push();
            const char* template_id = option["templateId"].GetString();
            alias.readString(template_id, true);
            if (i == 0)
            {
                auto& templ = _templates[_id_to_template.at(template_id)];
                tg.tgroup_class.readString(templ["class"].GetString(), true);
            }
            auto& ratio = tg.ratios.push();
            if (option.HasMember(num_name))
                ratio = option[num_name].GetFloat();
            else
                ratio = -1;
        }
    }
}

std::string MoleculeJsonLoader::monomerMolClass(const std::string& class_name)
{
    auto mclass = class_name;
    if (class_name == kMonomerClassAminoAcid)
        return kMonomerClassAA;

    if (mclass == kMonomerClassDAminoAcid)
        return kMonomerClassdAA;

    if (mclass == kMonomerClassRNA || mclass == kMonomerClassDNA || mclass.find(kMonomerClassMOD) == 0 || mclass.find(kMonomerClassXLINK) == 0)
        return mclass;

    std::transform(mclass.begin(), mclass.end(), mclass.begin(), ::toupper);
    return mclass;
}

void MoleculeJsonLoader::loadMolecule(BaseMolecule& mol, bool load_arrows)
{
    if (!_parsed)
        throw Error("Invalid JSON input");

    // Order matters: atom parsing infers implicit H using the molecule's current
    // valence model, so the mode must be captured before any atom is added.
    // Seeding the target too covers a KET with no fragments, where no merge
    // would carry the mode over.
    if (!mol.isQueryMolecule())
    {
        Molecule& target = mol.asMolecule();
        target.setIgnoreBadValenceFlag(ignore_bad_valence);
        target.setValenceMode(valence_mode);
    }

    PtrArray<Array<int>> mol_mappings;
    // Per mol node: KET attachment-group id -> group index in the merged molecule.
    // A haptic connection addresses a group by the id local to its molecule, so the
    // ids have to survive the merge that renumbers everything else.
    std::vector<std::map<std::string, int>> ag_mappings;
    for (rapidjson::SizeType node_idx = 0; node_idx < _mol_nodes.Size(); ++node_idx)
    {
        std::vector<EnhancedStereoCenter> stereo_centers;
        std::unique_ptr<BaseMolecule> pmol(mol.neu());
        _pmol = nullptr;
        _pqmol = nullptr;
        if (pmol->isQueryMolecule())
        {
            _pqmol = &pmol->asQueryMolecule();
        }
        else
        {
            _pmol = &pmol->asMolecule();
            // Fragments are parsed standalone, so each needs the mode too —
            // implicit H is inferred here, before the merge.
            _pmol->setIgnoreBadValenceFlag(ignore_bad_valence);
            _pmol->setValenceMode(valence_mode);
        }
        mol.original_format = BaseMolecule::KET;

        auto& mol_node = _mol_nodes[node_idx];

        if (mol_node.HasMember("atoms"))
        {
            // parse atoms
            auto& atoms = mol_node["atoms"];
            parseAtoms(atoms, *pmol, stereo_centers);
            // parse bonds
            if (mol_node.HasMember("bonds"))
            {
                parseBonds(mol_node["bonds"], *pmol);
            }
            pmol->unhighlightAll();
            if (mol_node.HasMember("highlight"))
            {
                parseHighlight(mol_node["highlight"], *pmol);
            }

            // parse SGroups
            if (mol_node.HasMember(KetKeySGroups))
            {
                parseSGroups(mol_node[KetKeySGroups], *pmol, static_cast<int>(node_idx));
            }

            if (mol_node.HasMember("stereoFlagPosition"))
            {
                setStereoFlagPosition(mol_node["stereoFlagPosition"], node_idx, mol);
            }

            if (mol_node.HasMember("properties"))
            {
                parseProperties(mol_node["properties"], *pmol);
            }
        }
        else
        {
            throw Error("Expected atoms block not found");
        }

        Array<int> mapping;
        mol.mergeWithMolecule(*pmol, &mapping, COPY_MOLECULE_DATA);
        mol_mappings.push().copy(mapping);

        ag_mappings.push_back(mol_node.HasMember(KetKeyAttachmentGroups) ? parseAttachmentGroups(mol_node[KetKeyAttachmentGroups], mol, mapping)
                                                                         : std::map<std::string, int>());

        for (auto& sc : stereo_centers)
        {
            sc._atom_idx = mapping[sc._atom_idx];
            _stereo_centers.push_back(sc);
        }
    }

    MoleculeRGroups& rgroups = mol.rgroups;
    Document data;
    for (auto& rgrp : _rgroups)
    {
        RGroup& rgroup = rgroups.getRGroup(rgrp.first);
        Value one_rnode(kArrayType);
        Value& rnode = rgrp.second;
        if (rnode.HasMember("rlogic"))
        {
            auto& rlogic = rnode["rlogic"];
            // rlogic["number"].GetInt();
            if (rlogic.HasMember("ifthen"))
            {
                rgroup.if_then = rlogic["ifthen"].GetInt();
            }
            if (rlogic.HasMember("range"))
            {
                rgroup.occurrence.clear();
                rgroup.readOccurrence(rlogic["range"].GetString());
            }
            if (rlogic.HasMember("resth"))
            {
                rgroup.rest_h = rlogic["resth"].GetBool();
            }
        }
        if (rnode.HasMember(KetKeyFragments))
        {
            auto& rfragments = rnode[KetKeyFragments];
            for (SizeType i = 0; i < rfragments.Size(); i++)
            {
                BaseMolecule& fragment = rgroup.fragments.push_t(BaseMolecule::poolFactoryLike(mol));
                one_rnode.PushBack(rfragments[i], data.GetAllocator());
                MoleculeJsonLoader loader(one_rnode);
                loader.setOptions(getOptions());
                loader._derive_sgroup_parents = _derive_sgroup_parents;
                loader.loadMolecule(fragment);
                one_rnode.Clear();
            }
        }
        else
        {
            BaseMolecule& fragment = rgroup.fragments.push_t(BaseMolecule::poolFactoryLike(mol));
            one_rnode.PushBack(rnode, data.GetAllocator());
            MoleculeJsonLoader loader(one_rnode);
            loader.setOptions(getOptions());
            loader._derive_sgroup_parents = _derive_sgroup_parents;
            loader.loadMolecule(fragment);
        }
    }

    // Add monomer teplates
    for (SizeType i = 0; i < _templates.Size(); i++)
    {
        auto& mt = _templates[i];
        // int tp = mt.GetType();
        if (mt.HasMember("type") && mt["type"].GetString() == std::string("monomerTemplate"))
            parseMonomerTemplate(mt, mol, stereochemistry_options);
        else if (mt.HasMember("type") && mt["type"].GetString() == std::string("ambiguousMonomerTemplate"))
            parseAmbiguousMonomerTemplate(mt, mol);
    }

    std::unordered_map<int, int> monomer_id_mapping;
    for (SizeType i = 0; i < _monomer_array.Size(); i++)
    {
        auto& ma = _monomer_array[i];

        if (!ma.HasMember("alias"))
            throw Error("Monomer alias is missing");

        int idx = mol.addTemplateAtom(ma["alias"].GetString());
        int monomer_id = std::stoi(std::string(ma["id"].GetString()));
        monomer_id_mapping.emplace(monomer_id, idx);

        if (ma.HasMember("seqid"))
        {
            auto constexpr invalid_seqid = "Invalid \"seqid\" value";
            if (!ma["seqid"].IsInt())
                throw Error(invalid_seqid);
            int val = ma["seqid"].GetInt();
            if (val < 1)
                throw Error(invalid_seqid);
            mol.setTemplateAtomSeqid(idx, val);
        }

        if (ma.HasMember("annotation"))
        {
            KetObjectAnnotation annotation;
            annotation.parseOptsFromKet(ma["annotation"]);
            mol.setTemplateAtomAnnotation(idx, annotation);
        }

        if (ma.HasMember("position"))
        {
            auto& pos_val = ma["position"];
            mol.setAtomXyz(idx, static_cast<float>(pos_val["x"].GetDouble()), static_cast<float>(pos_val["y"].GetDouble()), 0);
        }

        if (ma.HasMember("selected") && ma["selected"].GetBool())
        {
            mol.selectAtom(idx);
        }

        if (ma.HasMember("expanded"))
        {
            bool expanded = ma["expanded"].GetBool();
            if (expanded)
                mol.setTemplateAtomDisplayOption(idx, DisplayOption::Expanded);
            else
                mol.setTemplateAtomDisplayOption(idx, DisplayOption::Contracted);
        }

        if (ma.HasMember("transformation"))
        {
            auto& transform_val = ma["transformation"];
            float rotate = 0;
            if (transform_val.HasMember("rotate"))
                rotate = transform_val["rotate"].GetFloat();
            Vec2f shift(0, 0);
            if (transform_val.HasMember("shift"))
            {
                auto& shift_val = transform_val["shift"];
                shift.x = shift_val["x"].GetFloat();
                shift.y = shift_val["y"].GetFloat();
            }
            std::string flip;
            if (transform_val.HasMember("flip"))
                flip = transform_val["flip"].GetString();
            mol.setTemplateAtomTransform(idx, Transformation(rotate, shift, flip));
        }

        std::string template_id = ma["templateId"].GetString();
        auto temp_it = _id_to_template.find(template_id);
        if (temp_it != _id_to_template.end())
        {
            mol.setTemplateAtomClass(idx, monomerMolClass(monomerTemplateClass(_templates[temp_it->second])).c_str());
            mol.setTemplateAtomTemplateIndex(idx, temp_it->second);
        }
    }

    for (SizeType i = 0; i < _monomer_shapes.Size(); i++)
    {
        auto& shape = _monomer_shapes[i];
        Vec2f position;
        const Value& coords = shape["position"];
        position.x = coords["x"].GetFloat();
        position.y = coords["y"].GetFloat();
        std::vector<std::string> monomers;
        auto& mons = shape["monomers"];
        for (SizeType j = 0; j < mons.Size(); j++)
        {
            monomers.emplace_back(mons[j].GetString());
        }
        mol.monomer_shapes.add(new KetMonomerShape(shape["id"].GetString(), shape["collapsed"].GetBool(), shape["shape"].GetString(), position, monomers));
    }

    std::vector<int> ignore_cistrans(mol.edgeCount());
    std::vector<int> sensible_bond_directions(mol.edgeCount());
    for (int i = 0; i < mol.edgeCount(); i++)
        if (mol.getBondDirection(i) == BOND_EITHER)
        {
            if (mol.cis_trans.isIgnored(i))
            {
                ignore_cistrans[i] = 1;
                sensible_bond_directions[i] = 1;
            }
            else if (MoleculeCisTrans::isGeomStereoBond(mol, i, 0, true))
            {
                ignore_cistrans[i] = 1;
                sensible_bond_directions[i] = 1;
            }
            else
            {
                int k;
                const Vertex& v = mol.getVertex(mol.getEdge(i).beg);

                for (k = v.neiBegin(); k != v.neiEnd(); k = v.neiNext(k))
                {
                    if (MoleculeCisTrans::isGeomStereoBond(mol, v.neiEdge(k), 0, true))
                    {
                        ignore_cistrans[v.neiEdge(k)] = 1;
                        sensible_bond_directions[i] = 1;
                        break;
                    }
                }
            }
        }

    mol.buildFromBondsStereocenters(stereochemistry_options, sensible_bond_directions.data());
    mol.buildFromBondsAlleneStereo(stereochemistry_options.ignore_errors, sensible_bond_directions.data());

    if (!mol.getChiralFlag())
        for (int i : mol.vertices())
        {
            int type = mol.stereocenters.getType(i);
            if (type == MoleculeStereocenters::ATOM_ABS)
                mol.stereocenters.setType(i, MoleculeStereocenters::ATOM_AND, 1);
        }

    mol.buildCisTrans(ignore_cistrans.data());
    mol.have_xyz = true;
    if (mol.stereocenters.size() == 0)
    {
        mol.buildFrom3dCoordinatesStereocenters(stereochemistry_options);
    }

    // Haptic connections come first: they decide how many neighbours an atom really
    // has, and the stereo validation right below asks exactly that.
    for (rapidjson::SizeType i = 0; i < _connection_array.Size(); ++i)
    {
        auto& connection = _connection_array[i];
        if (connection.HasMember(KetKeyType) && connection[KetKeyType].IsString() && std::string(connection[KetKeyType].GetString()) == KetConnectionHaptic)
            loadHapticConnection(connection, mol, mol_mappings, ag_mappings);
    }

    for (const auto& sc : _stereo_centers)
    {
        if (mol.stereocenters.getType(sc._atom_idx) == 0)
        {
            if (stereochemistry_options.ignore_errors || mol.hasBondsOutsideTheGraph(sc._atom_idx))
                mol.addStereocentersIgnoreBad(sc._atom_idx, sc._type, sc._group, false); // add non-valid stereocenters
            else if (!_pqmol)
                throw Error("stereo type specified for atom #%d, but the bond "
                            "directions does not say that it is a stereocenter",
                            sc._atom_idx);
        }
        else
            mol.stereocenters.setType(sc._atom_idx, sc._type, sc._group);
    }

    for (int i : mol.edges())
    {
        if (mol.getBondDirection(i) > 0 && !sensible_bond_directions[i])
        {
            const Edge& edge = mol.getEdge(i);
            if (mol.hasBondsOutsideTheGraph(edge.beg) || mol.hasBondsOutsideTheGraph(edge.end))
                continue;

            if (!stereochemistry_options.ignore_errors && !_pqmol)
                throw Error("direction of bond #%d makes no sense", i);
        }
    }

    // handle monomer's connections after all
    for (rapidjson::SizeType i = 0; i < _connection_array.Size(); ++i)
    {
        auto& connection = _connection_array[i];

        // Haptic connections were loaded above, before the stereo validation.
        if (connection.HasMember(KetKeyType) && connection[KetKeyType].IsString() && std::string(connection[KetKeyType].GetString()) == KetConnectionHaptic)
            continue;

        int order = _BOND_ANY;
        if (connection.HasMember(KetKeyConnectionType))
        {
            std::string conn_type = connection[KetKeyConnectionType].GetString();
            if (conn_type == "single")
                order = BOND_SINGLE;
            else if (conn_type == "hydrogen")
                order = _BOND_HYDROGEN;
        }
        auto& ep1 = connection[KetKeyEndpoint1];
        auto& ep2 = connection[KetKeyEndpoint2];

        int id1 = -1;
        int id2 = -1;
        std::string atp1, atp2;

        if (ep1.HasMember("monomerId"))
        {
            id1 = monomer_id_mapping.at(_monomer_ref_to_id.at(ep1["monomerId"].GetString()));
            if (ep1.HasMember("attachmentPointId"))
                atp1 = convertAPFromHELM(ep1["attachmentPointId"].GetString());
        }
        else if (ep1.HasMember(KetKeyMoleculeId) && ep1.HasMember(KetKeyAtomId))
        {
            int mol_id = extract_id(ep1[KetKeyMoleculeId].GetString(), KetMoleculeRefPrefix);
            id1 = mol_mappings[mol_id][atoi(ep1[KetKeyAtomId].GetString())];
        }
        else
            throw Error("Invalid endpoint");

        if (ep2.HasMember("monomerId"))
        {
            id2 = monomer_id_mapping.at(_monomer_ref_to_id.at(ep2["monomerId"].GetString()));
            if (ep2.HasMember("attachmentPointId"))
                atp2 = convertAPFromHELM(ep2["attachmentPointId"].GetString());
        }
        else if (ep2.HasMember(KetKeyMoleculeId) && ep2.HasMember(KetKeyAtomId))
        {
            int mol_id = extract_id(ep2[KetKeyMoleculeId].GetString(), KetMoleculeRefPrefix);
            id2 = mol_mappings[mol_id][atoi(ep2[KetKeyAtomId].GetString())];
        }
        else
            throw Error("Invalid endpoint");

        if (atp1.size())
            mol.setTemplateAtomAttachmentOrder(id1, id2, atp1.c_str());

        if (atp2.size())
            mol.setTemplateAtomAttachmentOrder(id2, id1, atp2.c_str());

        int idx = mol.addBond_Silent(id1, id2, order);
        if (connection.HasMember("annotation"))
        {
            KetObjectAnnotation annotation;
            annotation.parseOptsFromKet(connection["annotation"]);
            mol.setBondAnnotation(idx, annotation);
        }
    }

    // After the connections: a connection bond can cross a group. `bonds` of a bracketed group is not read: Ketcher does
    // not write it, and Indigo writes it in the folded numbering
    for (int i = mol.sgroups.begin(); i != mol.sgroups.end(); i = mol.sgroups.next(i))
    {
        SGroup& sgroup = mol.sgroups.getSGroup(i);
        if (sgroup.sgroup_type != SGroup::SG_TYPE_DAT)
            setCrossingBonds(sgroup, mol);
    }

    MoleculeLayout ml(mol, false);
    ml.layout_orientation = UNSPECIFIED;
    ml.updateSGroups();
    loadMetaObjects(_meta_objects, mol.meta());

    if (_annotation.Size() > 0)
    {
        Value& annotation_val = _annotation[0];
        auto& annotation = mol.addAnnotation();
        annotation->parseOptsFromKet(annotation_val);
        if (annotation_val.HasMember("extended"))
        {
            Document new_doc;
            new_doc.CopyFrom(annotation_val["extended"], new_doc.GetAllocator());
            annotation->setExtended(new_doc);
        };
    }

    int arrows_count = mol.meta().getMetaCount(ReactionArrowObject::CID) + mol.meta().getMetaCount(ReactionMultitailArrowObject::CID);
    if (arrows_count && !load_arrows)
        throw Error("Not a molecule. Found %d arrows.", arrows_count);
}

void MoleculeJsonLoader::loadMetaObjects(rapidjson::Value& meta_objects, MetaDataStorage& meta_interface)
{
    static const std::unordered_map<std::string, int> arrow_string2type = {
        {"open-angle", ReactionComponent::ARROW_BASIC},
        {"filled-triangle", ReactionComponent::ARROW_FILLED_TRIANGLE},
        {"filled-bow", ReactionComponent::ARROW_FILLED_BOW},
        {"dashed-open-angle", ReactionComponent::ARROW_DASHED},
        {"failed", ReactionComponent::ARROW_FAILED},
        {"both-ends-filled-triangle", ReactionComponent::ARROW_BOTH_ENDS_FILLED_TRIANGLE},
        {"equilibrium-filled-half-bow", ReactionComponent::ARROW_EQUILIBRIUM_FILLED_HALF_BOW},
        {"equilibrium-filled-triangle", ReactionComponent::ARROW_EQUILIBRIUM_FILLED_TRIANGLE},
        {"equilibrium-open-angle", ReactionComponent::ARROW_EQUILIBRIUM_OPEN_ANGLE},
        {"unbalanced-equilibrium-filled-half-bow", ReactionComponent::ARROW_UNBALANCED_EQUILIBRIUM_FILLED_HALF_BOW},
        {"unbalanced-equilibrium-large-filled-half-bow", ReactionComponent::ARROW_UNBALANCED_EQUILIBRIUM_LARGE_FILLED_HALF_BOW},
        {"unbalanced-equilibrium-open-half-angle", ReactionComponent::ARROW_UNBALANCED_EQUILIBRIUM_OPEN_HALF_ANGLE},
        {"unbalanced-equilibrium-filled-half-triangle", ReactionComponent::ARROW_UNBALANCED_EQUILIBRIUM_FILLED_HALF_TRIANGLE},
        {"elliptical-arc-arrow-filled-bow", ReactionComponent::ARROW_ELLIPTICAL_ARC_FILLED_BOW},
        {"elliptical-arc-arrow-filled-triangle", ReactionComponent::ARROW_ELLIPTICAL_ARC_FILLED_TRIANGLE},
        {"elliptical-arc-arrow-open-angle", ReactionComponent::ARROW_ELLIPTICAL_ARC_OPEN_ANGLE},
        {"elliptical-arc-arrow-open-half-angle", ReactionComponent::ARROW_ELLIPTICAL_ARC_OPEN_HALF_ANGLE},
        {"retrosynthetic", ReactionComponent::ARROW_RETROSYNTHETIC}};

    if (meta_objects.IsArray())
    {
        for (rapidjson::SizeType obj_idx = 0; obj_idx < meta_objects.Size(); ++obj_idx)
        {
            std::string node_type = meta_objects[obj_idx]["type"].GetString();
            auto& mobj = meta_objects[obj_idx];
            if (node_type == "simpleObject" || node_type == "text")
            {
                if (mobj.HasMember("data"))
                {
                    auto& sobj = mobj["data"];
                    if (sobj.HasMember("mode")) // ellipse or rectangle or line
                    {
                        int mode = 0;
                        Vec2f p1, p2;
                        std::string obj_mode = sobj["mode"].GetString();
                        if (obj_mode.compare("ellipse") == 0)
                        {
                            mode = SimpleGraphicsObject::EEllipse;
                        }
                        else if (obj_mode.compare("rectangle") == 0)
                        {
                            mode = SimpleGraphicsObject::ERectangle;
                        }
                        else if (obj_mode.compare("line") == 0)
                        {
                            mode = SimpleGraphicsObject::ELine;
                        }
                        else
                            throw Error("Unknown simple object mode:%s", obj_mode.c_str());
                        if (sobj.HasMember("pos"))
                        {
                            auto pos = sobj["pos"].GetArray();
                            if (pos.Size() == 2)
                            {
                                p1.x = pos[0]["x"].GetFloat();
                                p1.y = pos[0]["y"].GetFloat();
                                p2.x = pos[1]["x"].GetFloat();
                                p2.y = pos[1]["y"].GetFloat();
                            }
                            else
                                throw Error("Bad pos array size %d. Most be equal to 2.", pos.Size());
                        }
                        meta_interface.addMetaObject(new SimpleGraphicsObject(mode, std::make_pair(p1, p2)));
                    }
                    else if (sobj.HasMember("content") && sobj.HasMember("position"))
                    {
                        std::string content = sobj["content"].GetString();
                        Vec3f text_origin;
                        text_origin.x = sobj["position"]["x"].GetFloat();
                        text_origin.y = sobj["position"]["y"].GetFloat();
                        text_origin.z = sobj["position"]["z"].GetFloat();
                        Vec2f lt;
                        lt.x = text_origin.x;
                        lt.y = text_origin.y;
                        Vec2f rb(lt);
                        if (sobj.HasMember("pos"))
                        {
                            auto pos = sobj["pos"].GetArray();
                            if (pos.Size())
                            {
                                lt = Vec2f(pos[0]["x"].GetFloat(), pos[0]["y"].GetFloat());
                                rb = Vec2f(pos[2]["x"].GetFloat(), pos[2]["y"].GetFloat());
                            }
                        }
                        meta_interface.addMetaObject(new SimpleTextObject(Rect2f(lt, rb), content));
                    }
                }
                else if (node_type == "text")
                {
                    if (_ket_version >= KETVersion2)
                        meta_interface.addMetaObject(new SimpleTextObject(mobj));
                }
            }
            else if (node_type == "arrow")
            {
                auto& mobj_data = mobj["data"];
                const rapidjson::Value& arrow_begin = mobj_data["pos"][0];
                const rapidjson::Value& arrow_end = mobj_data["pos"][1];
                std::string mode = mobj_data["mode"].GetString();
                int arrow_type = ReactionComponent::ARROW_BASIC;
                auto arrow_type_it = arrow_string2type.find(mode);
                if (arrow_type_it != arrow_string2type.end())
                    arrow_type = arrow_type_it->second;

                Vec2f arr_begin(arrow_begin["x"].GetFloat(), arrow_begin["y"].GetFloat());
                Vec2f arr_end(arrow_end["x"].GetFloat(), arrow_end["y"].GetFloat());
                if (mobj_data.HasMember("height"))
                {
                    auto height = mobj_data["height"].GetFloat();
                    meta_interface.addMetaObject(new ReactionArrowObject(arrow_type, arr_begin, arr_end, height));
                }
                else
                    meta_interface.addMetaObject(new ReactionArrowObject(arrow_type, arr_begin, arr_end));
            }
            else if (node_type == "plus")
            {
                const rapidjson::Value& plus_location = mobj["location"];
                Vec2f plus_pos(plus_location[0].GetFloat(), plus_location[1].GetFloat());
                meta_interface.addMetaObject(new ReactionPlusObject(plus_pos));
            }
            else if (node_type == "image")
            {
                const rapidjson::Value& bbox_val = mobj["boundingBox"];
                Vec2f lt(bbox_val["x"].GetFloat(), bbox_val["y"].GetFloat());
                Vec2f rb(lt);
                rb.add(Vec2f(bbox_val["width"].GetFloat(), -bbox_val["height"].GetFloat()));
                std::string image_format_str = mobj["format"].GetString();
                EmbeddedImageObject::ImageFormat image_format;
                if (image_format_str == KImagePNG)
                    image_format = EmbeddedImageObject::EKETPNG;
                else if (image_format_str == KImageSVG)
                    image_format = EmbeddedImageObject::EKETSVG;
                else
                    throw Exception("Unsupported image format: %s", image_format_str.c_str());

                meta_interface.addMetaObject(new EmbeddedImageObject(Rect2f(lt, rb), image_format, mobj["data"].GetString()));
            }
            else if (node_type == "multi-tailed-arrow")
            {
                if (mobj.HasMember("data"))
                {
                    auto& data_obj = mobj["data"];
                    if (data_obj.HasMember("head"))
                    {
                        auto& head_obj = data_obj["head"];
                        if (head_obj.HasMember("position"))
                        {
                            auto& head_pos = head_obj["position"];
                            Vec2f head_position(head_pos["x"].GetFloat(), head_pos["y"].GetFloat());
                            if (data_obj.HasMember("spine"))
                            {
                                auto& spine_obj = data_obj["spine"];
                                if (spine_obj.HasMember("pos"))
                                {
                                    auto& spine_pos = spine_obj["pos"];
                                    if (spine_pos.Size() == 2)
                                    {
                                        Vec2f spine_begin(spine_pos[0]["x"].GetFloat(), spine_pos[0]["y"].GetFloat());
                                        Vec2f spine_end(spine_pos[1]["x"].GetFloat(), spine_pos[1]["y"].GetFloat());
                                        if (data_obj.HasMember("tails"))
                                        {
                                            auto& tails = data_obj["tails"];
                                            if (tails.HasMember("pos"))
                                            {
                                                auto& tails_pos_array = tails["pos"];
                                                if (tails_pos_array.IsArray())
                                                {
                                                    Array<Vec2f> tails_array;
                                                    for (auto it = tails_pos_array.Begin(); it != tails_pos_array.End(); ++it)
                                                    {
                                                        auto& tail_pos = *it;
                                                        Vec2f tail_position(tail_pos["x"].GetFloat(), tail_pos["y"].GetFloat());
                                                        tails_array.push(tail_position);
                                                    }
                                                    meta_interface.addMetaObject(
                                                        new ReactionMultitailArrowObject(head_position, tails_array, spine_begin, spine_end));
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

#ifdef _MSC_VER
#pragma warning(pop)
#endif
