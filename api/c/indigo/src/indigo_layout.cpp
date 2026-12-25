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
#include <algorithm>
#include <functional>
#include <optional>
#include <set>
#include <vector>

#include "base_cpp/cancellation_handler.h"
#include "indigo_internal.h"
#include "indigo_ket_document.h"
#include "indigo_molecule.h"
#include "indigo_reaction.h"
#include "layout/molecule_cleaner_2d.h"
#include "layout/molecule_layout.h"
#include "layout/pathway_layout.h"
#include "layout/reaction_layout.h"
#include "molecule/mm_expand.h"
#include "reaction/base_reaction.h"

#ifdef _WIN32
#pragma warning(push, 4)
#endif

namespace
{
    Vec2f centerOf(BaseMolecule& mol)
    {
        double x = 0, y = 0;
        for (int v : mol.vertices())
        {
            x += mol.getAtomXyz(v).x;
            y += mol.getAtomXyz(v).y;
        }
        const int count = std::max(mol.vertexCount(), 1);
        return Vec2f(static_cast<float>(x / count), static_cast<float>(y / count));
    }

    // Runs a layout that sees a monomer as a point, then lays out the expanded monomers: all of them, or those among the given atoms.
    void arrangeAtoms(BaseMolecule& mol, std::optional<std::set<int>> atoms, const std::function<void()>& arrange_points)
    {
        if (mol.getExpandedMonomerCount() == 0)
        {
            arrange_points();
            return;
        }
        if (atoms && static_cast<int>(atoms->size()) == mol.vertexCount())
            atoms.reset();
        auto is_expanded = [&](int v) { return mol.isTemplateAtom(v) && mol.getTemplateAtomDisplayOption(v) == DisplayOption::Expanded; };
        const bool are_all_expanded = atoms ? std::all_of(atoms->begin(), atoms->end(), is_expanded) : mol.getExpandedMonomerCount() == mol.vertexCount();
        const Vec2f center = centerOf(mol);
        // As points, expanded monomers would only lose the order of strands and components they already have.
        if (!are_all_expanded)
            arrange_points();
        layoutExpandedMonomers(mol, atoms);
        if (!atoms)
        {
            // A drawing that is laid out as a whole keeps its center; otherwise each call would move it further.
            const Vec2f shift = center - centerOf(mol);
            mol.offsetCoordinates(Vec3f(shift.x, shift.y, 0));
        }
    }

    void cleanMolecule(BaseMolecule& mol)
    {
        arrangeAtoms(mol, std::nullopt, [&]() { MoleculeCleaner2d::clean(mol); });
    }
}

CEXPORT int indigoLayout(int object)
{
    INDIGO_BEGIN
    {
        IndigoObject& obj = self.getObject(object);

        if (IndigoBaseMolecule::is(obj) || IndigoKetDocument::is(obj))
        {
            BaseMolecule* mol = &obj.getBaseMolecule();
            std::optional<std::set<int>> chosen_atoms;
            Filter f;
            if (obj.type == IndigoObject::SUBMOLECULE)
            {
                IndigoSubmolecule& submol = (IndigoSubmolecule&)obj;
                mol = &submol.getOriginalMolecule();
                f.initNone(mol->vertexEnd());
                chosen_atoms.emplace();
                for (int i = 0; i < submol.vertices.size(); i++)
                {
                    f.unhide(submol.vertices[i]);
                    chosen_atoms->insert(submol.vertices[i]);
                }
            }

            MoleculeLayout ml(*mol, self.smart_layout);

            if (obj.type == IndigoObject::SUBMOLECULE)
            {
                ml.filter = &f;
            }
            else if (mol->tgroups.getTGroupCount()) // selection works only with monomers
            {
                std::set<int> selected_atoms;
                mol->getAtomSelection(selected_atoms);
                if (!selected_atoms.empty())
                {
                    f.initNone(mol->vertexEnd());
                    // unhide only selected
                    for (auto i : mol->vertices())
                    {
                        if (selected_atoms.find(i) != selected_atoms.end())
                            f.unhide(i);
                    }
                    ml.filter = &f;
                    chosen_atoms = std::move(selected_atoms);
                }
            }

            ml.max_iterations = self.layout_max_iterations;
            ml.bond_length = LayoutOptions::DEFAULT_BOND_LENGTH;
            ml.setLabelOptions(self.layout_options);
            ml.layout_orientation = (LAYOUT_ORIENTATION)self.layout_orientation;
            if (self.layout_preserve_existing || mol->hasAtropoStereoBonds())
                ml.respect_existing_layout = true;

            TimeoutCancellationHandler cancellation(self.cancellation_timeout);
            ml.setCancellationHandler(&cancellation);

            if (mol->tgroups.getTGroupCount())
            {
                ml.bond_length = LayoutOptions::DEFAULT_MONOMER_BOND_LENGTH;
                ml.respect_existing_layout = true;
                ml.respect_cycles_direction = true;
                ml.flexible_fixed_components = false;
                ml.sequence_layout = true;
                ml._smart_layout = false;
            }

            arrangeAtoms(*mol, chosen_atoms, [&]() { ml.make(); });

            if (obj.type != IndigoObject::SUBMOLECULE)
            {
                mol->clearBondDirections();
                try
                {
                    mol->markBondsStereocenters();
                    mol->markBondsAlleneStereo();
                }
                catch (Exception e)
                {
                }
                for (int i = 1; i <= mol->rgroups.getRGroupCount(); i++)
                {
                    RGroup& rgp = mol->rgroups.getRGroup(i);

                    for (int j = rgp.fragments.begin(); j != rgp.fragments.end(); j = rgp.fragments.next(j))
                    {
                        rgp.fragments[j].clearBondDirections();
                        try
                        {
                            rgp.fragments[j].markBondsStereocenters();
                            rgp.fragments[j].markBondsAlleneStereo();
                        }
                        catch (Exception e)
                        {
                        }
                    }
                }
            }
        }
        else if (IndigoBaseReaction::is(obj))
        {
            BaseReaction& rxn = obj.getBaseReaction();
            if (rxn.isPathwayReaction())
            {
                PathwayLayout pl(static_cast<PathwayReaction&>(rxn), self.layout_options);
                pl.setPreserveMoleculeLayout(false);
                pl.make();
            }
            else
            {
                ReactionLayout rl(rxn, self.smart_layout, self.layout_options);
                rl.setMaxIterations(self.layout_max_iterations);
                rl.setLayoutOrientation((LAYOUT_ORIENTATION)self.layout_orientation);
                if (self.layout_preserve_existing)
                    rl.setPreserveMoleculeLayout(true);
                rl.make();
                try
                {
                    rxn.markStereocenterBonds();
                }
                catch (Exception e)
                {
                }
            }
        }
        else
        {
            throw IndigoError("The object provided is neither a molecule, nor a reaction");
        }
        return 0;
    }
    INDIGO_END(-1);
}

CEXPORT int indigoClean2d(int object)
{
    INDIGO_BEGIN
    {
        IndigoObject& obj = self.getObject(object);

        if (IndigoBaseMolecule::is(obj))
        {
            if (obj.type == IndigoObject::SUBMOLECULE)
            {
                IndigoSubmolecule& submol = (IndigoSubmolecule&)obj;
                BaseMolecule& orig_mol = submol.getOriginalMolecule();

                std::vector<int> orig_vertices;
                for (int v : orig_mol.vertices())
                    orig_vertices.push_back(v);
                std::vector<int> submol_vertices;
                for (int i = 0; i < submol.vertices.size(); i++)
                    submol_vertices.push_back(submol.vertices[i]);
                std::sort(orig_vertices.begin(), orig_vertices.end());
                std::sort(submol_vertices.begin(), submol_vertices.end());
                bool is_same = orig_vertices.size() == submol_vertices.size();
                if (is_same)
                {
                    for (int i = 0; i < orig_vertices.size(); i++)
                        is_same &= orig_vertices[i] == submol_vertices[i];
                }
                if (is_same)
                {
                    cleanMolecule(orig_mol);
                }
                else
                {
                    arrangeAtoms(orig_mol, std::set<int>(submol_vertices.begin(), submol_vertices.end()), [&]() {
                        MoleculeCleaner2d cleaner2d1(orig_mol, false, submol.vertices);
                        cleaner2d1.do_clean(false);
                    });
                }
            }
            else
            {
                cleanMolecule(obj.getBaseMolecule());
            }
        }
        else
        {
            if (IndigoBaseReaction::is(obj))
            {
                BaseReaction& rxn = obj.getBaseReaction();
                if (rxn.isPathwayReaction())
                {
                    auto& pwr = rxn.asPathwayReaction();
                    for (int i = 0; i < pwr.getMoleculeCount(); i++)
                        cleanMolecule(pwr.getMolecule(i));
                }
                else
                    for (int i = rxn.begin(); i < rxn.end(); i = rxn.next(i))
                        cleanMolecule(rxn.getBaseMolecule(i));
            }
            else
                throw IndigoError("Clean2d can be executed only for molecules but %s was provided", obj.debugInfo());
        }

        return 0;
    }
    INDIGO_END(-1);
}

#ifdef _WIN32
#pragma warning(pop)
#endif
