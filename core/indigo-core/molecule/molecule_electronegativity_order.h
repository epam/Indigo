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

#ifndef __molecule_electronegativity_order__
#define __molecule_electronegativity_order__

#include <vector>

#include "base_c/defs.h"

namespace indigo
{
    class BaseMolecule;

    // The atoms in the order a charge is given to them: by Pauling electronegativity, the
    // most electronegative first or the least electronegative first, and an element without
    // a value after all the others. A tie goes to the atom that comes first on the canvas
    // (BaseMolecule::isAtomBeforeOnCanvas).
    DLLEXPORT std::vector<int> orderByElectronegativity(BaseMolecule& mol, const std::vector<int>& atoms, bool most_electronegative_first);
} // namespace indigo

#endif
