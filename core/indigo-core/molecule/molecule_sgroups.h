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

#ifndef __molecule_sgroups__
#define __molecule_sgroups__

#include "base_cpp/array.h"
#include "base_cpp/nullable.h"
#include "base_cpp/obj_pool.h"
#include "base_cpp/ptr_reusable_pool.h"
#include "base_cpp/reusable.h"
#include "math/algebra.h"
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#ifdef _WIN32
#pragma warning(push)
#pragma warning(disable : 4251)
#endif

namespace indigo
{

    class BaseMolecule;

    enum class DisplayOption
    {
        Undefined = -1,
        Expanded = 0,
        Contracted = 1
    };

    class DLLEXPORT SGroup : public Reusable
    {
    public:
        enum
        {
            SG_TYPE_GEN = 0,
            SG_TYPE_DAT,
            SG_TYPE_SUP,
            SG_TYPE_SRU,
            SG_TYPE_MUL,
            SG_TYPE_MON,
            SG_TYPE_MER,
            SG_TYPE_COP,
            SG_TYPE_CRO,
            SG_TYPE_MOD,
            SG_TYPE_GRA,
            SG_TYPE_COM,
            SG_TYPE_MIX,
            SG_TYPE_FOR,
            SG_TYPE_ANY
        };

        enum
        {
            SG_SUBTYPE_ALT = 1,
            SG_SUBTYPE_RAN,
            SG_SUBTYPE_BLO
        };

        enum
        {
            HEAD_TO_HEAD = 1,
            HEAD_TO_TAIL,
            EITHER
        };

        enum
        {
            BRACKET_STYLE_SQUARE = 0,
            BRACKET_STYLE_ROUND,
            BRACKET_STYLE_CURLY
        };

        enum
        {
            SG_TYPE = 1,
            SG_CLASS,
            SG_LABEL,
            SG_DISPLAY_OPTION,
            SG_BRACKET_STYLE,
            SG_DATA,
            SG_DATA_NAME,
            SG_DATA_TYPE,
            SG_DATA_DESCRIPTION,
            SG_DATA_DISPLAY,
            SG_DATA_LOCATION,
            SG_DATA_TAG,
            SG_QUERY_CODE,
            SG_QUERY_OPER,
            SG_PARENT,
            SG_CHILD,
            SG_ATOMS,
            SG_BONDS
        };

        struct SgType
        {
            const int int_type;
            const char* str_type;
        };

        SGroup();
        virtual ~SGroup();

        // Reusable: restores the default-constructed state, so that a pooled slot can be handed out again.
        // An override resets the base part through SGroup::reuse().
        void reuse() override;

        // Initializing form used by the pool: resets through the virtual
        // reuse() (so a subclass restores its own defaults) and then applies
        // the requested type, which reuse() alone always sets back to GEN.
        void reuse(int sg_type);

        int sgroup_type;              // group type, represnted with STY in Molfile format
        Nullable<int> sgroup_subtype; // group subtype, represnted with SST in Molfile format
        int connectivity;             // repeat pattern of a polymer group, SCN in Molfile format (CONNECT in V3000); 0 = not set
        int component_order;          // order of a component, SNC in Molfile format (COMPNO in V3000); 0 = not numbered
        int index;                    // internal SGroup index; V3000 field 1, V2000 M STY sss. Used for cross-refs (PARENT, SPL).
        int ext_index;                // external SGroup index; V3000 field 3 (extindex), V2000 M SLB vvv. 0 = auto-assign per spec.
        Nullable<int> parent_group;   // parent group index; represented with PARENT in V3000, SPL in V2000
        Nullable<int> parent_idx;     // parent group array position; resolved from parent_group
        // TODO: leave only parent_idx

        Array<int> atoms;  // represented with SAL in Molfile format
        Array<int> xbonds; // crossing bonds, represented with XBONDS/SBL in Molfile format

        virtual const Array<int>& getBonds() const
        {
            return xbonds;
        }
        virtual Array<int>& getBonds()
        {
            return xbonds;
        }

        // The readers take only a positive order, so a writer asks no more than this.
        bool hasComponentOrder() const
        {
            return component_order != 0;
        }

        // One zero-length bracket means the group has none: loaders write such placeholders where a format has no
        // bracket coordinates
        bool hasBrackets() const;
        bool isZeroLengthBracket(int bracket_idx) const;

        bool holdsAtomsOrBonds() const;

        // A data S-group with neither atoms, bonds, crossing bonds nor a parent, as resolveParents finds it, holds data
        // of the whole molecule
        bool holdsMoleculeData(int parent) const;

        Array<char> label;                  // SMT in Molfile format (LABEL in V3000)
        Nullable<int> brk_style;            // represented with SBT in Molfile format
        Array<Vec2f[2]> brackets;           // represented with SDI in Molfile format
        Nullable<DisplayOption> contracted; // display option (-1 if undefined, 0 - expanded, 1 - contracted)

        static const char* typeToString(int sg_type);
        static int getType(const char* sg_type);
        static const char* subtypeToString(int sg_subtype);
        static int getSubtype(const char* sg_subtype);
        // An unset connectivity reads as either/unknown, the default of the Molfile format.
        static const char* connectivityToString(int connectivity);
        static int getConnectivity(const char* connectivity);
        static bool typeHasConnectivity(int sg_type);

    private:
        SGroup(const SGroup&);
        void _reset();
    };

    class DLLEXPORT DataSGroup : public SGroup
    {
    public:
        DataSGroup();
        ~DataSGroup() override;

        void reuse() override;

        Array<int> cbonds; // chemical bonds, represented with CBONDS/SBL in Molfile format

        const Array<int>& getBonds() const override
        {
            return cbonds;
        }
        Array<int>& getBonds() override
        {
            return cbonds;
        }

        Array<char> description;     // SDT in Molfile format (filed units or format)
        Array<char> name;            // SDT in Molfile format (field name)
        Array<char> type;            // SDT in Molfile format (field type)
        Array<char> querycode;       // SDT in Molfile format (query code)
        Array<char> queryoper;       // SDT in Molfile format (query operator)
        Array<char> data;            // SCD/SED in Molfile format (field data)
        Array<char> context;         // what the data belongs to, as the KET contract names it; no molfile field holds it
        Array<char> sa_natreplace;   // NATREPLACE (V3000 - 2017)
        Nullable<Vec2f> display_pos; // SDD in Molfile format
        bool detached;               // or attached
        bool relative;               // or absolute
        bool display_units;
        Nullable<int> num_chars; // number of characters
        int displayedChars() const
        {
            return num_chars.value_or(0); // 0 for all of them
        }
        Vec2f displayPosition() const
        {
            return display_pos.value_or(Vec2f(0, 0));
        }
        // A value has display information - the dataDisplayInformation of KET 2.1 - when its source said anything
        // about its display: a display record of a molfile, coordinates, (-1) or a tag of CXSMILES, a display key of
        // KET or attribute of CML, the API. Such a value always has a position; a writer writes the display of no
        // other value.
        bool hasDisplayInformation() const
        {
            return display_pos.has_value();
        }
        // The display flags of a value its source says nothing of, as KET and CML read it: detached, absolute
        void setDisplayDefaults();
        // Gives the value display information with the defaults of KET 2.1 - those flags, at (0, 0); a reader then sets
        // over them what its source says
        void setDisplayInformationDefaults();
        // Gives the value display information when it has none - a position at (0, 0) - and keeps its flags: the API
        // sets one field of the display at a time
        void ensureDisplayInformation();
        Nullable<int> dasp_pos;
        int daspPosition() const; // the first of the nine positions when none is set
        Nullable<char> tag;       // tag
        bool hasTag() const;      // a blank tag is none
        // The C string of a text of the group, empty for one that is not set: a cleared Array keeps its old buffer
        static const char* textOf(const Array<char>& text);
        static bool hasText(const Array<char>& text);
        // The text without the blanks around it
        static std::string_view trimmed(const char* text);
        static constexpr char mrv_implicit_h[] = "MRV_IMPLICIT_H";
        static constexpr char impl_prefix[] = "IMPL_H";
        static constexpr size_t impl_prefix_len = sizeof(impl_prefix) - 1;
        bool isMrv_implicit();
        void setMrv_implicit(int atom_idx, int hydrogens_count);

        // The values the molfile format allows in the fields of a data S-group (M  SDT, M  SDD, M  SED).
        // A blank text is a field that is not set. A reader rejects anything else with the reason declared next to
        // the check, after the value: "'QBETWEEN' is not a valid query operator".
        static bool isValidFieldType(const char* text); // F, N or T
        static constexpr const char* INVALID_FIELD_TYPE = "is not a valid field type";
        static bool isValidQueryType(const char* text); // IQ
        static constexpr const char* INVALID_QUERY_TYPE = "is not a valid query type";
        static bool isValidQueryOperator(const char* text); // =, <>, <, <=, >, >=, BETWEEN, CONTAINS or LIKE, any case
        static constexpr const char* INVALID_QUERY_OPERATOR = "is not a valid query operator";
        // The same values by the names KET gives them: the text of a molfile, trimmed, to its name, and a name, spelled
        // exactly, to the text the model keeps. nullptr for a text or a name outside the format; a blank type is TEXT
        // and a blank query type is DATA, while a blank operator has no name
        static const char* fieldTypeName(const char* text);     // FORMATTED, NUMERIC or TEXT
        static const char* fieldTypeText(const char* name);     // F, N or T
        static const char* queryTypeName(const char* text);     // DATA or QUERY
        static const char* queryTypeText(const char* name);     // blank or IQ
        static const char* queryOperatorName(const char* text); // EQUAL, NOT_EQUAL, LESS, LESS_OR_EQUAL, GREATER,
                                                                // GREATER_OR_EQUAL, BETWEEN, CONTAINS or LIKE
        static const char* queryOperatorText(const char* name);
        static constexpr int MAX_DISPLAYED_CHARS = 999; // three columns of M  SDD
        static bool isValidDisplayedChars(int count);   // 0 for all of them (ALL in a molfile), 1 to MAX_DISPLAYED_CHARS
        static constexpr const char* INVALID_DISPLAYED_CHARS = "is not a valid number of characters to display";
        static bool isValidDisplayCoordinate(double coordinate); // what F10.4 of M  SDD holds: -9999.9999 to 99999.9999
        static constexpr const char* INVALID_DISPLAY_COORDINATE = "is not a valid coordinate of the value";
        static std::string displayCoordinateText(double coordinate); // with the four decimals of F10.4: "-10000.0000"
        // display_pos keeps single precision: whether the four decimals of F10.4 survive it (1234.5678 does not)
        static bool keepsDisplayCoordinate(double coordinate);
        static constexpr const char* NOT_KEPT_DISPLAY_COORDINATE = "cannot be kept to four decimals";
        static bool isValidDaspPosition(int position); // 1 to 9
        static constexpr const char* INVALID_DASP_POSITION = "is not a valid DASP position";
        static bool isValidNumber(const char* text);
        static constexpr const char* INVALID_NUMBER = "is not a valid numeric value";
        // A writer's refusal of a value: the number of the group, the value, the reason
        static constexpr const char* REJECTED_FIELD_MESSAGE = "data S-group %d: '%s' %s";
        // The contexts KET gives the data, spelled exactly: Fragment, Multifragment, Bond, Atom or Group
        static bool isValidContext(const char* text);
        static constexpr const char* INVALID_CONTEXT = "is not a valid context";
        bool belongsToBond() const;

        // A NUMERIC field holding data rather than a query: each of its lines must be a number
        bool holdsNumbers() const;
        // The first line of the data that is not a number while the field holds numbers; an empty line is no value
        std::optional<std::string> lineNotANumber() const;

        // The atom a relative position is an offset from, -1 without atoms: the renderer then takes the offset from a corner
        // of a box it computes anew for every drawing, so such a position follows no atoms
        int originAtom() const
        {
            return atoms.size() > 0 ? atoms[0] : -1;
        }

        // The point the position stands at on the sheet; a relative position needs originAtom()
        template <typename AtomPosition>
        Vec2f displayPoint(AtomPosition atom_position) const
        {
            Vec2f point = display_pos.value();
            if (relative)
                point.add(atom_position(originAtom()));
            return point;
        }

        template <typename AtomPosition>
        void setDisplayPoint(Vec2f point, AtomPosition atom_position)
        {
            if (relative)
                point.sub(atom_position(originAtom()));
            display_pos.set(point);
        }

        template <typename Transform>
        void transformPosition(Transform transform)
        {
            if (!display_pos.has_value())
                return;
            Vec2f& position = display_pos.value();
            if (!relative)
            {
                transform(position);
                return;
            }
            // A move leaves an offset as it is, a scale scales it
            Vec2f origin(0.f, 0.f);
            transform(origin);
            transform(position);
            position.sub(origin);
        }

    private:
        DataSGroup(const DataSGroup&);
        void _reset();
    };

    class DLLEXPORT Superatom : public SGroup
    {
    public:
        Superatom();
        ~Superatom() override;

        void reuse() override;

        Array<char> sa_class;      // SCL in Molfile format
                                   // SDS in Molfile format
        Nullable<int> seqid;       // SEQID (V3000 - 2017)
        Array<char> sa_natreplace; // NATREPLACE (V3000 - 2017)

        bool unresolved;

        struct _AttachmentPoint : public Reusable
        {
            _AttachmentPoint() : aidx(-1), lvidx(-1)
            {
            }
            int aidx;
            int lvidx;
            Array<char> apid;

            // Restores the default-constructed state.
            void reuse() override
            {
                aidx = -1;
                lvidx = -1;
                apid.clear();
            }

            // An attachment point on `atom` with an empty (zero-terminated) id,
            // the shape every loader needs.
            void reuse(int atom)
            {
                reuse();
                aidx = atom;
                apid.push(0);
            }
        };
        PtrReusablePool<_AttachmentPoint> attachment_points; // SAP in Molfile format

        struct _BondConnection
        {
            int bond_idx;
            Vec2f bond_dir;
        };
        Array<_BondConnection> bond_connections; // SBV in Molfile format

        Nullable<Vec3f> display_position;

        // Where a picture shows the label of the contracted superatom: the stored position, or the middle of the atoms bonded
        // outside the superatom, or that of all its atoms
        Vec3f labelPosition(BaseMolecule& molecule) const;

    private:
        Superatom(const Superatom&);
        void _reset();
    };

    class DLLEXPORT RepeatingUnit : public SGroup
    {
    public:
        RepeatingUnit();
        ~RepeatingUnit() override;

        void reuse() override;

    private:
        RepeatingUnit(const RepeatingUnit&);
        void _reset();
    };

    class DLLEXPORT CopolymerGroup : public SGroup
    {
    public:
        CopolymerGroup();
        ~CopolymerGroup() override;

        void reuse() override;

    private:
        CopolymerGroup(const CopolymerGroup&);
        void _reset();
    };

    class DLLEXPORT MultipleGroup : public SGroup
    {
    public:
        MultipleGroup();
        ~MultipleGroup() override;

        void reuse() override;

        Array<int> parent_atoms;
        Nullable<int> multiplier;

    private:
        MultipleGroup(const MultipleGroup&);
        void _reset();
    };

    struct SGroupInfo
    {
        SGroup& sgroup;
        int sgroup_idx; // its position in MoleculeSGroups
        int new_index;
        int new_parent_index;
    };

    class Tree;
    class DLLEXPORT MoleculeSGroups
    {
    public:
        MoleculeSGroups();
        ~MoleculeSGroups();

        DECL_ERROR;

        int addSGroup(const char* sg_type);
        int addSGroup(int sg_type);

        // Factory for the C++ class that represents sg_type. Several sg_type
        // values map to the base SGroup class and are discriminated by the
        // sgroup_type field that addSGroup() stamps afterwards.
        static PtrReusablePool<SGroup>::Factory poolFactory(int sg_type);
        SGroup& getSGroup(int idx);
        SGroup& getSGroup(int idx, int sg_type);
        int getSGroupCount();
        int getSGroupCount(int sg_type);
        bool isPolimer();
        bool hasSGroup(int idx);

        void buildTree(Tree& tree);
        // The pool position of each group's parent, -1 for none; indexed by pool position, end() entries.
        // The parent is parent_idx, else the group whose index is parent_group, else - for inputs that
        // number no group - the group at the one-based pool position parent_group.
        std::vector<int> resolveParents();
        // Makes parent_idx the parent of a group, -1 none. A group that names its parent by number keeps doing so,
        // in the form resolveParents reads back: the parent's index, or its one-based pool position when it has none.
        void setParent(int sgroup_idx, int parent_idx);
        // The nearest ancestor of each group that is_wanted accepts, by the parents resolveParents gives: its parent, or
        // the nearest one of its parent; -1 when the chain ends or closes into a cycle first. Each chain is walked once.
        // A template, not std::function, for the reason given at transformPositions
        template <typename IsWanted>
        std::vector<int> nearestAncestors(const std::vector<int>& parents, IsWanted is_wanted)
        {
            constexpr int UNKNOWN = -2;
            constexpr int ON_PATH = -3;
            std::vector<int> nearest(parents.size(), UNKNOWN);
            std::vector<int> path;
            for (int i = begin(); i != end(); i = next(i))
            {
                int found = -1;
                for (int idx = i; nearest[idx] == UNKNOWN; idx = parents[idx])
                {
                    nearest[idx] = ON_PATH;
                    path.push_back(idx);
                    const int parent = parents[idx];
                    if (parent >= 0 && is_wanted(parent))
                    {
                        found = parent;
                        break;
                    }
                    if (parent < 0 || nearest[parent] == ON_PATH)
                        break;
                    if (nearest[parent] != UNKNOWN)
                    {
                        found = nearest[parent];
                        break;
                    }
                }
                // A wanted group whose chain comes back to it is on a cycle: it is not its own ancestor
                for (int idx : path)
                    nearest[idx] = found == idx ? -1 : found;
                path.clear();
            }
            return nearest;
        }
        std::vector<SGroupInfo> getOrderedSGroups();

        // The children of a removed group get no parent; with removeMovingChildrenToGrandparent, its own parent.
        void remove(int idx);
        void removeMovingChildrenToGrandparent(int sgroup_idx);
        // The same for each of the groups, with one search of the parents: a group left gets its nearest ancestor left
        void removeMovingChildrenToAncestors(const std::vector<int>& sgroup_idxs);
        void moveChildrenToGrandparent(int sgroup_idx);
        void clear();
        void clear(int sg_type);

        int begin();
        int end();
        int next(int i);

        // A template, not std::function: this header reaches the Postgres cartridge, where postgres.h defines bind as a
        // macro on Windows and <functional> no longer compiles
        template <typename Transform>
        void transformPositions(Transform transform)
        {
            for (int i = begin(); i != end(); i = next(i))
            {
                SGroup& sgroup = getSGroup(i);
                Array<Vec2f[2]>& brackets = sgroup.brackets;
                for (int j = 0; j < brackets.size(); ++j)
                {
                    // Placeholders stay as loaders wrote them: some savers write them out as they are
                    if (sgroup.isZeroLengthBracket(j))
                        continue;
                    transform(brackets[j][0]);
                    transform(brackets[j][1]);
                }
                if (sgroup.sgroup_type == SGroup::SG_TYPE_DAT)
                    static_cast<DataSGroup&>(sgroup).transformPosition(transform);
            }
        }

        enum PropertyTypes
        {
            PROPERTY_INT,
            PROPERTY_BOOL,
            PROPERTY_STRING,
            PROPERTY_INT_ARRAY
        };
        static void parseCondition(const char* property, const char* value, int& s_property, int& s_type, int& s_int, Array<int>& s_indices);

        void findSGroups(const char* property, const char* value, Array<int>& sgs);
        void findSGroups(int property, int value, Array<int>& sgs);
        void findSGroups(int property, const char* value, Array<int>& sgs);
        void findSGroups(int property, Array<int>& value, Array<int>& sgs);

        void registerUnfoldedHydrogen(int idx, int new_h_idx);
        int findSGroupById(int id);

    protected:
        PtrReusablePool<SGroup> _sgroups;

    private:
        bool _cmpIndices(Array<int>& t_inds, Array<int>& q_inds);
        static bool _isDataOfBond(const SGroup& sgroup);
        // The groups whose resolved parent is the group at sgroup_idx. A structure in which no group names a parent
        // costs one pass and no allocation: removing many groups is quadratic in the number of groups either way.
        std::vector<int> _childrenOf(int sgroup_idx);
    };

} // namespace indigo

#ifdef _WIN32
#pragma warning(pop)
#endif

#endif
