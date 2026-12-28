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

#ifndef __cxsmiles_sgroup_parents_h__
#define __cxsmiles_sgroup_parents_h__

#include <string>
#include <vector>

namespace indigo
{
    class MoleculeSGroups;
    class Scanner;

    // The parents of S-groups in ChemAxon's Extended SMILES: 'SgH:<parent>:<child>.<child>,<parent>:<child>', where a
    // group goes by its number, from 0, in the order of the fields 'Sg' and 'SgD' of the string.
    class CxsmilesSGroupParents
    {
    public:
        explicit CxsmilesSGroupParents(MoleculeSGroups& sgroups);

        void add(int sgroup_idx);
        void read(Scanner& scanner);
        void checkCycles() const;
        // The field without its 'SgH:'; empty when no group has a parent. A group whose parent has no number gets the
        // nearest ancestor that has one, and a group under a cycle of parents none.
        std::string text() const;

    private:
        int _readSGroup(Scanner& scanner) const;
        std::vector<int> _withoutCycles(std::vector<int> parents) const;

        MoleculeSGroups& _sgroups;
        std::vector<int> _sgroup_by_number;
    };
} // namespace indigo

#endif
