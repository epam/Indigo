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

#include <tinyxml2.h>

#include "base_cpp/scanner.h"
#include "base_cpp/tlscont.h"
#include "layout/sgroup_layout.h"
#include "molecule/meta_commons.h"
#include "molecule/molecule_cdxml_loader.h"
#include "molecule/parse_utils.h"
#include "reaction/reaction.h"
#include "reaction/reaction_cdxml_loader.h"

using namespace indigo;
using namespace tinyxml2;

IMPL_ERROR(ReactionCdxmlLoader, "reaction CDXML loader");

ReactionCdxmlLoader::ReactionCdxmlLoader(Scanner& scanner, bool is_binary) : _scanner(scanner), _is_binary(is_binary)
{
    ignore_bad_valence = false;
    valence_mode = ValenceMode::BIOVIA_2009;
}

ReactionCdxmlLoader::~ReactionCdxmlLoader()
{
}

void ReactionCdxmlLoader::setOptions(const LoaderOptions& opts)
{
    stereochemistry_options = opts.stereochemistry_options;
    ignore_bad_valence = opts.ignore_bad_valence;
    valence_mode = opts.valence_mode;
}

LoaderOptions ReactionCdxmlLoader::getOptions() const
{
    LoaderOptions opts;
    opts.stereochemistry_options = stereochemistry_options;
    opts.ignore_bad_valence = ignore_bad_valence;
    opts.valence_mode = valence_mode;
    return opts;
}

void ReactionCdxmlLoader::_initReaction(BaseReaction& rxn)
{
    rxn.clear();
    reactants_ids.clear();
    products_ids.clear();
    intermediates_ids.clear();
    arrows_ids.clear();
    agents_ids.clear();

    if (rxn.isQueryReaction())
        _pqrxn = &rxn.asQueryReaction();
    else
        _prxn = &rxn.asReaction();

    if (_prxn)
    {
        _pmol = &_mol;
    }
    else if (_pqrxn)
    {
        _pmol = &_qmol;
    }
    else
        throw Error("unknown reaction type: %s", typeid(rxn).name());
}

void ReactionCdxmlLoader::_parseStep(BaseCDXProperty& prop)
{
    auto reactants_lambda = [this](const std::string& data) {
        std::vector<std::string> frag_ids = split(data, ' ');
        for (const auto& ids : frag_ids)
        {
            auto id = std::stoi(ids);
            if (this->products_ids.find(id) != this->products_ids.end())
            {
                this->products_ids.erase(id);
                this->intermediates_ids.insert(id);
            }
            else
            {
                this->reactants_ids.insert(id);
            }
        }
    };
    auto products_lambda = [this](const std::string& data) {
        std::vector<std::string> frag_ids = split(data, ' ');
        for (const auto& ids : frag_ids)
        {
            auto id = std::stoi(ids);
            if (this->reactants_ids.find(id) != this->reactants_ids.end())
            {
                this->reactants_ids.erase(id);
                this->intermediates_ids.insert(id);
            }
            else
            {
                this->products_ids.insert(id);
            }
        }
    };
    auto arrows_lambda = [this](const std::string& data) {
        std::vector<std::string> frag_ids = split(data, ' ');
        for (const auto& ids : frag_ids)
            this->arrows_ids.insert(std::stoi(ids));
    };
    auto agents_lambda = [this](const std::string& data) {
        std::vector<std::string> frag_ids = split(data, ' ');
        for (const auto& ids : frag_ids)
            this->agents_ids.insert(std::stoi(ids));
    };

    std::unordered_map<std::string, std::function<void(const std::string&)>> cdxml_dispatcher = {{"ReactionStepReactants", reactants_lambda},
                                                                                                 {"ReactionStepProducts", products_lambda},
                                                                                                 {"ReactionStepArrows", arrows_lambda},
                                                                                                 {"ReactionStepObjectsAboveArrow", agents_lambda},
                                                                                                 {"ReactionStepObjectsBelowArrow", agents_lambda}};
    MoleculeCdxmlLoader::applyDispatcher(prop, cdxml_dispatcher);
}

bool ReactionCdxmlLoader::_loadBracketedGroup(BaseReaction& rxn, MoleculeCdxmlLoader& loader, BaseCDXElement& bracketed_group,
                                              std::map<int, CdxmlMoleculeIds>& ids_by_molecule, const std::unordered_map<int, int>& molecule_by_atom_id,
                                              std::optional<SGroupOfMolecule> parent)
{
    std::optional<SGroupOfMolecule> loaded;
    const std::optional<int> molecule = _moleculeWithAtomOf(bracketed_group, molecule_by_atom_id);
    bool names_an_atom = molecule.has_value();
    if (molecule.has_value())
    {
        const std::optional<int> parent_sgroup = parent.has_value() && parent->molecule == molecule.value() ? std::optional<int>(parent->sgroup) : std::nullopt;
        const std::optional<int> sgroup =
            loader.loadBracketedGroup(rxn.getBaseMolecule(molecule.value()), bracketed_group, ids_by_molecule.at(molecule.value()), parent_sgroup);
        if (sgroup.has_value())
            loaded = SGroupOfMolecule{molecule.value(), sgroup.value()};
    }

    for (auto child = bracketed_group.firstChildElement(); child->hasContent(); child = child->nextSiblingElement())
    {
        if (child->value() == "bracketedgroup" && _loadBracketedGroup(rxn, loader, *child, ids_by_molecule, molecule_by_atom_id, loaded))
            names_an_atom = true;
    }
    return names_an_atom;
}

std::unordered_map<int, int> ReactionCdxmlLoader::_moleculeByAtomId(const std::map<int, CdxmlMoleculeIds>& ids_by_molecule)
{
    std::unordered_map<int, int> molecule_by_atom_id;
    for (const auto& [molecule, ids] : ids_by_molecule)
    {
        for (const auto& id_and_atom : ids.atom_idx_by_id)
            molecule_by_atom_id.emplace(id_and_atom.first, molecule);
        for (const auto& id_and_atoms : ids.atoms_by_abbreviation_id)
            molecule_by_atom_id.emplace(id_and_atoms.first, molecule);
    }
    return molecule_by_atom_id;
}

std::optional<int> ReactionCdxmlLoader::_moleculeWithAtomOf(BaseCDXElement& bracketed_group, const std::unordered_map<int, int>& molecule_by_atom_id)
{
    for (int object_id : _ownObjectIdsOf(bracketed_group))
    {
        const auto molecule = molecule_by_atom_id.find(object_id);
        if (molecule != molecule_by_atom_id.end())
            return molecule->second;
    }
    return std::nullopt;
}

std::vector<int> ReactionCdxmlLoader::_ownObjectIdsOf(BaseCDXElement& bracketed_group)
{
    std::vector<int> object_ids;
    auto add = [&object_ids](const std::string& text) {
        if (const std::optional<int> id = MoleculeCdxmlLoader::parseNumber(text); id.has_value())
            object_ids.push_back(id.value());
    };
    const auto bracketed_ids = bracketed_group.findProperty("BracketedObjectIDs");
    if (bracketed_ids->hasContent())
    {
        for (const auto& object_id : split(bracketed_ids->value(), ' '))
            add(object_id);
    }
    for (auto child = bracketed_group.firstChildElement(); child->hasContent(); child = child->nextSiblingElement())
    {
        if (child->value() != "bracketattachment")
            continue;
        for (auto crossing_bond = child->firstChildElement(); crossing_bond->hasContent(); crossing_bond = crossing_bond->nextSiblingElement())
        {
            const auto inner_atom_id = crossing_bond->findProperty("InnerAtomID");
            if (inner_atom_id->hasContent())
                add(inner_atom_id->value());
        }
    }
    return object_ids;
}

std::optional<std::string> ReactionCdxmlLoader::_crossedBracketId(BaseCDXElement& bracketed_group)
{
    for (auto child = bracketed_group.firstChildElement(); child->hasContent(); child = child->nextSiblingElement())
    {
        if (child->value() == "bracketattachment" && child->firstChildElement()->hasContent())
        {
            const auto id = child->findProperty("id");
            return id->hasContent() ? std::string(id->value()) : std::string("-1");
        }
    }
    return std::nullopt;
}

void ReactionCdxmlLoader::loadReaction(BaseReaction& rxn)
{
    _initReaction(rxn);
    std::unique_ptr<CDXReader> cdx_reader = _is_binary ? std::make_unique<CDXReader>(_scanner) : std::make_unique<CDXMLReader>(_scanner);
    cdx_reader->process();
    MoleculeCdxmlLoader loader(_scanner, _is_binary);
    loader.setOptions(getOptions());
    loader.parseCDXMLAttributes(*cdx_reader->rootElement()->firstProperty());
    std::vector<std::unique_ptr<BaseCDXElement>> bracketed_groups;

    for (auto page_elem = cdx_reader->rootElement()->firstChildElement(); page_elem->hasContent(); page_elem = page_elem->nextSiblingElement())
    {
        if (page_elem->value() == "page")
        {
            loader.parseBracketGraphics(*page_elem);
            for (auto cdxml_elem = page_elem->firstChildElement(); cdxml_elem->hasContent(); cdxml_elem = cdxml_elem->nextSiblingElement())
            {
                if (cdxml_elem->value() == "scheme")
                {
                    for (auto scheme_element = cdxml_elem->firstChildElement(); scheme_element->hasContent();
                         scheme_element = scheme_element->nextSiblingElement())
                        if (scheme_element->value() == "step")
                            _parseStep(*scheme_element->firstProperty());
                }
                else if (cdxml_elem->value() == "bracketedgroup")
                    bracketed_groups.push_back(cdxml_elem->copy());
                else
                {
                    auto id = cdxml_elem->findProperty("id");
                    if (id->hasContent())
                        _cdxml_elements.emplace(std::stoi(id->value()), cdxml_elem->copy());
                    else
                        std::cout << "Unknown element: " << page_elem->value() << std::endl;
                }
            }
        }
        else if (page_elem->value() == "colortable")
            loader.parseColorTable(*page_elem);
        else if (page_elem->value() == "fonttable")
            loader.parseFontTable(*page_elem);
        else
            std::cout << "Unknown element: " << page_elem->value() << std::endl;
    }

    std::map<int, CdxmlMoleculeIds> ids_by_molecule;

    // The lists of a step (ReactionStepReactants and the others) are CDXObjectIDArrays: they name page objects by id,
    // not fragments. A participant can be a group that holds a caption, or a fragment that holds only graphics, so it
    // may hold no atoms. Loads the participant into _pmol and keeps its other objects, as for any other page object.
    auto loadParticipant = [this, &loader, &rxn](int id) {
        auto elem_it = _cdxml_elements.find(id);
        if (elem_it == _cdxml_elements.end())
            return false;
        loader.loadMoleculeFromFragment(*_pmol, *elem_it->second);
        _cdxml_elements.erase(elem_it);
        rxn.meta().append(_pmol->meta());
        return true;
    };

    for (auto id : reactants_ids)
        if (loadParticipant(id) && _pmol->vertexCount())
            ids_by_molecule.emplace(rxn.addReactantCopy(*_pmol, 0, 0), loader.moleculeIds());

    for (auto id : products_ids)
        if (loadParticipant(id) && _pmol->vertexCount())
            ids_by_molecule.emplace(rxn.addProductCopy(*_pmol, 0, 0), loader.moleculeIds());

    for (auto id : intermediates_ids)
        if (loadParticipant(id) && _pmol->vertexCount())
            ids_by_molecule.emplace(rxn.addIntermediateCopy(*_pmol, 0, 0), loader.moleculeIds());

    for (auto id : agents_ids)
    {
        const int first_meta = rxn.meta().metaData().size();
        if (!loadParticipant(id))
            continue;
        if (_pmol->vertexCount())
            ids_by_molecule.emplace(rxn.addCatalystCopy(*_pmol, 0, 0), loader.moleculeIds());
        else
        {
            // the texts of an agent without atoms are the reaction conditions
            for (int i = first_meta; i < rxn.meta().metaData().size(); ++i)
            {
                if (rxn.meta().metaData()[i]._class_id != SimpleTextObject::CID)
                    continue;
                auto& text = static_cast<const SimpleTextObject&>(rxn.meta().metaData()[i]);
                rxn.addSpecialCondition(
                    i, Rect2f(Vec2f(text.boundingBox().left(), text.boundingBox().top()), Vec2f(text.boundingBox().left(), text.boundingBox().top())));
            }
        }
    }

    for (auto id : arrows_ids)
    {
        auto elem_it = _cdxml_elements.find(id);
        if (elem_it != _cdxml_elements.end())
        {
            loader.loadMoleculeFromFragment(*_pmol, *elem_it->second);
            rxn.meta().append(_pmol->meta());
            if (_pmol->vertexCount())
                rxn.addUndefinedCopy(*_pmol, 0, 0);
            _cdxml_elements.erase(elem_it);
        }
    }

    const std::unordered_map<int, int> molecule_by_atom_id = _moleculeByAtomId(ids_by_molecule);
    for (const auto& group : bracketed_groups)
    {
        if (_loadBracketedGroup(rxn, loader, *group, ids_by_molecule, molecule_by_atom_id, std::nullopt))
            continue;
        if (const std::optional<std::string> bracket_id = _crossedBracketId(*group); bracket_id.has_value())
            throw Error("Couldn't find the molecule with atoms matching the bracket %s", bracket_id->c_str());
    }
    loader.expandMultipleGroups();
    for (int i = rxn.begin(); i != rxn.end(); i = rxn.next(i))
        SGroupLayout(rxn.getBaseMolecule(i)).replaceUnfitBrackets();

    for (const auto& kvp : _cdxml_elements)
    {
        loader.loadMoleculeFromFragment(*_pmol, *kvp.second);
        if (_pmol->vertexCount())
        {
            Array<char> label;
            _pmol->getAtomSymbol(0, label);
            rxn.addUndefinedCopy(*_pmol, 0, 0);
        }
        rxn.meta().append(_pmol->meta());
    }
}
