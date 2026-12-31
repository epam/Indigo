# Valence and implicit hydrogens

> **Read when:** a ticket is about hydrogen counts, valence errors, or a structure that behaves
> differently after a round trip through another tool.
> **Skip when:** the work does not touch atom state.

<!-- STUB: covers the model selection and the failure contract. The per-element rules themselves are
     in the BIOVIA specifications and in valence_model.cpp; they are not restated here. -->

Anchors verified on `f0cc3c423`.

## Problem

The number of hydrogens on an atom is usually not written in the file — it is derived from the
element, the charge, the radical state and the bonds actually drawn. The rules for deriving it are
not universal: BIOVIA changed them between the 2009 and 2017 specifications, and the two disagree
about real structures. Indigo therefore does not have "the" hydrogen count; it has a hydrogen count
**under a stated model**.

## Interface

`valence-mode`, a string option (`api/c/indigo/src/indigo_options.cpp#"valence-mode"`):

| Value | Meaning |
| --- | --- |
| `biovia-2009`, or `default` | every main-group element gets a full valence calculation |
| `biovia-2017` | only the 22 listed non-metals, plus the Al⁻ exception |

Any other value raises: `invalid valence mode: '<x>' (expected 'biovia-2009', 'biovia-2017', or
'default')` (`api/c/indigo/src/indigo_options.cpp#invalid valence mode`). Reading the option back returns `biovia-2009` or
`biovia-2017` — never `default`.

`ignore-bad-valence`, a boolean option (`api/c/indigo/src/indigo_options.cpp#"ignore-bad-valence"`), suppresses the exception described
below.

The count is read through `indigoCountImplicitHydrogens`
(`api/c/indigo/src/indigo_molecule_operations.cpp#indigoCountImplicitHydrogens`), which reports one atom's count or, given a
molecule, the sum over all atoms.

## Expected behaviour

**When** the option is unset, **then** the 2009 model applies. `default` is a synonym for
`biovia-2009`, not a third behaviour.

**When** a structure is loaded under one model and its hydrogen count read under the other, **then**
the counts may legitimately differ. This is not a bug to be reconciled; it is the reason the option
exists.

**When** an atom's drawn bonds, charge and radical state admit no valid valence, **then**
`Element::Error` is raised with `bad valence on <element> having <n> drawn bonds, charge <c>, and
<r> radical electrons` (`core/indigo-core/molecule/src/valence_model.cpp#bad valence on %s`) — unless
`ignore-bad-valence` is set, in which case the atom keeps an undefined hydrogen count and
`checkmolecule` is expected to surface the problem instead.

**When** a structure loads successfully, **then** nothing has been asserted about its chemical
validity: loading and validation are separate layers, and the loaders accept structures the checkers
reject.

**When** a molecule is saved, **then** the hydrogen count of an uncharged aromatic carbon or oxygen
without a radical is written only where it differs from what the atom's degree tells — one hydrogen
on a carbon with two bonds, none on a carbon with three or on an oxygen
(`core/indigo-core/molecule/molecule.h#aromaticHCountDiffersFromDegree`). A reader works the count of
an aromatic ring out from its Kekule structure; where the aromatic system has none, as a pi system
delocalised onto its attachment group, the degree is all it has. So the ends of a delocalised allyl
and the middle carbon of a delocalised propargyl get their count, a zero included: `implicitHCount`
in KET, an `MRV_IMPLICIT_H` data S-group in MOL V2000 and V3000, a bracket atom in SMILES, and
`NumHydrogens` in CDX and CDXML, which read a zero back for an aromatic carbon
(`core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#A zero hydrogen count is read`). An aromatic
carbon with one bond is always written in brackets in SMILES, as its degree tells nothing.

**When** the aromatic atom is of another element, **then** the same rule holds only for an atom of an
attachment group, whatever its charge or radical: the degree tells its count where it has three
neighbours and nothing elsewhere, so a nitrogen with two bonds or a sulfur with one gets its count, a
zero included, and CDX and CDXML read that zero back. Outside the groups the count of such an atom is
not written when it is zero: a pyridine nitrogen has none, and a reader takes it from the Kekule
structure of the ring.

**When** the explicit valence of an atom is zero, **then** KET writes `explicitValence` as for any other valence: without
it a bare metal of a registered reaction reads back as a hydride.

**When** an atom loses an aromatic neighbour, by a removal or in a part of a ring, **then** the count that
was set for it is unknown (`core/indigo-core/molecule/molecule.h#getImplicitHIfSet`). KET, CDX and CDXML leave it
out, though a saver to KET ignores bad valences and gets a stand-in zero for it; SMILES, MOL and CML refuse such
a structure.

**When** the hydrogen count of an atom that is not aromatic was set and a reader would work out another one, **then** KET
gets `explicitValence`, the valence that follows from the count: Ketcher shows `implicitHCount` as a label of its own next
to the atom, and TlH3 of a CDXML has valence 3 there. `implicitHCount` is written instead where a valence does not stand
for the count: for a bare atom, so that a nitrogen reads back as a nitrogen and not as ammonia, for an atom with a charge
or a radical, which Ketcher takes off the valence and Indigo does not, and for a count that is a property of the atom,
read from a KET or set through the API
(`core/indigo-core/molecule/src/molecule_json_saver.cpp#hCountOfAliphaticAtom`). A valence that the source gives is
written itself, and the count next to it only where the two disagree: a CML atom has both.

**When** explicit hydrogens are removed from an atom and leave it with an unusual valence, **then** KET treats their number
as a count that was set: an atom with a charge or a radical gets `implicitHCount`, any other the valence.

**When** an unusual valence follows from the hydrogen count that was set, **then** it is explicit too
(`core/indigo-core/molecule/molecule.h#isExplicitValenceSet`), so an explicit valence is no proof that the source had
one. Whoever has to tell the two apart asks `core/indigo-core/molecule/molecule.h#getGivenValence`.

**When** the hydrogens of an atom are made explicit and then implicit again, **then** the atom keeps the valence it was
given. A new bond clears the valence, so whoever adds hydrogen atoms puts it back
(`core/indigo-core/molecule/src/base_molecule_properties.cpp#BaseMolecule::unfoldHydrogens`). An atom whose hydrogen
count was set gets the count back in the same way, and one that was no radical does not become one.

**When** no hydrogen count was set for an atom that is not aromatic, **then** KET gets none, whatever its bonds: a
metal with more bonds than its valence allows keeps its bad valence, which `checkmolecule` reports, and does not come
back as a metal without hydrogens.

## Guarantees

- The selected model is a property of the session's options, applied at the point the count is
  computed — not baked into the file at load time.
- The error text above is part of the public contract: integration tests and users read it verbatim.

## Limitations

- The model affects computed hydrogens only. It does not change explicit hydrogens present in the
  file, and it does not rewrite the structure.
- **A client may recompute the count itself and never show Indigo's answer.** Ketcher does exactly
  this — its canvas derives implicit hydrogens from its own JavaScript model and overwrites what
  Indigo returned, so a change of valence model is visible in exported output and not on the canvas.
  When a report says "the editor shows the wrong number of hydrogens", establish which of the two
  models produced the number before looking at this code.
