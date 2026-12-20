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

#ifndef __sgroup_bracket_label_h__
#define __sgroup_bracket_label_h__

#include <string>

#include "base_c/defs.h"

namespace indigo
{
    class SGroup;

    // The text that stands at the closing bracket of a polymer S-group (SRU, COP, MON, MER, CRO, MOD, GRA, ANY), a
    // component, a mixture and a formulation
    class DLLEXPORT SGroupBracketLabel
    {
    public:
        static constexpr const char* REPEATING_UNIT_WITHOUT_LABEL = "n";

        // Empty for an S-group of another type
        static std::string text(const SGroup& sgroup);

    private:
        static std::string _copolymer(const SGroup& sgroup);
    };
} // namespace indigo

#endif
