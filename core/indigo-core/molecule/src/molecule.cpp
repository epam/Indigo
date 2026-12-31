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

#include "molecule/molecule.h"

#include "base_c/defs.h"
#include "base_cpp/output.h"
#include "molecule/elements.h"
#include "molecule/molecule_arom.h"
#include "molecule/molecule_dearom.h"
#include "molecule/molecule_standardize.h"
#include "molecule/monomer_commons.h"
#include "molecule/valence_model.h"

#ifdef _MSC_VER
#pragma warning(push, 4)
#endif

using namespace indigo;

namespace
{
    // Returns true if the model accepts (elem, charge, radical, conn) as a STANDARD
    // valence configuration AND the resulting implicit_h matches `expected_impl_h`.
    // After the hybrid contract, `calcValence` returning false already implies
    // nonStandard, so we only need to check the result and the implicit_h match.
    // Used by the cascades in getAtomValence/_getImplicitHForConnectivity which
    // try multiple radical states to find the one that fits a known H count.
    bool fitsValenceModel(const ValenceModel& vm, int elem, int charge, int radical, int conn, int expected_impl_h, int& valence_out)
    {
        int impl_h_out = 0;
        if (!vm.calcValence(elem, charge, radical, conn, valence_out, impl_h_out, false))
            return false;
        return impl_h_out == expected_impl_h;
    }
}

Molecule::Molecule()
{
    _aromatized = false;
    _ignore_bad_valence = false;
    _valence_mode = ValenceMode::BIOVIA_2009;
    _dative_model_revision = -1;
    _dative_model_building = false;
}

Molecule& Molecule::asMolecule()
{
    return *this;
}

void Molecule::clear()
{
    BaseMolecule::clear();

    _pseudo_atom_values.clear();
    _atoms.clear();
    _bond_orders.clear();
    _connectivity.clear();
    _aromaticity.clear();
    _implicit_h.clear();
    _total_h.clear();
    _valence.clear();
    _radicals.clear();

    _aromatized = false;
    _ignore_bad_valence = false;
    _valence_mode = ValenceMode::BIOVIA_2009;

    _dative_model.reset();
    _dative_model_revision = -1;

    updateEditRevision();
}

void Molecule::_flipBond(int atom_parent, int atom_from, int atom_to)
{
    int src_bond_idx = findEdgeIndex(atom_parent, atom_from);
    int bond_order = getBondOrder(src_bond_idx);

    addBond(atom_parent, atom_to, bond_order);
    updateEditRevision();
}

void Molecule::_mergeWithSubmolecule(BaseMolecule& bmol, const Array<int>& vertices, const Array<int>* edges, const Array<int>& mapping, int /*skip_flags*/)
{
    Molecule& mol = bmol.asMolecule();
    _ignore_bad_valence = mol.getIgnoreBadValenceFlag();
    _valence_mode = mol.getValenceMode();

    int i;

    // atoms and pseudo-atoms and connectivities and implicit H counters
    for (i = 0; i < vertices.size(); i++)
    {
        int newidx = mapping[vertices[i]];

        _atoms.expand(newidx + 1);
        _atoms[newidx] = mol._atoms[vertices[i]];

        if (mol.isPseudoAtom(vertices[i]))
            setPseudoAtom(newidx, mol.getPseudoAtom(vertices[i]));

        if (mol.isTemplateAtom(vertices[i]))
        {
            setTemplateAtom(newidx, mol.getTemplateAtom(vertices[i]));
            setTemplateAtomClass(newidx, mol.getTemplateAtomClass(vertices[i]));
            setTemplateAtomSeqid(newidx, mol.getTemplateAtomSeqid(vertices[i]));
            setTemplateAtomTemplateIndex(newidx, mol.getTemplateAtomTemplateIndex(vertices[i]));
            setTemplateAtomDisplayOption(newidx, mol.getTemplateAtomDisplayOption(vertices[i]));
            setTemplateAtomTransform(newidx, mol.getTemplateAtomTransform(vertices[i]));
            if (mol.hasTemplateAtomAnnotation(vertices[i]))
                setTemplateAtomAnnotation(newidx, mol.getTemplateAtomAnnotation(vertices[i]));
        }

        bool nei_mapped = (getVertex(newidx).degree() == mol.getVertex(vertices[i]).degree());

        if (mol._connectivity.size() > vertices[i])
        {
            _connectivity.expandFill(newidx + 1, -1);
            if (nei_mapped)
                _connectivity[newidx] = mol._connectivity[vertices[i]];
        }

        if (mol._valence.size() > vertices[i])
        {
            _valence.expandFill(newidx + 1, -1);
            if (nei_mapped)
                _valence[newidx] = mol._valence[vertices[i]];
            else
                _atoms[newidx].explicit_valence = ExplicitValence::NONE;
        }
        if (mol._implicit_h.size() > vertices[i])
        {
            _implicit_h.expandFill(newidx + 1, -1);
            if (nei_mapped)
                _implicit_h[newidx] = mol._implicit_h[vertices[i]];
        }
        if (mol._radicals.size() > vertices[i])
        {
            _radicals.expandFill(newidx + 1, -1);
            if (nei_mapped)
                _radicals[newidx] = mol._radicals[vertices[i]];
        }
    }

    // bonds
    if (edges != 0)
        for (i = 0; i < edges->size(); i++)
        {
            const Edge& edge = mol.getEdge(edges->at(i));
            int beg = mapping[edge.beg];
            int end = mapping[edge.end];

            if (beg == -1 || end == -1)
                // must have been thrown before in mergeWithSubgraph()
                throw Error("_mergeWithSubmolecule: internal");

            int idx = findEdgeIndex(beg, end);

            _bond_orders.expand(idx + 1);
            _bond_orders[idx] = mol._bond_orders[edges->at(i)];
        }
    else
        for (i = mol.edgeBegin(); i < mol.edgeEnd(); i = mol.edgeNext(i))
        {
            const Edge& edge = mol.getEdge(i);
            int beg = mapping[edge.beg];
            int end = mapping[edge.end];

            if (beg == -1 || end == -1)
                continue;

            int idx = findEdgeIndex(beg, end);

            _bond_orders.expand(idx + 1);
            _bond_orders[idx] = mol._bond_orders[i];
        }

    _aromaticity.clear();
}

/*
void Molecule::setQueryBondAromatic (int idx)
{
   setBondAromatic(idx);
   _q_bonds->at(idx).type = 0;
   _q_bonds->at(idx).can_be_aromatic = false;
}

void Molecule::setQueryBondFuzzyAromatic (int idx)
{
   _q_bonds->at(idx).can_be_aromatic = true;
}

*/

void Molecule::_validateVertexConnectivity(int idx, bool validate)
{
    if (validate)
    {
        getAtomConnectivity_noImplH(idx);
        getImplicitH_NoThrow(idx, -1);
        getAtomValence_NoThrow(idx, -1);
    }
    else
    {
        if (_connectivity.size() > idx)
            _connectivity[idx] = -1;
        if (_implicit_h.size() > idx)
        {
            _atoms[idx].explicit_impl_h = false;
            _implicit_h[idx] = -1;
        }
        if (_total_h.size() > idx)
            _total_h[idx] = -1;
        if (_valence.size() > idx)
        {
            _atoms[idx].explicit_valence = ExplicitValence::NONE;
            _valence[idx] = -1;
        }
        if (_radicals.size() > idx && _radicals[idx] <= 0)
        {
            _radicals[idx] = -1;
        }
    }
    updateEditRevision();
}

void Molecule::_invalidateVertexCache(int idx)
{
    if (_atoms[idx].explicit_valence != ExplicitValence::GIVEN)
    {
        _atoms[idx].explicit_valence = ExplicitValence::NONE;
        if (_valence.size() > idx)
            _valence[idx] = -1;
    }
    if (!isImplicitHSet(idx) && _implicit_h.size() > idx)
        _implicit_h[idx] = -1;
    if (_total_h.size() > idx)
        _total_h[idx] = -1;
}

void Molecule::setBondOrder(int idx, int order, bool keep_connectivity)
{
    const Edge& edge = getEdge(idx);

    // if (_atoms[edge.beg].explicit_valence || _atoms[edge.end].explicit_valence)
    //   throw Error("setBondOrder(): explicit valence on atom");

    // if (_atoms[edge.beg].explicit_impl_h || _atoms[edge.end].explicit_impl_h)
    //   throw Error("setBondOrder(): explicit H count on atom");

    if (keep_connectivity && _bond_orders[idx] != BOND_AROMATIC && order != BOND_AROMATIC)
        throw Error("setBondOrder(): keep_connectivity must be used only with aromatic bonds");

    // If connectivity should be kept then calculate connectivity and
    // all dependent constants (valence, implicit hydrogens)
    _validateVertexConnectivity(edge.beg, keep_connectivity);
    _validateVertexConnectivity(edge.end, keep_connectivity);

    if (_bond_orders[idx] == BOND_AROMATIC || order == BOND_AROMATIC)
        _aromaticity.clear();

    _bond_orders[idx] = order;

    if (order != BOND_DOUBLE)
        cis_trans.setParity(idx, 0);

    _aromatized = false;
    updateEditRevision();
}

void Molecule::setBondOrder_Silent(int idx, int order)
{
    _bond_orders[idx] = order;
    updateEditRevision();
}

void Molecule::setAtomCharge(int idx, int charge)
{
    _atoms[idx].charge = charge;
    if (_implicit_h.size() > idx)
        _implicit_h[idx] = -1;
    if (_total_h.size() > idx)
        _total_h[idx] = -1;
    if (_radicals.size() > idx)
        _radicals[idx] = -1;
    updateEditRevision();
}

void Molecule::setAtomCharge_Silent(int idx, int charge)
{
    _atoms[idx].charge = charge;
    updateEditRevision();
}

void Molecule::setAtomIsotope(int idx, int isotope)
{
    _atoms[idx].isotope = isotope;
    updateEditRevision();
}

void Molecule::setAtomRadical(int idx, int radical)
{
    _radicals.expandFill(idx + 1, -1);
    _radicals[idx] = radical;
    _invalidateVertexCache(idx);
    updateEditRevision();
}

void Molecule::setExplicitValence(int idx, int valence)
{
    _valence.expandFill(idx + 1, -1);
    _valence[idx] = valence;
    _atoms[idx].explicit_valence = ExplicitValence::GIVEN;
    _invalidateVertexCache(idx);
    updateEditRevision();
}

void Molecule::resetExplicitValence(int idx)
{
    if (_valence.size() > idx)
        _valence[idx] = -1;
    _atoms[idx].explicit_valence = ExplicitValence::NONE;
    _invalidateVertexCache(idx);
    updateEditRevision();
}

bool Molecule::isExplicitValenceSet(int idx)
{
    return _atoms[idx].explicit_valence != ExplicitValence::NONE;
}

int Molecule::getGivenValence(int idx)
{
    return _atoms[idx].explicit_valence == ExplicitValence::GIVEN && _valence.size() > idx ? _valence[idx] : -1;
}

void Molecule::setValence(int idx, int valence)
{
    _valence.expandFill(idx + 1, -1);
    _valence[idx] = valence;
    updateEditRevision();
}

void Molecule::setImplicitH(int idx, int impl_h)
{
    _implicit_h.expandFill(idx + 1, -1);
    _implicit_h[idx] = impl_h;
    _atoms[idx].explicit_impl_h = true;
    _invalidateVertexCache(idx);
    updateEditRevision();
}

void Molecule::setImplicitHProperty(int idx, int impl_h)
{
    setImplicitH(idx, impl_h);
    _atoms[idx].impl_h_property = true;
}

bool Molecule::isImplicitHProperty(int idx)
{
    return _atoms[idx].impl_h_property;
}

bool Molecule::isImplicitHSet(int idx)
{
    return _atoms[idx].explicit_impl_h;
}

int Molecule::getImplicitHIfSet(int idx)
{
    return isImplicitHSet(idx) && _implicit_h.size() > idx ? _implicit_h[idx] : -1;
}

void Molecule::setPseudoAtom(int idx, const char* text)
{
    _atoms[idx].number = ELEM_PSEUDO;
    _atoms[idx].pseudoatom_value_idx = _pseudo_atom_values.add(text);
    // TODO: take care of memory allocated here in _pseudo_atom_values
    updateEditRevision();
}

int Molecule::addTemplateAtom(const char* text)
{
    int idx = addAtom(ELEM_TEMPLATE);
    setTemplateAtom(idx, text);
    return idx;
}

void Molecule::setTemplateAtom(int idx, const char* text)
{
    _atoms[idx].number = ELEM_TEMPLATE;
    _atoms[idx].template_occur_idx = _template_occurrences.add();
    _TemplateOccurrence& occur = _template_occurrences.at(_atoms[idx].template_occur_idx);
    occur.name_idx = _template_names.add(text);
    occur.seq_id = -1;
    occur.template_idx = -1;
    occur.contracted = DisplayOption::Undefined;
    updateEditRevision();
}

int Molecule::getVacantPiOrbitals(int atom_idx, int conn, int* lonepairs_out)
{
    int group = Element::group(getAtomNumber(atom_idx));
    int charge = getAtomCharge(atom_idx);
    int radical = getAtomRadical(atom_idx);

    return BaseMolecule::getVacantPiOrbitals(group, charge, radical, conn, lonepairs_out);
}

int Molecule::getVacantPiOrbitals(int atom_idx, int* lonepairs_out)
{
    return getVacantPiOrbitals(atom_idx, getAtomConnectivity(atom_idx), lonepairs_out);
}

int Molecule::getAtomConnectivity(int idx)
{
    int conn = getAtomConnectivity_noImplH(idx);

    if (conn < 0)
        return -1;

    int impl_h = getImplicitH(idx);

    return impl_h + conn;
}

int Molecule::getAtomConnectivity_NoThrow(int idx, int fallback)
{
    try
    {
        return getAtomConnectivity(idx);
    }
    catch (Element::Error&)
    {
        return fallback;
    }
}

int Molecule::getAtomConnectivity_noImplH(int idx)
{
    if (_connectivity.size() > idx && _connectivity[idx] >= 0)
        return _connectivity[idx];

    int conn = calcAtomConnectivity_noImplH(idx);

    _connectivity.expandFill(idx + 1, -1);
    _connectivity[idx] = conn;
    return conn;
}

int Molecule::calcAtomConnectivity_noImplH(int idx)
{
    const Vertex& vertex = getVertex(idx);
    int i, conn = 0;

    for (i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
    {
        int order = getBondOrder(vertex.neiEdge(i));

        if (order == BOND_AROMATIC)
            return -1;

        if (order == -1) // can happen on TautomerSuperStructure
            continue;

        if (isNonValenceBond(order))
            continue;

        conn += order;
    }

    for (i = 1; i <= attachmentPointCount(); i++)
    {
        int j = 0, aidx;

        for (j = 0; (aidx = getAttachmentPoint(i, j)) != -1; j++)
        {
            if (aidx == idx)
                conn++;
        }
    }

    return conn;
}

void Molecule::calcAromaticAtomConnectivity(int idx, int& n_arom, int& min_conn)
{
    const Vertex& vertex = getVertex(idx);
    int i;

    n_arom = 0;
    min_conn = 0;

    for (i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
    {
        int order = getBondOrder(vertex.neiEdge(i));

        if (order == BOND_AROMATIC)
        {
            min_conn++;
            n_arom++;
        }
        else if (!isNonValenceBond(order))
            min_conn += order;
    }

    if (isImplicitHSet(idx))
        min_conn += getImplicitH(idx);
}

int Molecule::totalHydrogensCount()
{
    int i, total_h = 0;

    for (i = vertexBegin(); i < vertexEnd(); i = vertexNext(i))
    {
        if (getAtomNumber(i) == ELEM_H)
            total_h++;

        total_h += getImplicitH(i);
    }

    return total_h;
}

int Molecule::matchAtomsCmp(Graph& g1, Graph& g2, int idx1, int idx2, void* /*userdata*/)
{
    Molecule& m1 = ((BaseMolecule&)g1).asMolecule();
    Molecule& m2 = ((BaseMolecule&)g2).asMolecule();

    if (m1.isPseudoAtom(idx1) && !m2.isPseudoAtom(idx2))
        return 1;

    if (!m1.isPseudoAtom(idx1) && m2.isPseudoAtom(idx2))
        return -1;

    if (m1.isTemplateAtom(idx1) && !m2.isTemplateAtom(idx2))
        return 1;

    if (!m1.isTemplateAtom(idx1) && m2.isTemplateAtom(idx2))
        return -1;

    if (m1.isRSite(idx1) && !m2.isRSite(idx2))
        return 1;

    if (!m1.isRSite(idx1) && m2.isRSite(idx2))
        return -1;

    if (m1.isAtomHighlighted(idx1) && !m2.isAtomHighlighted(idx2))
        return 1;

    if (!m1.isAtomHighlighted(idx1) && m2.isAtomHighlighted(idx2))
        return -1;

    QS_DEF(Array<int>, ai1);
    QS_DEF(Array<int>, ai2);

    m1.getAttachmentIndicesForAtom(idx1, ai1);
    m2.getAttachmentIndicesForAtom(idx2, ai2);

    if (ai1.size() != ai2.size())
        return ai1.size() - ai2.size();

    int i;

    for (i = 0; i != ai1.size(); i++)
        if (ai1[i] != ai2[i])
            return ai1[i] - ai2[i];

    bool pseudo = false;

    if (m1.isRSite(idx1) && m2.isRSite(idx2))
    {
        int res = m2.getRSiteBits(idx2) - m1.getRSiteBits(idx1);
        if (res != 0)
            return res;
        pseudo = true;
    }
    if (m1.isPseudoAtom(idx1) && m2.isPseudoAtom(idx2))
    {
        int res = strcmp(m1.getPseudoAtom(idx1), m2.getPseudoAtom(idx2));

        if (res != 0)
            return res;
        pseudo = true;
    }
    else if (m1.isTemplateAtom(idx1) && m2.isTemplateAtom(idx2))
    {
        int res = strcmp(m1.getTemplateAtom(idx1), m2.getTemplateAtom(idx2));

        if (res != 0)
            return res;
        pseudo = true;
    }
    else
    {
        if (m1.getAtomNumber(idx1) > m2.getAtomNumber(idx2))
            return 1;
        if (m1.getAtomNumber(idx1) < m2.getAtomNumber(idx2))
            return -1;
    }

    if (m1.getAtomIsotope(idx1) > m2.getAtomIsotope(idx2))
        return 1;
    if (m1.getAtomIsotope(idx1) < m2.getAtomIsotope(idx2))
        return -1;

    if (m1.getAtomCharge(idx1) > m2.getAtomCharge(idx2))
        return 1;
    if (m1.getAtomCharge(idx1) < m2.getAtomCharge(idx2))
        return -1;

    if (!pseudo && m1.getAtomRadical(idx1) > m2.getAtomRadical(idx2))
        return 1;
    if (!pseudo && m1.getAtomRadical(idx1) < m2.getAtomRadical(idx2))
        return -1;

    return 0;
}

int Molecule::getAtomAromaticity(int idx)
{
    if (_aromaticity.size() > idx && _aromaticity[idx] >= 0)
        return _aromaticity[idx];

    const Vertex& vertex = getVertex(idx);
    int i;

    for (i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
    {
        int order = getBondOrder(vertex.neiEdge(i));

        if (order == BOND_AROMATIC)
        {
            _aromaticity.expandFill(idx + 1, -1);
            _aromaticity[idx] = ATOM_AROMATIC;
            return ATOM_AROMATIC;
        }

        // not checking order == -1 because it is not QueryMolecule
    }
    _aromaticity.expandFill(idx + 1, -1);
    _aromaticity[idx] = ATOM_ALIPHATIC;
    return ATOM_ALIPHATIC;
}

void Molecule::_removeAtoms(const Array<int>& indices, const int* mapping)
{
    int i;

    for (i = 0; i < indices.size(); i++)
    {
        int idx = indices[i];
        const Vertex& vertex = getVertex(idx);
        int j;

        for (j = vertex.neiBegin(); j != vertex.neiEnd(); j = vertex.neiNext(j))
        {
            int nei = vertex.neiVertex(j);
            int order = getBondOrder(vertex.neiEdge(j));

            if (mapping[nei] < 0) // the neighbor is marked for removal too
                continue;

            // Precalculate and store into cache number of implicit hydrogens
            // This is required for correct hydrogens unfolding for molecules
            // like [H]S([H])([H])C (that is seems to be invalid)
            if (!isRSite(nei) && !isPseudoAtom(nei) && !isTemplateAtom(nei))
                if (_implicit_h.size() <= nei || _implicit_h[nei] < 0)
                    getImplicitH_NoThrow(nei, -1);

            if (_implicit_h.size() > nei && _implicit_h[nei] >= 0)
            {
                if (order == BOND_SINGLE)
                    _implicit_h[nei]++;
                else if (order == BOND_DOUBLE)
                    _implicit_h[nei] += 2;
                else if (order == BOND_TRIPLE)
                    _implicit_h[nei] += 3;
                else
                    _implicit_h[nei] = -1;
            }

            if (_connectivity.size() > nei && _connectivity[nei] >= 0)
            {
                if (order == BOND_SINGLE)
                    _connectivity[nei]--;
                else if (order == BOND_DOUBLE)
                    _connectivity[nei] -= 2;
                else if (order == BOND_TRIPLE)
                    _connectivity[nei] -= 3;
                else
                    _connectivity[nei] = -1;
            }
        }
        _validateVertexConnectivity(idx, false);
    }
    updateEditRevision();
}

int Molecule::getImplicitH(int idx, bool impl_h_no_throw)
{
    if (impl_h_no_throw)
        return getImplicitH_NoThrow(idx, 0);
    else
        return getImplicitH(idx);
}

int Molecule::getImplicitH(int idx)
{
    int conn = getAtomConnectivity_noImplH(idx);
    return _getImplicitHForConnectivity(idx, conn, true);
}

int Molecule::getImplicitH_NoThrow(int idx, int fallback)
{
    try
    {
        return getImplicitH(idx);
    }
    catch (Element::Error&)
    {
        return fallback;
    }
}

int Molecule::_aromaticImplicitHByDegree(int idx, int ignored_neighbours)
{
    int degree = getVertex(idx).degree() - ignored_neighbours;

    for (int i = 1; i <= attachmentPointCount(); i++)
    {
        int aidx;

        for (int j = 0; (aidx = getAttachmentPoint(i, j)) != -1; j++)
        {
            if (aidx == idx)
                degree++;
        }
    }

    const _Atom& atom = _atoms[idx];
    const int radical = (_radicals.size() > idx && _radicals[idx] >= 0) ? _radicals[idx] : 0;

    if (atom.number == ELEM_C && atom.charge == 0)
    {
        if (degree == 3)
            return -Element::radicalElectrons(radical);
        if (degree == 2)
            return 1 - Element::radicalElectrons(radical);
    }
    else if (atom.number == ELEM_O && atom.charge == 0)
        return 0;
    else if (atom.number == ELEM_N && atom.charge == 0 && degree == 3)
        return 0;
    else if (atom.number == ELEM_N && atom.charge == 1 && degree == 3)
        return 0;
    else if (atom.number == ELEM_S && atom.charge == 0 && degree == 3)
        return 0;

    return -1;
}

bool Molecule::aromaticHCountDiffersFromDegree(int idx, int ignored_neighbours)
{
    const _Atom& atom = _atoms[idx];

    // Only a count that was set is known: what getImplicitH gives for such an atom otherwise is the degree's own
    // guess, or the stand-in of ignore-bad-valence.
    const int h_count = getImplicitHIfSet(idx);
    if (h_count < 0 || getAtomAromaticity(idx) != ATOM_AROMATIC)
        return false;

    // The degree tells the count of an uncharged carbon or oxygen without a radical. A reader takes the count of
    // another element from the Kekule structure of its ring; a system delocalised onto its attachment group has
    // none, and such a system always lies in a group.
    const bool is_carbon_or_oxygen = atom.number == ELEM_C || atom.number == ELEM_O;
    const bool degree_is_all_a_reader_has = is_carbon_or_oxygen ? atom.charge == 0 && getAtomRadical_NoThrow(idx, -1) <= 0 : attachment_groups.holdsAtom(idx);
    if (!degree_is_all_a_reader_has)
        return false;

    return h_count + ignored_neighbours != _aromaticImplicitHByDegree(idx, ignored_neighbours);
}

int Molecule::calcImplicitHForConnectivity(int idx, int conn)
{
    try
    {
        return _getImplicitHForConnectivity(idx, conn, false);
    }
    catch (Element::Error&)
    {
        return -1;
    }
}

int Molecule::_getImplicitHForConnectivity(int idx, int conn, bool use_cache)
{
    if (_atoms[idx].number == ELEM_PSEUDO)
        throw Error("getImplicitH() does not work on pseudo-atoms");

    if (_atoms[idx].number == ELEM_RSITE)
        throw Error("getImplicitH() does not work on R-sites");

    if (_atoms[idx].number == ELEM_TEMPLATE)
        throw Error("getImplicitH() does not work on template atoms");

    if (use_cache)
    {
        if (_implicit_h.size() > idx && _implicit_h[idx] >= 0)
            return _implicit_h[idx];
    }

    // Requirement 7 of #3617. For an atom with dative bonds the model replaces the whole
    // calculation below rather than adjusting its outcome, so it is consulted before any
    // of it runs -- but after the cache, which stays the single source of a stored count.
    {
        int dative_h = -1;

        if (_getDativeImplicitH(idx, dative_h))
        {
            if (use_cache)
            {
                _implicit_h.expandFill(idx + 1, -1);
                _implicit_h[idx] = dative_h;
            }

            return dative_h;
        }
    }

    const _Atom& atom = _atoms[idx];

    int radical = 0;

    if (_radicals.size() > idx && _radicals[idx] >= 0)
        radical = _radicals[idx];

    int impl_h = -1;

    if (conn < 0)
    {
        if (getAtomAromaticity(idx) == ATOM_AROMATIC)
            impl_h = _aromaticImplicitHByDegree(idx, 0);
        else
            throw Error("internal: unsure connectivity on an aliphatic atom");

        if (impl_h < 0)
        {
            // The stand-in is not stored: it would pass for the count that was set for the atom.
            if (_ignore_bad_valence)
                return 0;
            else
                throw Element::Error("cannot calculate implicit hydrogens on aromatic %s, charge %d, degree %d, %d radical electrons",
                                     Element::toString(atom.number), atom.charge, getVertex(idx).degree(), Element::radicalElectrons(radical));
        }
    }
    else
    {
        if (isExplicitValenceSet(idx))
        {
            // Explicit valence means that the molecule was converted from Molfile.
            // Conventions are that if we have explicit valence, we discard radical
            // and charge when calculating implicit hydgogens.
            impl_h = _valence[idx] - Element::calcValenceMinusHyd(atom.number, 0, 0, conn);

            if (impl_h < 0)
            {
                if (_ignore_bad_valence)
                    impl_h = 0;
                else
                    throw Element::Error("explicit valence %d specified on %s, but %d bonds are drawn", _valence[idx], Element::toString(atom.number), conn);
            }
        }
        else if (isNitrogenV5(idx))
        {
            // special case of 5-connected nitrogen like "CN(=O)=O".
            // It should really be C[N+](O-)=O, but we let people live in happy ignorance.
            impl_h = 0;
        }
        else
        {
            radical = -1;

            if (_radicals.size() > idx)
                radical = _radicals[idx];

            int valence;

            if (radical == -1)
            {
                // CML without radical info: accept the first radical state the model accepts.
                // Hybrid contract: calcValence==true ⇔ standard configuration, so the loop
                // picks the radical state that the chemistry actually allows.
                const auto& vm = ValenceModel::instance(_valence_mode);
                for (int r : {0, int(RADICAL_SINGLET), int(RADICAL_DOUBLET)})
                {
                    if (vm.calcValence(atom.number, atom.charge, r, conn, valence, impl_h, false))
                    {
                        radical = r;
                        break;
                    }
                }
                if (radical == -1)
                    throw Element::Error("can not calculate valence on %s, charge %d, connectivity %d", Element::toString(atom.number), atom.charge, conn);
                if (use_cache)
                {
                    _radicals.expandFill(idx + 1, -1);
                    _radicals[idx] = radical;
                }
            }
            else
            {
                // no information about implicit H, but sure about radical --
                // this is a commmon situtation for Molfiles or non-bracketed SMILES atoms.
                // Will throw an error on 5-valent carbon and such.
                if (_ignore_bad_valence)
                    ValenceModel::instance(_valence_mode).calcValence(atom.number, atom.charge, radical, conn, valence, impl_h, false);
                else
                    ValenceModel::instance(_valence_mode).calcValence(atom.number, atom.charge, radical, conn, valence, impl_h, true);
            }
        }
    }

    if (use_cache)
    {
        _implicit_h.expandFill(idx + 1, -1);
        _implicit_h[idx] = impl_h;
    }

    if (impl_h < 0)
        throw Error("_getImplicitHForConnectivity(): internal");

    return impl_h;
}

bool Molecule::isNitrogenV5(int idx)
{
    int conn = getAtomConnectivity_noImplH(idx);
    return isNitrogenV5ForConnectivity(idx, conn);
}

bool Molecule::isNitrogenV5ForConnectivity(int idx, int conn)
{
    if (getAtomNumber(idx) != ELEM_N)
        return false;

    if (getAtomCharge(idx) != 0)
        return false;

    int radical = 0;

    if (_radicals.size() > idx && _radicals[idx] >= 0)
        radical = _radicals[idx];

    int radical_elections = Element::radicalElectrons(radical);
    return (radical_elections == 0 && conn == 5) || (radical_elections == 1 && conn == 4);
}

int Molecule::getAtomNumber(int idx)
{
    return _atoms[idx].number;
}

int Molecule::getAtomCharge(int idx)
{
    return _atoms[idx].charge;
}

int Molecule::getAtomIsotope(int idx)
{
    return _atoms[idx].isotope;
}

bool Molecule::getIgnoreBadValenceFlag()
{
    return _ignore_bad_valence;
}

void Molecule::setIgnoreBadValenceFlag(bool flag)
{
    _ignore_bad_valence = flag;
}

ValenceMode Molecule::getValenceMode() const
{
    return _valence_mode;
}

void Molecule::setValenceMode(ValenceMode mode)
{
    if (_valence_mode == mode)
        return;
    _valence_mode = mode;
    invalidateHCounters();
}

bool Molecule::_atomHasDativeBond(int idx) const
{
    const Vertex& vertex = getVertex(idx);

    for (int i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
        if (getBondOrder(vertex.neiEdge(i)) == _BOND_COORDINATION)
            return true;

    return false;
}

const DativeModel* Molecule::_dativeModel()
{
    // Building the model queries the molecule (dearomatization needs implicit hydrogens),
    // and those queries can come back here. Reporting "no model" for the duration keeps
    // that nesting free of both infinite recursion and half-built state.
    if (_dative_model_building)
        return nullptr;

    if (_dative_model_revision == getEditRevision())
        return _dative_model.get();

    _dative_model.reset();
    _dative_model_building = true;

    try
    {
        // Both callers reach here only after finding a dative bond on the atom they are
        // asking about, so the molecule demonstrably has one; scanning again to confirm
        // it would be the O(edges) cost this design exists to avoid.
        _dative_model = std::make_unique<DativeModel>(*this);
    }
    catch (...)
    {
        _dative_model_building = false;
        throw;
    }

    _dative_model_building = false;

    // Read the revision after building rather than before: the model itself does not edit
    // the molecule, but reading it back is what makes that a checked assumption instead of
    // a silent one -- a model built for a revision we never stored would be rebuilt on
    // every single query.
    _dative_model_revision = getEditRevision();

    return _dative_model.get();
}

bool Molecule::_getDativeImplicitH(int idx, int& impl_h)
{
    // The cheap gate comes first. Building or even validating the model costs O(edges),
    // and this runs on every hydrogen query after every edit -- which would make building
    // a large dative-free molecule quadratic in its size.
    if (!_atomHasDativeBond(idx))
        return false;

    const DativeModel* model = _dativeModel();

    if (model == nullptr)
        return false;

    DativeModel::AtomResult result;

    // A negative implicit_h means requirement 8 excludes the atom, or the count could not
    // be derived. Either way the answer belongs to the existing calculation.
    if (!model->compute(idx, result) || result.implicit_h < 0)
        return false;

    impl_h = result.implicit_h;
    return true;
}

void Molecule::_checkDativeValence(int idx)
{
    // Same cheap gate as in _getDativeImplicitH, and for the same reason: this runs on
    // every valence query, and every edit invalidates the model behind it.
    if (!_atomHasDativeBond(idx))
        return;

    const DativeModel* model = _dativeModel();

    if (model == nullptr)
        return;

    DativeModel::AtomResult result;

    // compute() declines on atoms it cannot describe (unknown element, failed
    // kekulization). Declining means "keep the existing behaviour", not "error".
    if (!model->compute(idx, result) || !result.valence_error)
        return;

    throw Element::Error("%s can not hold %d donor and %d acceptor dative bonds: at most %d and %d are allowed "
                         "(%d electrons and %d orbitals available for dative bonding)",
                         Element::toString(_atoms[idx].number), result.donor_bonds, result.acceptor_bonds, result.max_donor, result.max_acceptor, result.el,
                         result.orb);
}

int Molecule::getAtomValence(int idx)
{
    if (_atoms[idx].number == ELEM_PSEUDO)
        throw Error("getAtomValence() does not work on pseudo-atoms");

    if (_atoms[idx].number == ELEM_TEMPLATE)
        throw Error("getAtomValence() does not work on template atoms");

    if (_atoms[idx].number == ELEM_RSITE)
        throw Error("getAtomValence() does not work on R-sites");

    // Requirement 6 of #3617. Checked ahead of the cached valence because it is a property
    // of the bonding around the atom, not of the valence number: an explicitly specified
    // valence must not hide the fact that the atom carries impossible dative bonds.
    if (!_ignore_bad_valence)
        _checkDativeValence(idx);

    if (_valence.size() > idx && _valence[idx] >= 0)
        return _valence[idx];

    if (isNitrogenV5(idx))
    {
        _valence.expandFill(idx + 1, -1);
        _valence[idx] = 4;
        return 4;
    }

    const _Atom& atom = _atoms[idx];

    int conn = getAtomConnectivity_noImplH(idx);

    if (conn < 0)
    {
        int min_conn, n_arom;

        calcAromaticAtomConnectivity(idx, n_arom, min_conn);

        int val = Element::calcValenceOfAromaticAtom(atom.number, atom.charge, n_arom, min_conn);

        if (val >= 0)
        {
            _valence.expandFill(idx + 1, -1);
            _valence[idx] = val;
            return val;
        }

        if (_ignore_bad_valence)
        {
            val = min_conn;
            _valence.expandFill(idx + 1, -1);
            _valence[idx] = val;
            return val;
        }
        else
            throw Element::Error("can not calculate valence of %s (%d aromatic bonds, min connectivity %d, charge %d)", Element::toString(atom.number), n_arom,
                                 min_conn, atom.charge);
    }

    int radical = -1;
    int impl_h = -1;
    int valence;
    bool unusual_valence = false;

    if (_radicals.size() > idx && _radicals[idx] >= 0)
        radical = _radicals[idx];

    if (_implicit_h.size() > idx && _implicit_h[idx] >= 0)
    {
        impl_h = _implicit_h[idx];

        if (radical == -1)
        {
            // SMILES brackets like [CH2] or [C] supply implicit H but not radical. Try the
            // three possible radical states first against drawn connectivity (standard atoms
            // like [SiH4]/[CH2]/[CH3]), then against conn+impl_h with normal_impl_h=0 for
            // hyper-valent atoms like [PH5] / [PH4] where the H count is the explicit valence.
            const auto& vm = ValenceModel::instance(_valence_mode);
            const int radicals[] = {0, int(RADICAL_SINGLET), int(RADICAL_DOUBLET)};
            for (int r : radicals)
            {
                if (fitsValenceModel(vm, atom.number, atom.charge, r, conn, impl_h, valence))
                {
                    radical = r;
                    break;
                }
            }
            if (radical == -1)
            {
                for (int r : radicals)
                {
                    if (fitsValenceModel(vm, atom.number, atom.charge, r, conn + impl_h, 0, valence))
                    {
                        radical = r;
                        valence = conn + impl_h;
                        unusual_valence = true;
                        break;
                    }
                }
            }
            if (radical == -1 && atom.number == ELEM_C) // [C], [CH]
            {
                radical = 0;
                valence = conn + impl_h;
                unusual_valence = true;
            }
            else if (radical == -1 && abs(atom.charge) == 1 && (atom.number == ELEM_N || atom.number == ELEM_O)) // [N+], [O-]
            {
                radical = 0;
                valence = conn + impl_h;
                unusual_valence = true;
            }

            if (radical != -1)
            {
                _radicals.expandFill(idx + 1, -1);
                _radicals[idx] = radical;
            }
        }
        else
        {
            // CML / extended SMILES paths know both impl_h and radical. Use the model's
            // standard valence when it agrees; fall back to conn+impl_h otherwise.
            const auto& vm = ValenceModel::instance(_valence_mode);
            if (!fitsValenceModel(vm, atom.number, atom.charge, radical, conn, impl_h, valence))
            {
                valence = conn + impl_h;
                unusual_valence = true;
            }
        }
    }
    else
    {
        if (radical == -1)
        {
            // CML with no implicit-H and no radical: pick the first radical state the model
            // accepts as standard. Hybrid contract guarantees fitsValenceModel() returns
            // true only for genuinely accepted configurations.
            const auto& vm = ValenceModel::instance(_valence_mode);
            int impl_h_out = 0;
            for (int r : {0, int(RADICAL_SINGLET), int(RADICAL_DOUBLET)})
            {
                if (vm.calcValence(atom.number, atom.charge, r, conn, valence, impl_h_out, false))
                {
                    radical = r;
                    impl_h = impl_h_out;
                    break;
                }
            }
            if (radical == -1)
                throw Element::Error("can not calculate valence on %s, charge %d, connectivity %d", Element::toString(atom.number), atom.charge, conn);
            _radicals.expandFill(idx + 1, -1);
            _radicals[idx] = radical;
        }
        else
        {
            // no information about implicit H, but sure about radical --
            // this is a commmon situtation for Molfiles or non-bracketed SMILES atoms.
            // Will throw an error on 5-valent carbon and such.
            if (_ignore_bad_valence)
            {
                ValenceModel::instance(_valence_mode).calcValence(atom.number, atom.charge, radical, conn, valence, impl_h, false);
            }
            else
            {
                ValenceModel::instance(_valence_mode).calcValence(atom.number, atom.charge, radical, conn, valence, impl_h, true);
            }
        }

        _implicit_h.expandFill(idx + 1, -1);
        _implicit_h[idx] = impl_h;
    }

    _valence.expandFill(idx + 1, -1);
    _valence[idx] = valence;

    if (unusual_valence)
        _atoms[idx].explicit_valence = ExplicitValence::FROM_H_COUNT;

    return valence;
}

int Molecule::getAtomRadical(int idx)
{
    if (_atoms[idx].number == ELEM_PSEUDO)
        throw Error("getAtomRadical() does not work on pseudo-atoms");

    if (_atoms[idx].number == ELEM_RSITE)
        throw Error("getAtomRadical() does not work on R-sites");

    if (_atoms[idx].number == ELEM_TEMPLATE)
        throw Error("getAtomRadical() does not work on template atoms");

    if (_radicals.size() > idx && _radicals[idx] >= 0)
        return _radicals[idx];

    getAtomValence(idx);

    if (_radicals.size() > idx && _radicals[idx] >= 0)
        return _radicals[idx];

    // getAtomValence() did not help: now we know that
    // this is either an aromatic atom or 5-valence nitrogen;
    // in any case, radical is zero.

    _radicals.expandFill(idx + 1, -1);
    _radicals[idx] = 0;
    return 0;
}

Molecule::ValenceKeeper::ValenceKeeper(Molecule& molecule, int atom_idx)
    : _molecule(molecule), _atom_idx(atom_idx), _implicit_h(_stored(molecule._implicit_h, atom_idx)), _valence(_stored(molecule._valence, atom_idx)),
      _radical(_stored(molecule._radicals, atom_idx)), _explicit_valence(molecule._atoms[atom_idx].explicit_valence)
{
}

Molecule::ValenceKeeper::~ValenceKeeper()
{
    _restore(_molecule._implicit_h, _atom_idx, _implicit_h);
    _restore(_molecule._valence, _atom_idx, _valence);
    _restore(_molecule._radicals, _atom_idx, _radical);
    _molecule._atoms[_atom_idx].explicit_valence = _explicit_valence;
}

int Molecule::ValenceKeeper::_stored(const Array<int>& values, int atom_idx)
{
    return atom_idx < values.size() ? values[atom_idx] : -1;
}

void Molecule::ValenceKeeper::_restore(Array<int>& values, int atom_idx, int value)
{
    if (atom_idx < values.size())
        values[atom_idx] = value;
}

int Molecule::getStoredRadical(int idx) const
{
    if (_radicals.size() > idx && _radicals[idx] >= 0)
        return _radicals[idx];

    return 0;
}

void Molecule::saveBondOrders(Molecule& mol, Array<int>& orders)
{
    orders.copy(mol._bond_orders);
}

void Molecule::loadBondOrders(Molecule& mol, Array<int>& orders)
{
    mol._bond_orders.copy(orders);
    mol.updateEditRevision();
}

int Molecule::getAtomSubstCount(int idx)
{
    int i, res = 0;
    const Vertex& vertex = getVertex(idx);

    for (i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
    {
        if (_atoms[vertex.neiVertex(i)].number != ELEM_H)
            res++;
    }

    return res;
}

int Molecule::getAtomRingBondsCount(int idx)
{
    int i, res = 0;
    const Vertex& vertex = getVertex(idx);

    for (i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
    {
        if (getEdgeTopology(vertex.neiEdge(i)) == TOPOLOGY_RING)
            res++;
    }

    return res;
}

bool Molecule::isSaturatedAtom(int idx)
{
    int i;
    const Vertex& vertex = getVertex(idx);

    for (i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
        if (getBondOrder(vertex.neiEdge(i)) != BOND_SINGLE)
            return false;

    return true;
}

int Molecule::getBondOrder(int idx) const
{
    return _bond_orders[idx];
}

int Molecule::getBondTopology(int idx)
{
    return getEdgeTopology(idx);
}

int Molecule::getExplicitValence(int idx)
{
    if (isExplicitValenceSet(idx))
        return _valence[idx];

    if (_atoms[idx].number == ELEM_PSEUDO || _atoms[idx].number == ELEM_RSITE || _atoms[idx].number == ELEM_TEMPLATE)
        return -1;

    // try to calculate explicit valence from hydrogens, as in elemental carbon [C]
    try
    {
        getAtomValence(idx);
    }
    catch (Element::Error&)
    {
        return -1;
    }

    if (isExplicitValenceSet(idx))
        return _valence[idx];

    return -1;
}

bool Molecule::atomNumberBelongs(int idx, const int* numbers, int count)
{
    int number = _atoms[idx].number;
    int i;

    for (i = 0; i < count; i++)
        if (number == numbers[i])
            return true;

    return false;
}

bool Molecule::possibleAtomNumber(int idx, int number)
{
    return _atoms[idx].number == number;
}

bool Molecule::possibleAtomNumberAndCharge(int idx, int number, int charge)
{
    return _atoms[idx].number == number && _atoms[idx].charge == charge;
}

bool Molecule::possibleAtomNumberAndIsotope(int idx, int number, int isotope)
{
    return _atoms[idx].number == number && _atoms[idx].isotope == isotope;
}

bool Molecule::possibleAtomIsotope(int idx, int isotope)
{
    return _atoms[idx].isotope == isotope;
}

bool Molecule::possibleAtomCharge(int idx, int charge)
{
    return _atoms[idx].charge == charge;
}

void Molecule::getAtomDescription(int idx, Array<char>& description)
{
    _Atom& atom = _atoms[idx];
    ArrayOutput output(description);

    if (atom.isotope != 0)
        output.printf("%d", atom.isotope);

    if (isPseudoAtom(idx))
        output.printf("%s", getPseudoAtom(idx));
    else if (isTemplateAtom(idx))
        output.printf("%s", getTemplateAtom(idx));
    else
        output.printf("%s", Element::toString(atom.number));

    if (atom.charge == -1)
        output.printf("-");
    else if (atom.charge == 1)
        output.printf("+");
    else if (atom.charge > 0)
        output.printf("+%d", atom.charge);
    else if (atom.charge < 0)
        output.printf("-%d", -atom.charge);

    output.writeChar(0);
}

void Molecule::getBondDescription(int idx, Array<char>& description)
{
    ArrayOutput output(description);

    switch (_bond_orders[idx])
    {
    case BOND_SINGLE:
        output.printf("single");
        return;
    case BOND_DOUBLE:
        output.printf("double");
        return;
    case BOND_TRIPLE:
        output.printf("triple");
        return;
    case BOND_AROMATIC:
        output.printf("aromatic");
        return;
    }
}

bool Molecule::possibleBondOrder(int idx, int order)
{
    return _bond_orders[idx] == order;
}

int Molecule::addAtom(int number)
{
    int idx = _addBaseAtom();
    _atoms.expand(idx + 1);
    return resetAtom(idx, number);
}

int Molecule::resetAtom(int idx, int number)
{
    updateEditRevision();

    memset(&_atoms[idx], 0, sizeof(_Atom));
    _atoms[idx].number = number;
    _validateVertexConnectivity(idx, false);
    return idx;
}

int Molecule::addBond(int beg, int end, int order)
{
    updateEditRevision();
    int idx = _addBaseBond(beg, end);

    _bond_orders.expand(idx + 1);
    _bond_orders[idx] = order;

    _aromaticity.clear();
    _aromatized = false;

    _validateVertexConnectivity(beg, false);
    _validateVertexConnectivity(end, false);

    return idx;
}

int Molecule::addBond_Silent(int beg, int end, int order)
{
    updateEditRevision();
    int idx = _addBaseBond(beg, end);

    _bond_orders.expand(idx + 1);
    _bond_orders[idx] = order;

    _aromaticity.clear();
    _aromatized = false;

    return idx;
}

bool Molecule::isPseudoAtom(int idx)
{
    return _atoms[idx].number == ELEM_PSEUDO;
}

const char* Molecule::getPseudoAtom(int idx)
{
    const _Atom& atom = _atoms[idx];

    if (atom.number != ELEM_PSEUDO)
        throw Error("getPseudoAtom(): atom #%d is not a pseudoatom", idx);

    const char* res = _pseudo_atom_values.at(atom.pseudoatom_value_idx);

    if (res == 0)
        throw Error("pseudoatom string is zero");

    return res;
}

bool Molecule::isTemplateAtom(int idx) const
{
    return _atoms[idx].number == ELEM_TEMPLATE;
}

int Molecule::getTemplateAtomOccurrence(int idx) const
{
    const _Atom& atom = _atoms[idx];

    if (atom.number != ELEM_TEMPLATE)
        throw Error("getTemplateAtomOccurrence(): atom #%d is not a template atom", idx);

    return atom.template_occur_idx;
}

BaseMolecule* Molecule::neu() const
{
    return new Molecule();
}

PtrReusablePool<BaseMolecule>::Factory Molecule::poolFactory()
{
    return {std::type_index(typeid(Molecule)), [](void*) { return std::unique_ptr<BaseMolecule>(std::make_unique<Molecule>()); }};
}

bool Molecule::bondStereoCare(int idx)
{
    if (!cis_trans.exists())
        return false;
    // In ordinary molecule all bond's stereoconfigurations are important
    return cis_trans.getParity(idx) != 0;
}

bool Molecule::aromatize(const AromaticityOptions& options)
{
    updateEditRevision();
    bool arom_found = MoleculeAromatizer::aromatizeBonds(*this, options);
    _aromatized = true;
    return arom_found;
}

bool Molecule::dearomatize(const AromaticityOptions& options)
{
    updateEditRevision();
    return MoleculeDearomatizer::dearomatizeMolecule(*this, options);
}

int Molecule::getAtomMaxH(int idx)
{
    return getAtomTotalH(idx);
}

int Molecule::getAtomMinH(int idx)
{
    return getAtomTotalH(idx);
}

int Molecule::getAtomTotalH(int idx)
{
    if (_total_h.size() > idx && _total_h[idx] >= 0)
        return _total_h[idx];

    int i, h = getImplicitH(idx);

    const Vertex& vertex = getVertex(idx);

    for (i = vertex.neiBegin(); i != vertex.neiEnd(); i = vertex.neiNext(i))
        if (getAtomNumber(vertex.neiVertex(i)) == ELEM_H)
            h++;

    _total_h.expandFill(idx + 1, -1);
    _total_h[idx] = h;

    return h;
}

bool Molecule::isRSite(int atom_idx)
{
    return _atoms[atom_idx].number == ELEM_RSITE;
}

dword Molecule::getRSiteBits(int atom_idx)
{
    if (_atoms[atom_idx].number != ELEM_RSITE)
        throw Error("getRSiteBits(): atom #%d is not an r-site", atom_idx);
    return _atoms[atom_idx].rgroup_bits;
}

void Molecule::setRSiteBits(int atom_idx, int bits)
{
    if (_atoms[atom_idx].number != ELEM_RSITE)
        throw Error("setRSiteBits(): atom #%d is not an r-site", atom_idx);
    _atoms[atom_idx].rgroup_bits = bits;
    updateEditRevision();
}

void Molecule::allowRGroupOnRSite(int atom_idx, int rg_idx)
{
    if (_atoms[atom_idx].number != ELEM_RSITE)
        throw Error("allowRGroupOnRSite(): atom #%d is not an r-site", atom_idx);

    if (rg_idx < 1 || rg_idx > 32)
        throw Error("allowRGroupOnRSite(): rgroup number %d is invalid", rg_idx);

    rg_idx--;

    _atoms[atom_idx].rgroup_bits |= (1 << rg_idx);
    updateEditRevision();
}

void Molecule::invalidateHCounters()
{
    _implicit_h.clear();
    _total_h.clear();
    _connectivity.clear();
    for (const int i : vertices())
        _atoms[i].explicit_impl_h = false;
}

void Molecule::checkForConsistency(Molecule& mol)
{
    // Try to restore hydrogens in aromatic cycles first
    mol.restoreAromaticHydrogens();

    for (int i : mol.vertices())
    {
        if (mol.isPseudoAtom(i) || mol.isRSite(i) || mol.isTemplateAtom(i))
            continue;

        // check that we are sure about valence
        // (if the radical is not set, it is calculated from the valence anyway)
        mol.getAtomValence(i);

        // check that we are sure about implicit H counter and valence
        mol.getImplicitH(i);
    }
}

bool Molecule::isAromatized()
{
    return _aromatized;
}

bool Molecule::shouldWriteHCount(Molecule& mol, int idx)
{
    return shouldWriteHCountEx(mol, idx, 0);
}

// Moved this method here to supply both Smiles and CML savers
bool Molecule::shouldWriteHCountEx(Molecule& mol, int idx, int h_to_ignore)
{

    if (mol.isPseudoAtom(idx) || mol.isRSite(idx) || mol.isTemplateAtom(idx))
        return false;

    bool aromatic = (mol.getAtomAromaticity(idx) == ATOM_AROMATIC);

    int atom_number = mol.getAtomNumber(idx);
    int charge = mol.getAtomCharge(idx);

    // We should write the H count if it is less than the normal (lowest valence)
    // count, like in atoms with radicals.
    if (mol.getAtomRadical_NoThrow(idx, -1) > 0)
        return true;

    // Should we write the H count for an aromatic atom or not?
    // In a better world, we would have been checking that the hydrogens
    // 'make difference' by de-aromatizing the molecule and comparing
    // the hydrogen counts in the de-aromatized atoms with the atoms we
    // are writing now.
    // In the real world, de-aromatization is complicated and takes time,
    // so we write hydrogen counts on all aromatic atoms, except
    // uncharged C and O with no radicals whose number of hydrogens
    // follows from their degree. That is all a reader can tell where the
    // aromatic system has no Kekule structure, as a pi system delocalised
    // onto its attachment group: the ends of a delocalised allyl get their
    // count.
    //
    // Also handle some degerate cases with invalid valences like C[c]1(C)ccccc1
    // and store implicit hydrogens for unusual situations
    if (aromatic)
    {
        if (atom_number != ELEM_C && atom_number != ELEM_O)
            return true;
        if (charge != 0)
            return true;
        int n_arom, min_conn;
        mol.calcAromaticAtomConnectivity(idx, n_arom, min_conn);
        if (atom_number == ELEM_C)
        {
            // Ensure that there can be double bond connected
            // But do not save for O=c1ccocc1
            if (min_conn > 3 && mol.getVertex(idx).degree() > 3)
                return true; // Unusual aromatic Carbon atom
        }
        if (atom_number == ELEM_O)
        {
            // Ensure that there can be double bond connected
            if (min_conn != 2)
                return true; // Unusual aromatic Oxigen atom
        }

        if (mol.aromaticHCountDiffersFromDegree(idx, h_to_ignore))
            return true;
    }

    // We also should write the H count if it exceeds the normal (lowest valence)
    // count, like in [PH5]
    int normal_val, normal_hyd;

    int impl_h = mol.getImplicitH_NoThrow(idx, -1);
    if (impl_h >= 0)
        impl_h += h_to_ignore;
    if (mol.isNitrogenV5(idx))
    {
        normal_val = 4;
        normal_hyd = 0;
    }
    else
    {
        if (impl_h < 0)
            return false; // can not write an undefined H count

        int conn = mol.getAtomConnectivity_noImplH(idx) - h_to_ignore;

        if (conn < 0)
            return false; // this is an aromatic atom -- dealed with that before

        // Non-standard valence must round-trip through SMILES explicit H count; otherwise
        // organometallic aromatic atoms lose their H on save. The `nonStandard` flag — not
        // the return value — is the authoritative signal here. Use this molecule's own
        // ValenceMode so save-time analysis matches load-time impl_h calculation
        // (otherwise bare main-group metals like [Li] mismatch and emit hydrogenCount="0").
        bool nonStandard = false;
        const auto& vm = ValenceModel::instance(mol.getValenceMode());
        if (!vm.calcValence(atom_number, charge, 0, conn, normal_val, normal_hyd, false, &nonStandard) || nonStandard)
            return true;
    }

    if (impl_h != normal_hyd)
        return true;

    return false;
}

void Molecule::invalidateAtom(int index, int mask)
{
    BaseMolecule::invalidateAtom(index, mask);
}

bool Molecule::standardize(const StandardizeOptions& options)
{
    updateEditRevision();
    return MoleculeStandardizer::standardize(*this, options);
}

bool Molecule::ionize(float ph, float ph_toll, const IonizeOptions& options)
{
    updateEditRevision();
    return MoleculeIonizer::ionize(*this, ph, ph_toll, options);
}

bool Molecule::isPossibleFischerProjection(const char* /*options*/)
{
    if (!BaseMolecule::hasCoord(*this) || BaseMolecule::hasZCoord(*this))
        return false;

    for (auto i : edges())
    {
        if (getBondDirection(i) > 0)
            return false;
    }

    for (auto i : vertices())
    {
        if ((getAtomNumber(i) == ELEM_C) && (getVertex(i).degree() == 4))
        {
            const Vertex& v = getVertex(i);
            Vec3f& central_atom = getAtomXyz(i);
            Vec3f nei_coords[4];
            int nei_count = 0;
            for (auto j : v.neighbors())
            {
                nei_coords[nei_count++] = getAtomXyz(v.neiVertex(j));
            }

            float angle;
            Vec3f bond1, bond2;
            int ncount = 0;
            for (auto j = 0; j < 4; j++)
            {
                if (j == 3)
                {
                    bond1.diff(nei_coords[3], central_atom);
                    bond1.normalize();
                    bond2.diff(nei_coords[0], central_atom);
                    bond2.normalize();
                    Vec3f::angle(bond1, bond2, angle);
                }
                else
                {
                    bond1.diff(nei_coords[j], central_atom);
                    bond1.normalize();
                    bond2.diff(nei_coords[j + 1], central_atom);
                    bond2.normalize();
                    Vec3f::angle(bond1, bond2, angle);
                }

                if ((fabs(angle - M_PI / 2.f) < EPSILON) || (fabs(angle - M_PI) < EPSILON))
                    ncount++;
            }
            if (ncount == 4)
            {
                return true;
            }
        }
    }
    return false;
}

#ifdef _MSC_VER
#pragma warning(pop)
#endif
