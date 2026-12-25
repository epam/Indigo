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

#ifndef __monomer_footprint__
#define __monomer_footprint__

#include "math/algebra.h"

#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

namespace indigo
{
    // What a drawn monomer, or a bond between two monomers, covers on the canvas.
    struct MonomerFootprint
    {
        std::vector<Vec2f> atoms;
        std::vector<std::pair<Vec2f, Vec2f>> bonds;

        Rect2f bounds() const;
    };

    // True if an atom of one footprint is closer than the clearance to an atom or a bond of the other, or if two bonds cross.
    bool overlaps(const MonomerFootprint& first, const MonomerFootprint& second);

    // True if two bonds cross at an inner point of both; a shared end does not count.
    bool crosses(const MonomerFootprint& first, const MonomerFootprint& second);

    // Footprints by position: a query looks at the neighborhood of the shape instead of the whole drawing.
    class FootprintIndex
    {
    public:
        // `owner` names the footprint in queries; adding an owner again replaces its footprint.
        void set(int owner, MonomerFootprint footprint);

        // True if `hit(owner, footprint)` holds for a footprint whose bounds come within the clearance of the bounds of `shape`.
        template <typename Hit>
        bool any(const MonomerFootprint& shape, Hit hit) const
        {
            if (shape.atoms.empty() && shape.bonds.empty())
                return false;
            const Rect2f area = _reach(shape.bounds());
            auto matches = [&](int slot) {
                const auto& entry = _entries[slot];
                return entry.current && area.intersects(entry.bounds) && hit(entry.owner, entry.footprint);
            };
            Cells cells;
            if (!_cover(area, cells))
            {
                for (int slot = 0; slot < static_cast<int>(_entries.size()); ++slot)
                    if (matches(slot))
                        return true;
                return false;
            }
            for (int slot : _large)
                if (matches(slot))
                    return true;
            for (auto x = cells.left; x <= cells.right; ++x)
                for (auto y = cells.bottom; y <= cells.top; ++y)
                    if (auto found = _grid.find(_key(x, y)); found != _grid.end())
                        for (int slot : found->second)
                            if (matches(slot))
                                return true;
            return false;
        }

    private:
        struct Entry
        {
            int owner;
            MonomerFootprint footprint;
            Rect2f bounds;
            bool current;
        };

        struct Cells
        {
            int32_t left, right, bottom, top;
        };

        static Rect2f _reach(const Rect2f& bounds);
        // False if the area takes too many cells to be worth a walk over them.
        static bool _cover(const Rect2f& area, Cells& cells);
        static uint64_t _key(int32_t x, int32_t y);

        std::vector<Entry> _entries;
        std::unordered_map<int, int> _slots;
        std::unordered_map<uint64_t, std::vector<int>> _grid;
        std::vector<int> _large;
    };
}

#endif
