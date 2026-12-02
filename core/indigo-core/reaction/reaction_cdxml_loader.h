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

#ifndef __reaction_cdxml_loader__
#define __reaction_cdxml_loader__

#include "base_cpp/exception.h"
#include "molecule/loader_options.h"
#include "molecule/molecule.h"
#include "molecule/molecule_cdxml_loader.h"
#include "molecule/molecule_stereocenter_options.h"
#include "molecule/query_molecule.h"
#include "reaction/base_reaction.h"

namespace indigo
{

    class Scanner;
    class Reaction;

    class ReactionCdxmlLoader
    {
    public:
        DECL_ERROR;

        ReactionCdxmlLoader(Scanner& scanner, bool is_binar = false);
        ~ReactionCdxmlLoader();

        void loadReaction(BaseReaction& rxn);

        StereocentersOptions stereochemistry_options;
        bool ignore_bad_valence;
        ValenceMode valence_mode;

        // Bulk options propagation. See LoaderOptions doc for the field set.
        void setOptions(const LoaderOptions& opts);
        LoaderOptions getOptions() const;

        std::set<int> reactants_ids;
        std::set<int> products_ids;
        std::set<int> intermediates_ids;
        std::set<int> arrows_ids;
        std::set<int> agents_ids;

    private:
        ReactionCdxmlLoader(const ReactionCdxmlLoader&); // no implicit copy
        void _initReaction(BaseReaction& rxn);
        void _parseStep(BaseCDXProperty& prop);
        struct SGroupOfMolecule
        {
            int molecule;
            int sgroup;
        };

        // Each group goes to the molecule of the atoms it names itself; a nested group in another molecule than its
        // parent gets no parent. False when neither the group nor a group nested in it names an atom of a molecule
        bool _loadBracketedGroup(BaseReaction& rxn, MoleculeCdxmlLoader& loader, BaseCDXElement& bracketed_group,
                                 std::map<int, CdxmlMoleculeIds>& ids_by_molecule, const std::unordered_map<int, int>& molecule_by_atom_id,
                                 std::optional<SGroupOfMolecule> parent);
        static std::unordered_map<int, int> _moleculeByAtomId(const std::map<int, CdxmlMoleculeIds>& ids_by_molecule);
        static std::optional<int> _moleculeWithAtomOf(BaseCDXElement& bracketed_group, const std::unordered_map<int, int>& molecule_by_atom_id);
        static std::vector<int> _ownObjectIdsOf(BaseCDXElement& bracketed_group);
        // The id, as the file writes it, of the first bracketattachment of the group that holds a crossingbond; -1 when it has none
        static std::optional<std::string> _crossedBracketId(BaseCDXElement& bracketed_group);
        Reaction* _prxn;
        QueryReaction* _pqrxn;
        Molecule _mol;
        QueryMolecule _qmol;
        BaseMolecule* _pmol;
        std::map<int, std::unique_ptr<BaseCDXElement>> _cdxml_elements;
        Scanner& _scanner;
        bool _is_binary;
    };

}; // namespace indigo

#endif
