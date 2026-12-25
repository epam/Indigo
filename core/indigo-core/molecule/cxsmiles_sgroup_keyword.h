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

#ifndef __cxsmiles_sgroup_keyword_h__
#define __cxsmiles_sgroup_keyword_h__

#include <optional>
#include <vector>

namespace indigo
{
    class SGroup;

    // The S-group type and subtype behind a keyword of ChemAxon's Extended SMILES ('Sg:<keyword>:'), and the keyword of
    // such an S-group. A data S-group has a field of its own ('SgD:'), a multiple group and a superatom have none.
    class CxsmilesSGroupKeyword
    {
    public:
        static std::optional<int> sgroupType(const char* keyword);
        static std::optional<int> sgroupSubtype(const char* keyword);
        static std::optional<const char*> keyword(const SGroup& sgroup);

    private:
        struct Entry
        {
            const char* keyword;
            int sgroup_type;
            std::optional<int> sgroup_subtype;
        };

        static const Entry* _find(const char* keyword);
        static const Entry* _find(int sgroup_type, std::optional<int> sgroup_subtype);
        static const std::vector<Entry>& _entries();
    };
} // namespace indigo

#endif
