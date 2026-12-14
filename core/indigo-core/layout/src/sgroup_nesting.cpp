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

#include "layout/sgroup_nesting.h"

#include <algorithm>

#include "molecule/base_molecule.h"

using namespace indigo;

SGroupNesting::SGroupNesting(BaseMolecule& molecule) : _molecule(molecule)
{
    for (int i = molecule.sgroups.begin(); i != molecule.sgroups.end(); i = molecule.sgroups.next(i))
    {
        const SGroup& sgroup = molecule.sgroups.getSGroup(i);
        // A group without atoms would be nested in every other one
        if (sgroup.atoms.size() == 0)
            continue;
        if (isBracketed(sgroup.sgroup_type))
            _bracketed.push_back(i);
        if (isBracketed(sgroup.sgroup_type) || sgroup.sgroup_type == SGroup::SG_TYPE_MUL)
            _parents[i] = -1;
    }
    const std::vector<int> stored_parents = molecule.sgroups.resolveParents();
    for (auto& [sgroup_idx, parent] : _parents)
        parent = _findParent(sgroup_idx, stored_parents[sgroup_idx]);
    // Parents read from a file can form a loop: it is cut where it is found
    for (auto& [sgroup_idx, parent] : _parents)
        if (_depth(sgroup_idx) >= static_cast<int>(_parents.size()))
            parent = -1;

    std::stable_sort(_bracketed.begin(), _bracketed.end(), [this](int a, int b) { return _depth(a) > _depth(b); });
}

bool SGroupNesting::isBracketed(int sgroup_type)
{
    switch (sgroup_type)
    {
    case SGroup::SG_TYPE_SRU:
    case SGroup::SG_TYPE_COP:
    case SGroup::SG_TYPE_COM:
    case SGroup::SG_TYPE_MIX:
    case SGroup::SG_TYPE_FOR:
    case SGroup::SG_TYPE_GEN:
    case SGroup::SG_TYPE_MON:
    case SGroup::SG_TYPE_MER:
    case SGroup::SG_TYPE_CRO:
    case SGroup::SG_TYPE_MOD:
    case SGroup::SG_TYPE_GRA:
    case SGroup::SG_TYPE_ANY:
        return true;
    default:
        return false;
    }
}

const std::vector<int>& SGroupNesting::bracketedDeepestFirst() const
{
    return _bracketed;
}

std::vector<int> SGroupNesting::children(int sgroup_idx) const
{
    std::vector<int> found;
    for (const auto& [child, parent] : _parents)
        if (parent == sgroup_idx)
            found.push_back(child);
    return found;
}

// The parent the structure names (MoleculeSGroups::resolveParents), if it is a bracketed group around this one.
// Otherwise the smallest bracketed group strictly containing its atoms.
int SGroupNesting::_findParent(int sgroup_idx, int stored_parent) const
{
    MoleculeSGroups& sgroups = _molecule.sgroups;
    const SGroup& sgroup = sgroups.getSGroup(sgroup_idx);
    std::vector<int> atoms(sgroup.atoms.begin(), sgroup.atoms.end());
    std::sort(atoms.begin(), atoms.end());

    if (stored_parent >= 0 && stored_parent != sgroup_idx && isBracketed(sgroups.getSGroup(stored_parent).sgroup_type) && _contains(stored_parent, atoms))
        return stored_parent;

    int smallest = -1;
    for (int other_idx : _bracketed)
    {
        const SGroup& other = sgroups.getSGroup(other_idx);
        if (other_idx == sgroup_idx || other.atoms.size() <= sgroup.atoms.size())
            continue;
        if (smallest >= 0 && other.atoms.size() >= sgroups.getSGroup(smallest).atoms.size())
            continue;
        if (_contains(other_idx, atoms))
            smallest = other_idx;
    }
    return smallest;
}

bool SGroupNesting::_contains(int sgroup_idx, const std::vector<int>& sorted_atoms) const
{
    const SGroup& sgroup = _molecule.sgroups.getSGroup(sgroup_idx);
    std::vector<int> group_atoms(sgroup.atoms.begin(), sgroup.atoms.end());
    std::sort(group_atoms.begin(), group_atoms.end());
    return std::includes(group_atoms.begin(), group_atoms.end(), sorted_atoms.begin(), sorted_atoms.end());
}

int SGroupNesting::_depth(int sgroup_idx) const
{
    int depth = 0;
    for (int parent = _parents.at(sgroup_idx); parent >= 0 && depth < static_cast<int>(_parents.size()); parent = _parents.at(parent))
        depth++;
    return depth;
}
