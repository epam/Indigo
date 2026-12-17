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

#ifndef __molecule_json_saver_h__
#define __molecule_json_saver_h__

#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4251)
#endif

#include <sstream>

#include "base_cpp/locale_guard.h"
#include "base_cpp/output.h"
#include "molecule/base_molecule.h"
#include "molecule/elements.h"
#include "molecule/json_writer.h"
#include "molecule/meta_commons.h"
#include "molecule/monomers_lib.h"
#include "molecule/query_molecule.h"

namespace indigo
{

    class Molecule;
    class QueryMolecule;
    class Output;
    class MonomerTemplate;
    class ReactionMultistepDetector;

    class DLLEXPORT MoleculeJsonSaver
    {
    public:
        explicit MoleculeJsonSaver(Output& output);
        explicit MoleculeJsonSaver(Output& output, ReactionMultistepDetector& rmd);
        void saveMolecule(BaseMolecule& bmol);
        void saveMolecule(BaseMolecule& bmol, JsonWriter& writer);
        void saveMetaData(JsonWriter& writer, const MetaDataStorage& meta);
        void saveRoot(BaseMolecule& mol, JsonWriter& writer);
        void saveMonomerTemplate(TGroup& tg, JsonWriter& writer);

        static void parseFormatMode(const char* version_str, KETVersion& version);
        static void saveFormatMode(KETVersion& version, Array<char>& output);

        static void saveTextV1(JsonWriter& writer, const SimpleTextObject& text_obj);
        static void saveTextV2(JsonWriter& writer, const SimpleTextObject& text_obj);
        static void saveAlignment(JsonWriter& writer, SimpleTextObject::TextAlignment alignment);
        static void saveFontStyles(JsonWriter& writer, const FONT_STYLE_SET& fss);
        static void saveParagraphs(JsonWriter& writer, const SimpleTextObject& text_obj);
        static void saveParts(JsonWriter& writer, const SimpleTextObject::KETTextParagraph& paragraph, const FONT_STYLE_SET& def_fss);

        bool add_stereo_desc;
        bool add_reaction_data;
        bool pretty_json;
        bool use_native_precision; // TODO: Remove option and use_native_precision always - have to fix a lot of UTs
        int native_precision;
        KETVersion ket_version;

    protected:
        void saveMoleculeReference(int mol_id, JsonWriter& writer);
        void saveEndpoint(BaseMolecule& mol, const std::string& ep, int beg_idx, int end_idx, JsonWriter& writer, bool hydrogen = false);
        void saveAtomEndpoint(const std::string& ep, int atom_idx, JsonWriter& writer);
        int getMonomerNumber(int mon_idx);

        // Distributes the groups of the whole molecule over the saved nodes: a group
        // is declared by the node owning its atoms, while a haptic bond is a root
        // connection and may cross the component split.
        void collectAttachmentGroups(BaseMolecule& mol);
        void saveAttachmentGroups(BaseMolecule& mol, int mol_id, JsonWriter& writer);
        void saveHapticConnections(BaseMolecule& mol, JsonWriter& writer);
        void saveHapticEndpoint(const std::string& ep, const HapticBond::Endpoint& endpoint, JsonWriter& writer);
        // Whether anything of the molecule's haptic bonds reaches the KET file.
        static bool hasHapticConnections(BaseMolecule& mol);
        // Molecule node and KET id a group is addressed by.
        std::pair<int, int> attachmentGroupRef(int group_idx) const;

        void writeFloat(JsonWriter& writer, float f_value);
        void writePos(JsonWriter& writer, const Vec3f& pos);

        void saveAtoms(BaseMolecule& mol, JsonWriter& writer);
        void saveBonds(BaseMolecule& mol, JsonWriter& writer);
        void saveRGroup(RGroup& rgroup, int rgnum, JsonWriter& writer);
        void saveFragment(BaseMolecule& fragment, JsonWriter& writer);
        void saveAmbiguousMonomerTemplate(TGroup& tg, JsonWriter& writer);
        void saveMonomerAttachmentPoints(TGroup& tg, JsonWriter& writer);
        void saveSuperatomAttachmentPoints(Superatom& sa, JsonWriter& writer);

        void saveSGroups(BaseMolecule& mol, JsonWriter& writer);
        // id and info.new_parent_index are numbers of getOrderedSGroups(), which counts from 1 and gives 0 for no
        // parent; NO_KET_ID writes no key. allocator holds the objects built for a data S-group
        static constexpr int NO_KET_ID = 0;
        void saveSGroup(BaseMolecule& mol, const SGroupInfo& info, JsonWriter& writer, int id, rapidjson::Value::AllocatorType& allocator);
        // A data S-group is written as the objects of KET 2.1 from KET 2.1 on, and as the keys of KET 2.0 those objects
        // spell until KET 3.0
        void saveDataFieldDescription(const DataSGroup& dsg, JsonWriter& writer);
        void saveDataFieldKeysV2_0(const DataSGroup& dsg, JsonWriter& writer);
        void saveDataDisplayKeysV2_0(const rapidjson::Value& display_information, JsonWriter& writer);
        // An object built for the document, each number as writeFloat writes it
        void writeObject(JsonWriter& writer, const rapidjson::Value& object);

        void saveAttachmentPoint(BaseMolecule& mol, int atom_idx, JsonWriter& writer);
        void saveStereoCenter(BaseMolecule& mol, int atom_idx, JsonWriter& writer);
        void saveHighlights(BaseMolecule& mol, JsonWriter& writer);

        void saveAnnotation(JsonWriter& writer, const KetObjectAnnotation& annotation);

        DECL_ERROR;

    protected:
        bool _checkAttPointOrder(BaseMolecule& mol, int rsite);
        bool _needCustomQuery(QueryMolecule::Atom* atom) const;
        void _writeQueryProperties(QueryMolecule::Atom* atom, JsonWriter& writer);

        Molecule* _pmol;
        QueryMolecule* _pqmol;
        Output& _output;
        std::list<std::unordered_set<int>> _s_neighbors;
        std::unordered_map<std::pair<std::string, std::string>, std::reference_wrapper<TGroup>, pair_hash> _templates;
        std::unordered_map<std::pair<int, int>, std::string, pair_int_hash> _monomer_connections;
        std::map<int, int> _monomers_enum;
        std::vector<std::unique_ptr<BaseMolecule>> _no_template_molecules;
        PtrArray<Array<int>> _mappings;
        std::unordered_map<int, int> _atom_to_mol_id;
        std::vector<std::vector<int>> _mol_attachment_groups;
        std::optional<std::reference_wrapper<ReactionMultistepDetector>> _rmd;

    private:
        MoleculeJsonSaver(const MoleculeJsonSaver&); // no implicit copy
    };

} // namespace indigo

#ifdef _MSC_VER
#pragma warning(pop)
#endif

#endif
