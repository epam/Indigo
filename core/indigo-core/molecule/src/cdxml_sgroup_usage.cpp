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

#include "molecule/cdxml_sgroup_usage.h"

#include "base_c/defs.h"
#include "molecule/CDXConstants.h"
#include "molecule/molecule_sgroups.h"

using namespace indigo;

std::optional<int> CdxmlSGroupUsage::sgroupType(int bracket_usage)
{
    const Entry* entry = _find(bracket_usage);
    return entry != nullptr ? std::optional<int>(entry->sgroup_type) : std::nullopt;
}

std::optional<int> CdxmlSGroupUsage::sgroupSubtype(int bracket_usage)
{
    const Entry* entry = _find(bracket_usage);
    return entry != nullptr ? entry->sgroup_subtype : std::nullopt;
}

std::optional<int> CdxmlSGroupUsage::bracketUsage(const SGroup& sgroup)
{
    const int subtype = sgroup.sgroup_subtype.value_or(0);
    const Entry* entry = _find(sgroup.sgroup_type, subtype != 0 ? std::optional<int>(subtype) : std::nullopt);
    if (entry == nullptr)
        entry = _find(sgroup.sgroup_type, std::nullopt);
    return entry != nullptr ? std::optional<int>(entry->bracket_usage) : std::nullopt;
}

const std::vector<CdxmlSGroupUsage::Entry>& CdxmlSGroupUsage::_entries()
{
    static const std::vector<Entry> ENTRIES = {
        {kCDXBracketUsage_SRU, SGroup::SG_TYPE_SRU, std::nullopt},
        {kCDXBracketUsage_Copolymer, SGroup::SG_TYPE_COP, std::nullopt},
        {kCDXBracketUsage_CopolymerAlternating, SGroup::SG_TYPE_COP, SGroup::SG_SUBTYPE_ALT},
        {kCDXBracketUsage_CopolymerRandom, SGroup::SG_TYPE_COP, SGroup::SG_SUBTYPE_RAN},
        {kCDXBracketUsage_CopolymerBlock, SGroup::SG_TYPE_COP, SGroup::SG_SUBTYPE_BLO},
        {kCDXBracketUsage_Component, SGroup::SG_TYPE_COM, std::nullopt},
        {kCDXBracketUsage_MixtureUnordered, SGroup::SG_TYPE_MIX, std::nullopt},
        {kCDXBracketUsage_MixtureOrdered, SGroup::SG_TYPE_FOR, std::nullopt},
    };
    return ENTRIES;
}

const CdxmlSGroupUsage::Entry* CdxmlSGroupUsage::_find(int bracket_usage)
{
    for (const Entry& entry : _entries())
        if (entry.bracket_usage == bracket_usage)
            return &entry;
    return nullptr;
}

const CdxmlSGroupUsage::Entry* CdxmlSGroupUsage::_find(int sgroup_type, std::optional<int> sgroup_subtype)
{
    for (const Entry& entry : _entries())
        if (entry.sgroup_type == sgroup_type && entry.sgroup_subtype == sgroup_subtype)
            return &entry;
    return nullptr;
}
