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

#include "molecule/monomer_footprint.h"

#include <cmath>

using namespace indigo;

namespace
{
    constexpr float MIN_GEOMETRY_CLEARANCE = 0.25f;
    // About the size of a drawn monomer, so that a footprint takes a few cells and a cell holds a few footprints.
    constexpr float CELL_SIZE = 4.f;
    constexpr int64_t MAX_CELLS = 64;
    // Cell numbers beyond this do not fit the key; such coordinates are looked up without the grid.
    constexpr float MAX_GRID_COORDINATE = 1e9f;

    bool isClose(const Vec2f& atom, const std::pair<Vec2f, Vec2f>& bond)
    {
        return Vec2f::distPointSegment(atom, bond.first, bond.second) < MIN_GEOMETRY_CLEARANCE;
    }

    int32_t cellOf(float coordinate)
    {
        return static_cast<int32_t>(std::floor(coordinate / CELL_SIZE));
    }
}

Rect2f MonomerFootprint::bounds() const
{
    Vec2f lower(Vec2f::max_coord(), Vec2f::max_coord()), upper(Vec2f::min_coord(), Vec2f::min_coord());
    auto include = [&](const Vec2f& point) {
        lower.min(point);
        upper.max(point);
    };
    for (const auto& atom : atoms)
        include(atom);
    for (const auto& bond : bonds)
    {
        include(bond.first);
        include(bond.second);
    }
    return Rect2f(lower, upper);
}

bool indigo::overlaps(const MonomerFootprint& first, const MonomerFootprint& second)
{
    for (const auto& atom : first.atoms)
    {
        for (const auto& other : second.atoms)
            if ((atom - other).lengthSqr() < MIN_GEOMETRY_CLEARANCE * MIN_GEOMETRY_CLEARANCE)
                return true;
        for (const auto& bond : second.bonds)
            if (isClose(atom, bond))
                return true;
    }
    for (const auto& bond : first.bonds)
        for (const auto& atom : second.atoms)
            if (isClose(atom, bond))
                return true;
    return crosses(first, second);
}

bool indigo::crosses(const MonomerFootprint& first, const MonomerFootprint& second)
{
    for (const auto& bond : first.bonds)
        for (const auto& other : second.bonds)
            if (Vec2f::segmentsIntersectInternal(bond.first, bond.second, other.first, other.second))
                return true;
    return false;
}

void FootprintIndex::set(int owner, MonomerFootprint footprint)
{
    if (auto known = _slots.find(owner); known != _slots.end())
    {
        _entries[known->second].current = false;
        _slots.erase(known);
    }
    if (footprint.atoms.empty() && footprint.bonds.empty())
        return;
    const int slot = static_cast<int>(_entries.size());
    _slots.emplace(owner, slot);
    const Rect2f bounds = footprint.bounds();
    _entries.push_back({owner, std::move(footprint), bounds, true});
    Cells cells;
    if (!_cover(bounds, cells))
    {
        _large.push_back(slot);
        return;
    }
    for (auto x = cells.left; x <= cells.right; ++x)
        for (auto y = cells.bottom; y <= cells.top; ++y)
            _grid[_key(x, y)].push_back(slot);
}

Rect2f FootprintIndex::_reach(const Rect2f& bounds)
{
    const Vec2f margin(MIN_GEOMETRY_CLEARANCE, MIN_GEOMETRY_CLEARANCE);
    return Rect2f(bounds.leftBottom() - margin, bounds.rightTop() + margin);
}

bool FootprintIndex::_cover(const Rect2f& area, Cells& cells)
{
    // The comparisons are written so that a NaN fails them.
    if (!(area.left() > -MAX_GRID_COORDINATE && area.bottom() > -MAX_GRID_COORDINATE && area.right() < MAX_GRID_COORDINATE && area.top() < MAX_GRID_COORDINATE))
        return false;
    cells = {cellOf(area.left()), cellOf(area.right()), cellOf(area.bottom()), cellOf(area.top())};
    return (static_cast<int64_t>(cells.right) - cells.left + 1) * (static_cast<int64_t>(cells.top) - cells.bottom + 1) <= MAX_CELLS;
}

uint64_t FootprintIndex::_key(int32_t x, int32_t y)
{
    return static_cast<uint64_t>(static_cast<uint32_t>(x)) << 32 | static_cast<uint32_t>(y);
}
