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

#ifndef __cdxml_sgroup_usage_h__
#define __cdxml_sgroup_usage_h__

#include <optional>
#include <vector>

namespace indigo
{
    class SGroup;

    // The S-group type and subtype behind a BracketUsage of CDX and CDXML, and the BracketUsage of such an S-group.
    // Only the usages of a repeating unit, a copolymer, a component, a mixture and a formulation have one here.
    class CdxmlSGroupUsage
    {
    public:
        static std::optional<int> sgroupType(int bracket_usage);
        static std::optional<int> sgroupSubtype(int bracket_usage);
        // Of a repeating unit, a copolymer, a component, a mixture or a formulation
        static int bracketUsage(const SGroup& sgroup);

    private:
        struct Entry
        {
            int bracket_usage;
            int sgroup_type;
            std::optional<int> sgroup_subtype;
        };

        static const Entry* _find(int bracket_usage);
        static const Entry* _find(int sgroup_type, std::optional<int> sgroup_subtype);
        static const std::vector<Entry>& _entries();
    };
} // namespace indigo

#endif
