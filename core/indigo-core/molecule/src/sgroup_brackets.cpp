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

#include "molecule/sgroup_brackets.h"

#include <cmath>
#include <utility>

using namespace indigo;

SGroupBrackets::SGroupBrackets(std::vector<BracketLine> brackets) : _brackets(std::move(brackets))
{
}

bool SGroupBrackets::empty() const
{
    return _brackets.empty();
}

const std::vector<BracketLine>& SGroupBrackets::all() const
{
    return _brackets;
}

const BracketLine& SGroupBrackets::closing() const
{
    const BracketLine* closing = &_brackets.front();
    for (const BracketLine& bracket : _brackets)
    {
        if (_closesLaterThan(bracket, *closing))
            closing = &bracket;
    }
    return *closing;
}

std::optional<float> SGroupBrackets::pairGap() const
{
    if (_brackets.size() != 2)
        return std::nullopt;
    const float gap = Vec2f::dist(_middle(_brackets[0]), _middle(_brackets[1]));
    return gap > EPSILON ? std::optional<float>(gap) : std::nullopt;
}

bool SGroupBrackets::_closesLaterThan(const BracketLine& bracket, const BracketLine& other)
{
    const Vec2f middle = _middle(bracket), other_middle = _middle(other);
    if (std::fabs(middle.x - other_middle.x) > EPSILON)
        return middle.x > other_middle.x;
    return middle.y > other_middle.y;
}

Vec2f SGroupBrackets::_middle(const BracketLine& bracket)
{
    Vec2f middle;
    middle.lineCombin2(bracket.from, 0.5f, bracket.to, 0.5f);
    return middle;
}

Vec2f SGroupBrackets::lowerEnd(const BracketLine& bracket)
{
    if (std::fabs(bracket.from.y - bracket.to.y) > EPSILON)
        return bracket.from.y > bracket.to.y ? bracket.from : bracket.to;
    return bracket.from.x < bracket.to.x ? bracket.from : bracket.to;
}

Vec2f SGroupBrackets::upperEnd(const BracketLine& bracket)
{
    if (std::fabs(bracket.from.y - bracket.to.y) > EPSILON)
        return bracket.from.y < bracket.to.y ? bracket.from : bracket.to;
    return bracket.from.x > bracket.to.x ? bracket.from : bracket.to;
}

Vec2f SGroupBrackets::hookDirection(const BracketLine& bracket, const Vec2f& towards)
{
    Vec2f normal;
    normal.diff(bracket.to, bracket.from);
    normal.normalize();
    normal.set(-normal.y, normal.x);
    Vec2f to_target;
    to_target.diff(towards, _middle(bracket));
    if (Vec2f::dot(normal, to_target) < 0)
        normal.negate();
    return normal;
}
