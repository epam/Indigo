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

#include "molecule/cxsmiles_sgroup_parents.h"

#include <cctype>
#include <charconv>

#include "base_cpp/scanner.h"
#include "molecule/molecule_sgroups.h"
#include "molecule/smiles_loader.h"

using namespace indigo;

CxsmilesSGroupParents::CxsmilesSGroupParents(MoleculeSGroups& sgroups) : _sgroups(sgroups)
{
}

void CxsmilesSGroupParents::add(int sgroup_idx)
{
    _sgroup_by_number.push_back(sgroup_idx);
}

void CxsmilesSGroupParents::read(Scanner& scanner)
{
    do
    {
        const int parent = _readSGroup(scanner);
        if (scanner.lookNext() != ':')
            throw SmilesLoader::Error("colon expected after the parent in 'SgH'");
        do
        {
            scanner.skip(1);
            _sgroups.setParent(_readSGroup(scanner), parent);
        } while (scanner.lookNext() == '.');
        if (scanner.lookNext() == ',')
            scanner.skip(1);
    } while (std::isdigit(scanner.lookNext()));
}

void CxsmilesSGroupParents::checkCycles() const
{
    const std::vector<int> parents = _sgroups.resolveParents();
    if (_withoutCycles(parents) != parents)
        throw SmilesLoader::Error("'SgH' makes an S-group its own ancestor");
}

std::string CxsmilesSGroupParents::text() const
{
    static constexpr int NO_NUMBER = -1;
    const int count = static_cast<int>(_sgroup_by_number.size());
    std::vector<int> number_by_sgroup(_sgroups.end(), NO_NUMBER);
    for (int number = 0; number < count; ++number)
        number_by_sgroup[_sgroup_by_number[number]] = number;

    const std::vector<int> parents = _withoutCycles(
        _sgroups.nearestAncestors(_sgroups.resolveParents(), [&number_by_sgroup](int sgroup_idx) { return number_by_sgroup[sgroup_idx] != NO_NUMBER; }));

    std::vector<std::string> children(count);
    for (int number = 0; number < count; ++number)
    {
        const int parent = parents[_sgroup_by_number[number]];
        if (parent < 0)
            continue;
        std::string& siblings = children[number_by_sgroup[parent]];
        siblings += (siblings.empty() ? "" : ".") + std::to_string(number);
    }

    std::string field;
    for (int number = 0; number < count; ++number)
        if (!children[number].empty())
            field += (field.empty() ? "" : ",") + std::to_string(number) + ":" + children[number];
    return field;
}

int CxsmilesSGroupParents::_readSGroup(Scanner& scanner) const
{
    std::string digits;
    while (std::isdigit(scanner.lookNext()))
        digits += scanner.readChar();
    if (digits.empty())
        throw SmilesLoader::Error("S-group number expected in 'SgH'");

    int number = 0;
    const std::errc error = std::from_chars(digits.data(), digits.data() + digits.size(), number).ec;
    if (error != std::errc() || number >= static_cast<int>(_sgroup_by_number.size()))
        throw SmilesLoader::Error("'SgH' refers to S-group %s, which is not listed before it", digits.c_str());
    return _sgroup_by_number[number];
}

std::vector<int> CxsmilesSGroupParents::_withoutCycles(std::vector<int> parents) const
{
    const std::vector<int> tops = _sgroups.nearestAncestors(parents, [&parents](int sgroup_idx) { return parents[sgroup_idx] < 0; });
    for (int i = _sgroups.begin(); i != _sgroups.end(); i = _sgroups.next(i))
        if (tops[i] < 0)
            parents[i] = -1;
    return parents;
}
