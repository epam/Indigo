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

#include "molecule/molecule_electronegativity_order.h"

#include <algorithm>
#include <optional>

#include "molecule/base_molecule.h"
#include "molecule/elements.h"

using namespace indigo;

std::vector<int> indigo::orderByElectronegativity(BaseMolecule& mol, const std::vector<int>& atoms, bool most_electronegative_first)
{
    std::vector<int> order(atoms);
    std::sort(order.begin(), order.end(), [&mol, most_electronegative_first](int first, int second) {
        const std::optional<double> first_value = Element::electronegativity(mol.getAtomNumber(first));
        const std::optional<double> second_value = Element::electronegativity(mol.getAtomNumber(second));
        if (first_value.has_value() != second_value.has_value())
            return first_value.has_value();
        if (first_value && *first_value != *second_value)
            return most_electronegative_first ? *first_value > *second_value : *first_value < *second_value;
        return mol.isAtomBeforeOnCanvas(first, second);
    });
    return order;
}
