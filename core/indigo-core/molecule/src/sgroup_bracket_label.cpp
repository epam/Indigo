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

#include "molecule/sgroup_bracket_label.h"

#include "molecule/molecule_sgroups.h"

using namespace indigo;

std::string SGroupBracketLabel::text(const SGroup& sgroup)
{
    switch (sgroup.sgroup_type)
    {
    case SGroup::SG_TYPE_SRU: {
        const std::string label = DataSGroup::textOf(sgroup.label);
        return label.empty() ? REPEATING_UNIT_WITHOUT_LABEL : label;
    }
    case SGroup::SG_TYPE_COP:
        return _copolymer(sgroup);
    case SGroup::SG_TYPE_COM:
        return sgroup.hasComponentOrder() ? "c" + std::to_string(sgroup.component_order) : "c";
    case SGroup::SG_TYPE_MIX:
        return "mix";
    case SGroup::SG_TYPE_FOR:
        return "f";
    case SGroup::SG_TYPE_MON:
        return "mon";
    case SGroup::SG_TYPE_MER:
        return "mer";
    case SGroup::SG_TYPE_CRO:
        return "xl";
    case SGroup::SG_TYPE_MOD:
        return "mod";
    case SGroup::SG_TYPE_GRA:
        return "grf";
    case SGroup::SG_TYPE_ANY:
        return "anyp";
    default:
        return "";
    }
}

std::string SGroupBracketLabel::_copolymer(const SGroup& sgroup)
{
    switch (sgroup.sgroup_subtype.value_or(0))
    {
    case SGroup::SG_SUBTYPE_ALT:
        return "alt";
    case SGroup::SG_SUBTYPE_RAN:
        return "ran";
    case SGroup::SG_SUBTYPE_BLO:
        return "blk";
    default:
        return "co";
    }
}
