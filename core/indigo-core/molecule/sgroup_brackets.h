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

#ifndef __sgroup_brackets_h__
#define __sgroup_brackets_h__

#include <optional>
#include <vector>

#include "base_c/defs.h"
#include "math/algebra.h"

#ifdef _WIN32
#pragma warning(push)
#pragma warning(disable : 4251)
#endif

namespace indigo
{
    // A bracket on the page: drawing coordinates, y down
    struct BracketLine
    {
        Vec2f from, to;
    };

    // The brackets of one S-group and what the drawing rules read off them: the closing bracket, the ends of a
    // bracket and the way its hooks turn
    class DLLEXPORT SGroupBrackets
    {
    public:
        explicit SGroupBrackets(std::vector<BracketLine> brackets);

        bool empty() const;
        const std::vector<BracketLine>& all() const;
        // The rightmost bracket by its middle; of brackets one above the other, the lower one
        const BracketLine& closing() const;
        // Between the middles of a pair of brackets; none for another number of brackets or a pair in one place
        std::optional<float> pairGap() const;
        // The end lower on the page; of a horizontal bracket, the left end
        static Vec2f lowerEnd(const BracketLine& bracket);
        // The end higher on the page; of a horizontal bracket, the right end
        static Vec2f upperEnd(const BracketLine& bracket);
        // Unit normal to the bracket on the side of `towards`
        static Vec2f hookDirection(const BracketLine& bracket, const Vec2f& towards);

    private:
        static bool _closesLaterThan(const BracketLine& bracket, const BracketLine& other);
        static Vec2f _middle(const BracketLine& bracket);

        std::vector<BracketLine> _brackets;
    };
} // namespace indigo

#ifdef _WIN32
#pragma warning(pop)
#endif

#endif
