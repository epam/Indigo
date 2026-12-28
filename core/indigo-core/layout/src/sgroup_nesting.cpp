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
#include <iterator>

#include "molecule/base_molecule.h"

using namespace indigo;

SGroupNesting::SGroupNesting(BaseMolecule& molecule) : _molecule(molecule)
{
    MoleculeSGroups& sgroups = molecule.sgroups;
    std::vector<int> smallest_first;
    _sortedAtoms.resize(sgroups.end());
    _parents.assign(sgroups.end(), -1);
    _children.resize(sgroups.end());
    for (int i = sgroups.begin(); i != sgroups.end(); i = sgroups.next(i))
    {
        const SGroup& sgroup = sgroups.getSGroup(i);
        // A group without atoms would be nested in every other one
        if (sgroup.atoms.size() == 0)
            continue;
        const bool bracketed = isBracketed(sgroup.sgroup_type);
        if (!bracketed && sgroup.sgroup_type != SGroup::SG_TYPE_MUL)
            continue;
        _nested.push_back(i);
        std::vector<int>& atoms = _sortedAtoms[i];
        atoms.assign(sgroup.atoms.begin(), sgroup.atoms.end());
        std::sort(atoms.begin(), atoms.end());
        atoms.erase(std::unique(atoms.begin(), atoms.end()), atoms.end());
        if (bracketed)
            smallest_first.push_back(i);
    }
    std::stable_sort(smallest_first.begin(), smallest_first.end(), [this](int a, int b) { return _sortedAtoms[a].size() < _sortedAtoms[b].size(); });
    for (int sgroup_idx : smallest_first)
        for (int atom : _sortedAtoms[sgroup_idx])
            _bracketedByAtom[atom].push_back(sgroup_idx);

    const std::vector<int> stored_parents = sgroups.resolveParents();
    for (int sgroup_idx : _nested)
        _parents[sgroup_idx] = _findParent(sgroup_idx, stored_parents[sgroup_idx]);
    _cutLoops();
    for (int sgroup_idx : _nested)
        if (_parents[sgroup_idx] >= 0)
            _children[_parents[sgroup_idx]].push_back(sgroup_idx);

    std::vector<int> level_by_level;
    std::copy_if(_nested.begin(), _nested.end(), std::back_inserter(level_by_level), [this](int sgroup_idx) { return _parents[sgroup_idx] < 0; });
    for (size_t i = 0; i < level_by_level.size(); ++i)
    {
        const std::vector<int>& children = _children[level_by_level[i]];
        level_by_level.insert(level_by_level.end(), children.begin(), children.end());
    }
    std::copy_if(level_by_level.rbegin(), level_by_level.rend(), std::back_inserter(_bracketed),
                 [&sgroups](int sgroup_idx) { return isBracketed(sgroups.getSGroup(sgroup_idx).sgroup_type); });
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

const std::vector<int>& SGroupNesting::children(int sgroup_idx) const
{
    return _children.at(sgroup_idx);
}

// The parent the structure names (MoleculeSGroups::resolveParents), if it is a bracketed group around this one.
// Otherwise the smallest bracketed group strictly containing its atoms.
int SGroupNesting::_findParent(int sgroup_idx, int stored_parent) const
{
    MoleculeSGroups& sgroups = _molecule.sgroups;
    const std::vector<int>& atoms = _sortedAtoms[sgroup_idx];

    if (stored_parent >= 0 && stored_parent != sgroup_idx && isBracketed(sgroups.getSGroup(stored_parent).sgroup_type) && _contains(stored_parent, atoms))
        return stored_parent;

    const std::vector<int>* fewest = nullptr;
    for (int atom : atoms)
    {
        const auto holding = _bracketedByAtom.find(atom);
        if (holding == _bracketedByAtom.end())
            return -1;
        if (fewest == nullptr || holding->second.size() < fewest->size())
            fewest = &holding->second;
    }
    const auto larger =
        std::upper_bound(fewest->begin(), fewest->end(), atoms.size(), [this](size_t size, int other_idx) { return size < _sortedAtoms[other_idx].size(); });
    const auto parent = std::find_if(larger, fewest->end(), [this, &atoms](int other_idx) { return _contains(other_idx, atoms); });
    return parent == fewest->end() ? -1 : *parent;
}

bool SGroupNesting::_contains(int sgroup_idx, const std::vector<int>& sorted_atoms) const
{
    const std::vector<int>& group_atoms = _sortedAtoms[sgroup_idx];
    const auto first = std::lower_bound(group_atoms.begin(), group_atoms.end(), sorted_atoms.front());
    const auto last = std::upper_bound(first, group_atoms.end(), sorted_atoms.back());
    return std::includes(first, last, sorted_atoms.begin(), sorted_atoms.end());
}

void SGroupNesting::_cutLoops()
{
    std::vector<int> walked_from(_parents.size(), -1);
    for (int sgroup_idx : _nested)
    {
        int ancestor = sgroup_idx;
        for (; ancestor >= 0 && walked_from[ancestor] < 0; ancestor = _parents[ancestor])
            walked_from[ancestor] = sgroup_idx;
        if (ancestor >= 0 && walked_from[ancestor] == sgroup_idx)
            _parents[ancestor] = -1;
    }
}
