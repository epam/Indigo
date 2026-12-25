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

#include "molecule/cxsmiles_sgroup_keyword.h"

#include <cstring>

#include "molecule/molecule_sgroups.h"

using namespace indigo;

std::optional<int> CxsmilesSGroupKeyword::sgroupType(const char* keyword)
{
    const Entry* entry = _find(keyword);
    return entry != nullptr ? std::optional<int>(entry->sgroup_type) : std::nullopt;
}

std::optional<int> CxsmilesSGroupKeyword::sgroupSubtype(const char* keyword)
{
    const Entry* entry = _find(keyword);
    return entry != nullptr ? entry->sgroup_subtype : std::nullopt;
}

std::optional<const char*> CxsmilesSGroupKeyword::keyword(const SGroup& sgroup)
{
    const int subtype = sgroup.sgroup_subtype.value_or(0);
    const Entry* entry = _find(sgroup.sgroup_type, subtype != 0 ? std::optional<int>(subtype) : std::nullopt);
    if (entry == nullptr)
        entry = _find(sgroup.sgroup_type, std::nullopt);
    return entry != nullptr ? std::optional<const char*>(entry->keyword) : std::nullopt;
}

const std::vector<CxsmilesSGroupKeyword::Entry>& CxsmilesSGroupKeyword::_entries()
{
    static const std::vector<Entry> ENTRIES = {
        {"n", SGroup::SG_TYPE_SRU, std::nullopt},
        {"mon", SGroup::SG_TYPE_MON, std::nullopt},
        {"mer", SGroup::SG_TYPE_MER, std::nullopt},
        {"co", SGroup::SG_TYPE_COP, std::nullopt},
        {"alt", SGroup::SG_TYPE_COP, SGroup::SG_SUBTYPE_ALT},
        {"ran", SGroup::SG_TYPE_COP, SGroup::SG_SUBTYPE_RAN},
        {"blk", SGroup::SG_TYPE_COP, SGroup::SG_SUBTYPE_BLO},
        {"xl", SGroup::SG_TYPE_CRO, std::nullopt},
        {"mod", SGroup::SG_TYPE_MOD, std::nullopt},
        {"grf", SGroup::SG_TYPE_GRA, std::nullopt},
        {"any", SGroup::SG_TYPE_ANY, std::nullopt},
        {"gen", SGroup::SG_TYPE_GEN, std::nullopt},
        {"c", SGroup::SG_TYPE_COM, std::nullopt},
        {"mix", SGroup::SG_TYPE_MIX, std::nullopt},
        {"f", SGroup::SG_TYPE_FOR, std::nullopt},
    };
    return ENTRIES;
}

const CxsmilesSGroupKeyword::Entry* CxsmilesSGroupKeyword::_find(const char* keyword)
{
    for (const Entry& entry : _entries())
        if (std::strcmp(entry.keyword, keyword) == 0)
            return &entry;
    return nullptr;
}

const CxsmilesSGroupKeyword::Entry* CxsmilesSGroupKeyword::_find(int sgroup_type, std::optional<int> sgroup_subtype)
{
    for (const Entry& entry : _entries())
        if (entry.sgroup_type == sgroup_type && entry.sgroup_subtype == sgroup_subtype)
            return &entry;
    return nullptr;
}
