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

#ifndef __molfile_loader__
#define __molfile_loader__

#include <map>

#include "base_cpp/array.h"
#include "base_cpp/exception.h"
#include "base_cpp/tlscont.h"
#include "molecule/base_molecule.h"
#include "molecule/loader_options.h"
#include "molecule/molecule_stereocenter_options.h"
#include "molecule/monomers_lib.h"
#include "molecule/monomers_template_library.h"
#include "molecule/query_molecule.h"
#include "molecule/valence_model.h"

namespace indigo
{

    class Scanner;
    class Molecule;
    class QueryMolecule;
    class MonomerTemplates;

#ifdef _WIN32
#pragma warning(push)
#pragma warning(disable : 4251)
#endif

    class DLLEXPORT MolfileLoader
    {
    public:
        DECL_ERROR;

        MolfileLoader(Scanner& scanner, MonomerTemplateLibrary* monomer_lib = nullptr);

        void loadMolecule(Molecule& mol);
        void loadQueryMolecule(QueryMolecule& mol);
        void copyProperties(const MolfileLoader& loader);

        // for Rxnfiles v3000
        void loadMolBlock3000(Molecule& mol);
        void loadQueryMolBlock3000(QueryMolecule& mol);

        // Bulk options propagation. Replaces the historical pattern of copying
        // each public field individually (see Indigo::loadMolecule). New options
        // added to LoaderOptions are picked up automatically by every loader.
        void setOptions(const LoaderOptions& opts);
        LoaderOptions getOptions() const;

        StereocentersOptions stereochemistry_options;
        bool treat_x_as_pseudoatom; // normally 'X' means 'any halogen'
        bool skip_3d_chirality;     // do not compute chirality from 3D coordinates
        bool ignore_no_chiral_flag; // ignore chiral flag absence (treat stereo "as drawn")
                                    // (depricated, use treat_stereo-as instead of this option)
        bool ignore_bad_valence;    // ignore bad valence (default value is false)
        ValenceMode valence_mode;   // pre-2014 (default) or BIOVIA post-2014

        // When true, the "bond topology", "stereo care", "ring bond count", and "unsaturation"
        // specifications are ignored when a non-query molecule is being loaded.
        // Otherwise, an error is thrown (this is the default).
        bool ignore_noncritical_query_features;

        int treat_stereo_as; // treat stereo as 'ucf', 'abs', 'rel', 'rac', 'any'
                             //  = 0 ('ucf') - use chiral flag (default value)
                             //  = ATOM_ABS ('abs')
                             //  = ATOM_OR  ('rel')
                             //  = ATOM_AND ('rac')
                             //  = ATOM_ANY ('any')

    protected:
        Scanner& _scanner;
        const MonomerTemplates& _monomer_templates;
        bool _rgfile;
        CP_DECL;
        TL_CP_DECL(Array<int>, _stereo_care_atoms);
        TL_CP_DECL(Array<int>, _stereo_care_bonds);
        TL_CP_DECL(Array<int>, _stereocenter_types);
        TL_CP_DECL(Array<int>, _stereocenter_groups);
        // Atom block parity, consumed only when the file has no coordinates; wedges win otherwise.
        TL_CP_DECL(Array<int>, _stereocenter_parities);
        TL_CP_DECL(Array<int>, _sensible_bond_directions);
        TL_CP_DECL(Array<int>, _ignore_cistrans);

        enum
        {
            _SGROUP_TYPE_SUP = 1,
            _SGROUP_TYPE_DAT,
            _SGROUP_TYPE_SRU,
            _SGROUP_TYPE_MUL,
            _SGROUP_TYPE_GEN,
            _SGROUP_TYPE_OTHER // one of unsupported types
        };

        TL_CP_DECL(Array<int>, _atom_types);
        TL_CP_DECL(Array<int>, _hcount);
        TL_CP_DECL(Array<int>, _sgroup_types);
        TL_CP_DECL(Array<int>, _sgroup_mapping);

        bool _v2000;
        int _atoms_num;
        int _bonds_num;
        bool _chiral;
        int _max_template_id;
        bool _disable_sgroups_conversion;
        // The star of a haptic ENDPTS record -> the attachment group it stands for.
        // One star is the centre of one pi-system, so records sharing a star share the
        // group. The stars are removed once the whole molecule is read.
        std::map<int, int> _haptic_star_groups;
        void _readHeader();
        void _readCtabHeader();
        void _readCtab2000();
        int _readSGroupLine(const char* property, Array<char>& rest);
        // An entry of a V2000 property line that lists S-groups with a value each, "nn8 sss vvv sss vvv ...".
        struct SGroupLineEntry
        {
            int sgroup_idx;
            char value[4]; // up to three characters, zero-terminated
            int intValue() const;
        };
        void _readSGroupEntryLine(const char* property, std::vector<SGroupLineEntry>& entries);
        void _checkSGroupIndex(const char* property, int sgroup_idx);
        void _convertCharge(int value, int& charge, int& radical);
        void _read3dFeature2000();
        void _readRGroups2000();
        void _readCtab3000();
        void _readSGroup3000(const char* str);
        void _skipValue3000(Scanner& scanner);
        void _readRGroups3000();
        void _readTGroups3000();
        void _checkEndOfMolBlock3000();
        // property and sgroup_number name the line in a message, as "M SDD of Sgroup 3" or "FIELDDISP of Sgroup 3"
        void _readSGroupDisplay(Scanner& scanner, DataSGroup& dsg, const char* property, int sgroup_number);
        // Fails with "<property> of Sgroup <n>: '<value>' <reason>" unless the value is valid
        void _checkDataField(bool valid, const char* property, int sgroup_number, const char* value, const char* reason);
        static constexpr const char* NOT_BRACKET_STYLE = "is not a bracket style";
        static constexpr const char* NOT_REPEAT_PATTERN = "is not a repeat pattern";
        // Give an S-group what a V2000 or V3000 property says about it. An order that is not positive, or a value
        // that the S-group type does not carry, is skipped and the molecule still loads; a connectivity code
        // outside the list fails the load of a type that carries one.
        void _applyConnectivity(SGroup& sgroup, const char* property, int sgroup_number, const char* connectivity_code);
        static void _applyComponentOrder(SGroup& sgroup, int component_order);
        void _readCollectionBlock3000();
        void _readSGroupsBlock3000();
        void _readEndpoints3000(Scanner& scanner, std::vector<int>& endpoints);
        void _addHapticBond3000(int beg, int end, const std::vector<int>& endpoints, int type);
        void _preparePseudoAtomLabel(Array<char>& pseudo);
        void _readMultiString(Array<char>& str);
        // A V3000 value: up to the next blank, or in double quotes, inside which a doubled quote is one
        void _readStringInQuotes(Scanner& scanner, Array<char>* str);
        // A field of fixed columns without the blanks around it
        static std::string _readFixedField(Scanner& scanner, int width);
        // FIELDINFO: the field type in a letter and a blank before the units, as the columns of M  SDT; a value that
        // does not start so is the units alone, as earlier versions wrote it
        static void _readFieldInfo(const char* value, DataSGroup& dsg);
        void _init();
        void _appendQueryAtom(const char* atom_label, std::unique_ptr<QueryMolecule::Atom>& atom);
        void _fillSGroupsParentIndices();

        int _getElement(const char* buf);
        char* _strtrim(char* buf);

        static int _asc_cmp_cb(int& v1, int& v2, void* context);
        void _postLoad();
        void _buildStereocentersFromParity();
        bool _expandNucleotide(int nuc_atom_idx, int tg_idx, std::unordered_map<MonomerKey, int, pair_hash>& new_templates);
        int _insertTemplate(MonomersLib::value_type& nuc, std::unordered_map<MonomerKey, int, pair_hash>& new_templates);

        void _loadMolecule();

        Molecule* _mol;
        BaseMolecule* _bmol;
        QueryMolecule* _qmol;

    private:
        MolfileLoader(const MolfileLoader&); // no implicit copy
        MonomerTemplateLibrary* _monomer_library;
    };

} // namespace indigo

#ifdef _WIN32
#pragma warning(pop)
#endif

#endif
