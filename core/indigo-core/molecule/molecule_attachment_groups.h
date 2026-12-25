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

#ifndef __molecule_attachment_groups__
#define __molecule_attachment_groups__

#include <vector>

#include "base_cpp/array.h"
#include "base_cpp/exception.h"
#include "base_cpp/ptr_reusable_pool.h"
#include "base_cpp/reusable.h"
#include "math/algebra.h"

#ifdef _WIN32
#pragma warning(push)
#pragma warning(disable : 4251)
#endif

// The attachment groups behind haptic bonds: feature #3233, model #3837.
// The bonds themselves live in MoleculeHapticBonds, one level up.

namespace indigo
{
    // A set of atoms acting as one collective endpoint of a haptic bond.
    // Not a graph vertex: never appears in vertices()/edges().
    // No stored position: derive it from the member atoms.
    class DLLEXPORT AttachmentGroup : public Reusable
    {
    public:
        DECL_ERROR;

        AttachmentGroup();
        ~AttachmentGroup() override;

        AttachmentGroup(const AttachmentGroup&) = delete;
        AttachmentGroup& operator=(const AttachmentGroup&) = delete;

        // Reusable: restore the default-constructed state, keeping the buffers.
        void reuse() override;

        // Member atoms, in insertion order and without duplicates.
        const std::vector<int>& atoms() const
        {
            return _atoms;
        }
        bool hasAtom(int atom) const;
        void addAtom(int atom);
        void setAtoms(const std::vector<int>& atoms);

        // Renumbers member atoms through `atom_mapping`, where -1 means the atom
        // is gone. Returns false if any member is gone — the caller must then drop
        // the whole group, never a truncated one.
        bool remapAtoms(const Array<int>& atom_mapping);

        // The atom that ends a V3000 ENDPTS record together with the group, so that
        // the saver writes the pair back as one record: the star of a variable
        // attachment (ATTACH=ANY), or the ordinary end of a record with no star. -1
        // for a haptic group, whose centroid takes the place of the star the loader
        // absorbs, and for a group from KET. Not a member of the group - a group whose
        // anchor is gone stays a group, and the saver puts a fresh star at its centre.
        int anchorAtom() const
        {
            return _anchor_atom;
        }
        void setAnchorAtom(int atom)
        {
            _anchor_atom = atom;
        }

        // Renumbers the anchor through `atom_mapping`; the anchor simply goes away
        // when its atom does, which is why this is not part of remapAtoms() and
        // never makes the caller drop the group.
        void remapAnchorAtom(const Array<int>& atom_mapping);

        // The charge and the radical of the pi-system as a whole. They are the
        // group's own, independent of the charges of its atoms; only delocalisation and
        // localisation move a charge or a radical between the atoms and the group
        // (MoleculeDelocalizer), nothing else does. The radical is encoded as for atoms: 0 for none, then
        // RADICAL_SINGLET, RADICAL_DOUBLET, RADICAL_TRIPLET; setRadical() throws on
        // anything else.
        int charge() const
        {
            return _charge;
        }
        void setCharge(int charge)
        {
            _charge = charge;
        }
        int radical() const
        {
            return _radical;
        }
        void setRadical(int radical);

        // What setRadical() accepts, and the same four values spelled for the message
        // of whoever rejects a radical before it gets here.
        static bool isValidRadical(int radical);
        static const char* const VALID_RADICALS;

        // The point the group acts from: the centroid of the positions given. Takes
        // points rather than a molecule because the render, the layout and the
        // savers each hold them in their own coordinates; the molecule-coordinate
        // form is BaseMolecule::attachmentGroupCentre().
        template <typename Vec>
        static Vec centreOf(const std::vector<Vec>& positions)
        {
            Vec centre;
            if (positions.empty())
                return centre;

            for (const Vec& position : positions)
                centre.add(position);
            centre.scale(1.0f / positions.size());
            return centre;
        }

    private:
        void _reset(); // the one place the fields are listed; not virtual — called from the constructor

        std::vector<int> _atoms;
        int _anchor_atom;
        int _charge;
        int _radical;
    };

    // The attachment groups of one molecule.
    // Knows nothing of the haptic bonds that address its groups by index, so every
    // operation that drops or renumbers a group reports that through an out-param
    // and leaves propagating it to BaseMolecule.
    class DLLEXPORT MoleculeAttachmentGroups
    {
    public:
        DECL_ERROR;

        MoleculeAttachmentGroups();
        ~MoleculeAttachmentGroups();

        MoleculeAttachmentGroups(const MoleculeAttachmentGroups&) = delete;
        MoleculeAttachmentGroups& operator=(const MoleculeAttachmentGroups&) = delete;

        int addGroup();

        AttachmentGroup& group(int idx);
        const AttachmentGroup& group(int idx) const;

        bool hasGroup(int idx) const;
        int groupCount() const;

        // Whether any group holds the atom. Reads every group: a caller asking about many atoms takes an
        // AttachmentGroupsOfAtoms once instead.
        bool holdsAtom(int atom_idx) const;

    private:
        friend class BaseMolecule;
        // Indices of the other groups are unaffected — callers hold group indices
        // across such calls.
        void removeGroup(int idx);

    public:
        // Takes the mapping BaseMolecule::removeAtoms builds (-1 = removed). A group
        // that loses a member is dropped whole, never truncated; `removed_groups`
        // receives the indices of those dropped.
        void onAtomsRemoved(const Array<int>& atom_mapping, Array<int>& removed_groups);

        // Index walk over the live groups, mirroring the pool: end() is one
        // past the last slot, not the number of groups.
        int begin() const;
        int next(int idx) const;
        int end() const;

        void clear();
        bool isEmpty() const;

        // Copies the groups of `other` that survive `atom_mapping` (-1 = dropped),
        // under the same all-or-nothing rule as remapAtoms(). `group_mapping`
        // receives, per source group index, the index it got here or -1.
        void mergeWithSubmolecule(const MoleculeAttachmentGroups& other, const Array<int>& atom_mapping, Array<int>& group_mapping);

    private:
        void _checkGroup(int idx) const;

        PtrReusablePool<AttachmentGroup> _groups;
    };

    // The groups each atom is in, taken once, so that the group holding a set of atoms is found in time linear in the
    // set. A snapshot: an edit of the groups invalidates it.
    class DLLEXPORT AttachmentGroupsOfAtoms
    {
    public:
        AttachmentGroupsOfAtoms(const MoleculeAttachmentGroups& groups, int vertex_end);

        // The first group, in index order, that holds every one of the atoms; -1 when none does or there are no atoms.
        // Only the groups of the first atom can, so a set costs its atoms times the groups of its first atom times the
        // logarithm of the groups of an atom.
        int groupHoldingAll(const std::vector<int>& atoms) const;

    private:
        std::vector<std::vector<int>> _groups_of_atom; // ascending: the groups are taken in index order
    };

} // namespace indigo

#ifdef _WIN32
#pragma warning(pop)
#endif

#endif
