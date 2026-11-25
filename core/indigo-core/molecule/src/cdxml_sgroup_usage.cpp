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

#include "molecule/molecule_cdxml_loader.h"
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

const CdxmlSGroupUsage::Entry* CdxmlSGroupUsage::_find(int bracket_usage)
{
    static const Entry ENTRIES[] = {
        {kCDXBracketUsage_SRU, SGroup::SG_TYPE_SRU, std::nullopt},
        {kCDXBracketUsage_Copolymer, SGroup::SG_TYPE_COP, std::nullopt},
        {kCDXBracketUsage_CopolymerAlternating, SGroup::SG_TYPE_COP, SGroup::SG_SUBTYPE_ALT},
        {kCDXBracketUsage_CopolymerRandom, SGroup::SG_TYPE_COP, SGroup::SG_SUBTYPE_RAN},
        {kCDXBracketUsage_CopolymerBlock, SGroup::SG_TYPE_COP, SGroup::SG_SUBTYPE_BLO},
        {kCDXBracketUsage_Component, SGroup::SG_TYPE_COM, std::nullopt},
        {kCDXBracketUsage_MixtureUnordered, SGroup::SG_TYPE_MIX, std::nullopt},
        {kCDXBracketUsage_MixtureOrdered, SGroup::SG_TYPE_FOR, std::nullopt},
    };

    for (const Entry& entry : ENTRIES)
        if (entry.bracket_usage == bracket_usage)
            return &entry;
    return nullptr;
}
