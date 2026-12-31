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

#ifndef __molecule_h__
#define __molecule_h__

#include <memory>

#include "molecule/base_molecule.h"
#include "molecule/dative_model.h"
#include "molecule/molecule_sgroups.h"
#include "molecule/valence_model.h"

#ifdef _WIN32
#pragma warning(push)
#pragma warning(disable : 4251)
#endif

namespace indigo
{

    class DLLEXPORT Molecule : public BaseMolecule
    {
    public:
        Molecule();
        Molecule& asMolecule() override;

        void clear() override;

        BaseMolecule* neu() const override;

        // Factory for a molecule-pool slot holding a plain Molecule.
        static PtrReusablePool<BaseMolecule>::Factory poolFactory();

        int addAtom(int label) override;
        int resetAtom(int idx, int label);

        void setPseudoAtom(int idx, const char* text);

        bool isTemplateAtom(int idx) const override;
        int getTemplateAtomOccurrence(int idx) const override;
        virtual int addTemplateAtom(const char* text) override;
        void setTemplateAtom(int idx, const char* text);

        int addBond(int beg, int end, int order) override;
        int addBond_Silent(int beg, int end, int order) override;

        void setAtomCharge(int idx, int charge);
        void setAtomCharge_Silent(int idx, int charge);
        void setAtomIsotope(int idx, int isotope);
        void setAtomRadical(int idx, int radical);
        void setValence(int idx, int valence);
        void setExplicitValence(int idx, int valence) override;
        void resetExplicitValence(int idx);
        bool isExplicitValenceSet(int idx);
        // The explicit valence that was given to the atom, or -1: not one that follows from a set hydrogen count, and
        // not once a removed neighbour has made it unknown.
        int getGivenValence(int idx);

        void setImplicitH(int idx, int impl_h) override;
        bool isImplicitHSet(int idx);
        // The hydrogen count that was set, or -1: also once a removed neighbour has made it unknown.
        int getImplicitHIfSet(int idx);
        // Sets the count as a property of the atom, as the implicit hydrogen count of KET is one: where a reader would
        // work out another count, KET gets it as a count, also when it has changed since, as with explicit hydrogens.
        // For a count set by setImplicitH KET gets the valence that follows from it.
        void setImplicitHProperty(int idx, int impl_h);
        bool isImplicitHProperty(int idx);

        // Set bond order method.
        // If keep_connectivity is false then connectivity to bond ends
        // will be recalculated. Connectivity should be kept only when bond order
        // is changed to/from aromatic.
        void setBondOrder(int idx, int order, bool keep_connectivity = false);

        void setBondOrder_Silent(int idx, int order);

        int getAtomNumber(int idx) override;
        int getAtomCharge(int idx) override;
        int getAtomIsotope(int idx) override;
        int getAtomRadical(int idx) override;
        // Radical state as stored on the atom, or 0 when none was set.
        // Unlike getAtomRadical(), this never falls back to getAtomValence() to infer a
        // value, so it is safe to call from inside the valence computation itself.
        int getStoredRadical(int idx) const;
        int getBondOrder(int idx) const override;
        int getBondTopology(int idx) override;
        int getAtomAromaticity(int idx) override;
        int getExplicitValence(int idx) override;
        int getAtomValence(int idx) override;
        int getAtomSubstCount(int idx) override;
        int getAtomRingBondsCount(int idx) override;
        int getAtomConnectivity(int idx) override;

        int getAtomMaxH(int idx) override;
        int getAtomMinH(int idx) override;
        int getAtomTotalH(int idx) override;

        bool isPseudoAtom(int idx) override;
        const char* getPseudoAtom(int idx) override;

        bool isRSite(int atom_idx) override;
        dword getRSiteBits(int atom_idx) override;
        void allowRGroupOnRSite(int atom_idx, int rg_idx) override;
        void setRSiteBits(int atom_idx, int bits);

        bool bondStereoCare(int idx) override;

        bool aromatize(const AromaticityOptions& options) override;
        bool dearomatize(const AromaticityOptions& options) override;

        int getImplicitH(int idx, bool impl_h_no_throw) override;
        int getImplicitH(int idx);
        int getImplicitH_NoThrow(int idx, int fallback);
        int calcImplicitHForConnectivity(int idx, int conn);

        int getAtomConnectivity_noImplH(int idx);
        int getAtomConnectivity_NoThrow(int idx, int fallback);
        int calcAtomConnectivity_noImplH(int idx);
        void calcAromaticAtomConnectivity(int idx, int& n_arom, int& min_conn);
        bool isSaturatedAtom(int idx) override;

        int totalHydrogensCount();

        bool atomNumberBelongs(int idx, const int* numbers, int count) override;
        bool possibleAtomNumber(int idx, int number) override;
        bool possibleAtomNumberAndCharge(int idx, int number, int charge) override;
        bool possibleAtomNumberAndIsotope(int idx, int number, int isotope) override;
        bool possibleAtomIsotope(int idx, int isotope) override;
        bool possibleAtomCharge(int idx, int charge) override;
        void getAtomDescription(int idx, Array<char>& description) override;
        void getBondDescription(int idx, Array<char>& description) override;
        bool possibleBondOrder(int idx, int order) override;

        int getVacantPiOrbitals(int atom_idx, int* lonepairs_out);
        int getVacantPiOrbitals(int atom_idx, int conn, int* lonepairs_out);

        static int matchAtomsCmp(Graph& g1, Graph& g2, int idx1, int idx2, void* userdata);

        static void saveBondOrders(Molecule& mol, Array<int>& orders);
        static void loadBondOrders(Molecule& mol, Array<int>& orders);

        void invalidateHCounters();

        static void checkForConsistency(Molecule& mol);

        static bool shouldWriteHCount(Molecule& mol, int idx);
        static bool shouldWriteHCountEx(Molecule& mol, int idx, int h_to_ignore);

        // Whether the set hydrogen count of an aromatic atom differs from the count its degree tells,
        // `ignored_neighbours` of its neighbours left out: a count a saver has to write, as a reader of an aromatic
        // system without a Kekule structure, such as a delocalised pi system, has only the degree. Asked of an uncharged
        // carbon or oxygen without a radical and of an atom of another element in an attachment group; false otherwise.
        bool aromaticHCountDiffersFromDegree(int idx, int ignored_neighbours = 0);

        bool isAromatized();

        bool getIgnoreBadValenceFlag();
        void setIgnoreBadValenceFlag(bool flag);

        ValenceMode getValenceMode() const;
        void setValenceMode(ValenceMode mode);

        // Check
        bool isNitrogenV5(int atom_index);
        bool isNitrogenV5ForConnectivity(int atom_index, int conn);

        void invalidateAtom(int index, int mask) override;

        bool standardize(const StandardizeOptions& options);

        bool ionize(float ph, float ph_toll, const IonizeOptions& options);

        bool isPossibleFischerProjection(const char* options);

        // Where the explicit valence of an atom comes from; NONE is the zero of a new atom.
        enum class ExplicitValence
        {
            NONE,
            GIVEN,
            FROM_H_COUNT
        };

        // The getters of valence, hydrogens and radical store what they calculate. This puts back what the atom had stored
        // before, so that measuring an atom leaves the molecule as it was
        class ValenceKeeper
        {
        public:
            ValenceKeeper(Molecule& molecule, int atom_idx);
            ~ValenceKeeper();
            ValenceKeeper(const ValenceKeeper&) = delete;
            ValenceKeeper& operator=(const ValenceKeeper&) = delete;

        private:
            static int _stored(const Array<int>& values, int atom_idx);
            static void _restore(Array<int>& values, int atom_idx, int value);

            Molecule& _molecule;
            const int _atom_idx;
            const int _implicit_h;
            const int _valence;
            const int _radical;
            const ExplicitValence _explicit_valence;
        };

    protected:
        struct _Atom
        {
            int number;
            ExplicitValence explicit_valence;
            bool explicit_impl_h;
            bool impl_h_property;
            int isotope;
            int charge;
            int pseudoatom_value_idx; // if number == ELEM_PSEUDO, this is the corresponding
                                      // index from _pseudo_atom_values
            int rgroup_bits;          // if number == ELEM_RSITE, these are 32 bits, each allowing
                                      // an r-group with corresponding number to go for this atom.
                                      // Simple 'R' atoms have this field equal to zero.
            int template_occur_idx;   // if number == ELEM_TEMPLATE, this is the corresponding
                                      // index from _template_occurrences
        };

        Array<_Atom> _atoms;
        Array<int> _bond_orders;
        Array<int> _connectivity; // implicit H not included
        Array<int> _aromaticity;
        Array<int> _implicit_h;
        Array<int> _total_h;
        Array<int> _valence;
        Array<int> _radicals;

        StringPool _pseudo_atom_values;

        bool _aromatized;

        bool _ignore_bad_valence;

        ValenceMode _valence_mode;

        void _mergeWithSubmolecule(BaseMolecule& bmol, const Array<int>& vertices, const Array<int>* edges, const Array<int>& mapping, int skip_flags) override;

        void _flipBond(int atom_parent, int atom_from, int atom_to) override;
        void _removeAtoms(const Array<int>& indices, const int* mapping) override;

        // If 'validate' is true then vertex connectivity and implicit hydrogens
        // are calculates and stored. If 'validate' is false then connectivity
        // information is cleared.
        void _validateVertexConnectivity(int idx, bool validate);

        void _invalidateVertexCache(int idx);

    private:
        int _getImplicitHForConnectivity(int idx, int conn, bool use_cache);

        // The hydrogens of an aromatic atom told by its degree alone, R-group attachment points included and
        // `ignored_neighbours` left out. Negative when the degree does not tell them.
        int _aromaticImplicitHByDegree(int idx, int ignored_neighbours);

        // Dative-bond model of this molecule (ticket #3617), built on the first query and
        // reused until the molecule is edited. Returns nullptr when the model does not
        // apply: the molecule has no dative bonds, or the model is currently being built
        // (building it consults the molecule, so re-entrant queries must see no model).
        const DativeModel* _dativeModel();

        // Whether this particular atom carries a dative bond. Costs O(degree), where
        // asking the model whether the molecule has any costs O(edges) -- and the answer
        // is what both #3617 integration points actually need.
        bool _atomHasDativeBond(int idx) const;

        // Requirement 7 of #3617: the implicit hydrogens implied by this atom's dative
        // bonds. Returns false for every atom the dative model does not describe, which
        // is what leaves the existing calculation in charge of all of them.
        bool _getDativeImplicitH(int idx, int& impl_h);

        // Requirement 6 of #3617: an atom carrying more dative bonds than its electron
        // and orbital counts allow is a valence error. Does nothing for atoms without
        // dative bonds, which is what keeps every other molecule bit-identical.
        void _checkDativeValence(int idx);

        std::unique_ptr<DativeModel> _dative_model; // null when the molecule has no dative bonds
        int _dative_model_revision;                 // edit revision _dative_model was built for; -1 = never built
        bool _dative_model_building;
    };

} // namespace indigo

#ifdef _WIN32
#pragma warning(pop)
#endif

#endif
