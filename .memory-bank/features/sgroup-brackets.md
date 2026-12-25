# Brackets of polymer S-groups

> **Read when:** a ticket is about where the brackets of a repeating unit, copolymer, component, mixture,
> formulation, generic group or another polymer type (monomer, mer, crosslink, modification, graft, any) stand,
> or when they appear or move.
> **Skip when:** the question is about superatoms, multiple groups or data S-groups (those are
> [sgroup-data-values.md](./sgroup-data-values.md)), or about how the brackets and labels look in a picture:
> that is [sgroup-rendering.md](./sgroup-rendering.md).

## Problem

A polymer structure from KET, or a MOL file written without bracket coordinates, has S-groups with no brackets
or with zero-length placeholders. Before this change `layout()` placed brackets for repeating units only and
left those of copolymers, components, mixtures and formulations where the atoms had been, and `clean2d()`
moved no brackets at all. Brackets must show which atoms belong to a group, in the same place whichever way
the structure arrived.

Until Indigo 1.52 a generic group and the polymer types MON, MER, CRO, MOD, GRA and ANY got no brackets of their
own: a MOL file without bracket coordinates or a KET document left them without any, and brackets read from a file
stayed where the atoms had been after `layout()` and `clean2d()`. Unfolding and folding hydrogens, `normalize()`,
aligning atoms and the standardizer's centering left the brackets of every type where they were, so the new
hydrogens or the moved atoms stood outside them and the brackets of a group that lost hydrogens stood wide of its
atoms.

Until Indigo 1.52 brackets read from a file stayed where the file had them, slanted, horizontal, far from the atoms or
a single one, while Ketcher has brackets along the left and right sides of a group only. The distances of the brackets
Indigo placed were those for bonds of length 1.0 at any scale, so in a drawing with short bonds they stood far from the
atoms, and with long ones they ran through the labels.

## Interface

Nothing to call. Brackets are computed when a structure is loaded from MOL, KET, CDX, CDXML or CML, after `layout()`
and after `clean2d()` of a molecule, a selection, a reaction or a pathway, and after `unfoldHydrogens()`,
`foldHydrogens()`, `normalize()` and `alignAtoms()`. They are saved to MOL V2000 (`M  SDI`) and V3000 (`BRKXYZ`), and
to CDX and CDXML as bracket graphics, where a group that has none, as from CXSMILES, gets them computed on the way out
([cdx-sgroups.md](./cdx-sgroups.md)). `layout()` measures atom labels at the session's `render-font-size` (with
`render-font-size-unit`) and `render-label-mode`.

## Expected behaviour

A bond length below is the mean length of the bonds of the structure, the copies of the atoms of a multiple group left
out, and 1.0 without bonds, since Indigo 1.52; `layout()` and the layouts of reactions and pathways take 1.0, the
length they draw bonds at.

**When** a bracketed S-group (SRU, COP, COM, MIX, FOR, and since Indigo 1.52 GEN, MON, MER, CRO, MOD, GRA and ANY)
has no brackets, or a zero-length one among them, **then** it gets two vertical brackets in their place, 0.1 bond
lengths left and right of the box of its atom labels, running from 0.3 below that box to 0.3 above it, the opening
bracket on the left.

**When** a group is nested in another, **then** the parent's brackets stand 0.4 left and right of the child's
brackets and 0.3 above and below them, or 0.1 and 0.3 outside the parent's own atoms where those reach
further, in bond lengths too.

**When** `layout()` runs with `render-font-size` or `render-label-mode` set, **then** the labels are measured
at that font and in that mode, and the brackets move out with wider labels. Without the options, and always
on load and in `clean2d()`, labels are measured at the renderer's default font, 0.4 of a bond length, in the
terminal-hetero mode.

**When** a structure is loaded from MOL V2000 or V3000, CDX, CDXML or CML, **then** a bracketed group with atoms keeps
the brackets of the file if they fit it, wherever exactly they stand, and otherwise gets a pair by these rules in their
place, since Indigo 1.52. Brackets fit a group when there are two, both vertical, both at the height of its atoms, one
to the left and one to the right of all its atoms and of the brackets of the groups nested in it, and neither touches a
label of its atoms, measured at the default font. A bracket counts as vertical when one end stands aside from the other
by no more than 1 % of its height, and keeps that slant. A contracted superatom whose atoms are all in the group counts
as one point, where a picture shows its label. So slanted and horizontal brackets, a single one, three, a pair above the
atoms and a pair with an atom outside it are replaced. The bracket style is kept either way, but for a generic group
from CDX and CDXML, which always gets a new pair, a square one. A structure of two or more atoms that all stand at one
point, as in a file without coordinates, keeps the brackets of the file. The brackets of a multiple group and a
superatom are read from MOL and CML as they are.

**When** a group of a CML file names an attachment point, an atom `*`, among its atoms, **then** the group is loaded
without it, since Indigo 1.52: Indigo keeps no such atom in the structure. Before, the file was loaded, and saving it to
MOL, KET or CDXML or drawing it failed.

**When** a structure is saved to MOL after `layout()` and loaded back, **then** its brackets come back in the same
place, also those that `render-font-size` or `render-label-mode` moved out. Brackets placed for smaller labels than the
default ones are replaced when a default label touches one of them: a file does not say which labels they were placed
for. CDX, CDXML and CML bring back the brackets of the groups they carry the same way
([cdx-sgroups.md](./cdx-sgroups.md) and the limitations below); from CDX and CDXML the drawing as a whole may come back
shifted.

**When** brackets are set through the API, which takes them for a repeating unit, a generic group and a multiple group
only, **then** they are kept as they are while the atoms of their group do not move, even when they do not follow these
rules. On a repeating unit and a generic group, a turn, a mirror or a scale by `alignAtoms()` replaces them even when
the atoms of the group stay. Saved to MOL or CML and loaded back, those of a repeating unit and a generic group stay
when they fit the group, and those of a multiple group always. CDX and CDXML carry those of a repeating unit only, KET
none.

**When** `layout()` or `clean2d()` moves the atoms of a group, **then** the group gets new brackets; a second
`layout()` of the same structure moves them no more.

**When** `unfoldHydrogens()` adds hydrogens to the atoms of a bracketed group, **then** the group gets new brackets
around them, and **when** `foldHydrogens()` or `normalize()` removes them, **then** it gets new brackets around the
atoms left, both since Indigo 1.52, brackets set through the API included. A group that gained or lost none keeps its
brackets. Without a parent link in the file, a group is then nested in the smallest group that holds its atoms with
their hydrogens.

**When** `alignAtoms()` turns, mirrors or scales the structure, **then** every bracketed group that has atoms gets new
brackets, brackets set through the API included, also a group whose own atoms stay, as on the axis of a mirror; the
brackets of the other S-group types and of a bracketed group without atoms turn or mirror, shift and scale with the
atoms. **When** it only shifts the structure, as an alignment of one atom always does, **then** every bracket shifts
with the atoms. **When** the standardizer centres the structure (`standardize-center-molecule`), **then** the brackets
of every group shift with the atoms. All since Indigo 1.52. A bracketed group that has no brackets, as CXSMILES loads
one, gets them from `unfoldHydrogens()`, `foldHydrogens()`, `normalize()` and `alignAtoms()` even when its atoms
neither gain nor lose hydrogens nor move.

**When** a reaction or a pathway is laid out, **then** every bracketed group of a molecule the layout moved or
scaled gets brackets anew by these rules, also with `layout-preserve-existing`; the brackets of other S-group
types move and scale with their molecules.

**When** a structure is saved to MOL, **then** zero-length brackets are not written, for any S-group type; a real
bracket next to one is written. Read back with that one bracket, a bracketed group gets a pair by these rules, and a
multiple group keeps it and is drawn with the renderer's own pair ([sgroup-rendering.md](./sgroup-rendering.md)).

## Guarantees

Deterministic for given coordinates. The two structures pictured in the ticket and the fourteen earlier mock-ups are
pinned to four decimals. A generic group and each of MON, MER, CRO, MOD, GRA and ANY are pinned as loaded and after
`layout()` and `clean2d()`; a generic group, a monomer and a modification nested with a repeating unit, in four pairs; a
generic group and each of MON, MER, CRO, MOD, GRA and ANY read from KET; bracketed groups whose brackets in the file are
turned, horizontal, swapped, nested, far from the atoms, one or three, read from MOL V2000 and V3000, CML and, but for
the swapped ones, CDXML, next to a multiple group and a superatom that keep theirs in MOL and CML; pairs that fit, from
MOL V3000 and CML; pairs with a bracket slanted by less than 1 % of its height, which stay, and by more, which is
replaced; pairs above and below the atoms, across a label and inside the brackets of nested groups; groups of CML that
name attachment points; the formula and the SMILES of a structure with a dative bond inside a bracketed group, and the
valence of atoms of such a group that are charged after the load; pairs around the label of a contracted superatom,
attached by one atom, by two or by none, from MOL V3000, by one from CDXML, and of an expanded one from MOL V3000; a
repeating unit in a copolymer with bonds 1.5 long as loaded and after `layout()`, `unfoldHydrogens()`,
`foldHydrogens()`, `normalize()`, `alignAtoms()` and the export to CDXML; a generic group, a repeating unit, and a
superatom with brackets from the file, after `unfoldHydrogens()`, after unfolding and folding, after `alignAtoms()`
turns, shifts and mirrors them, and after the standardizer's centering; a repeating unit on the axis of a mirror, a
relative value above a bond and a repeating unit without atoms after `alignAtoms()` mirrors them; a repeating unit with
an explicit hydrogen and a charged nitro group after `foldHydrogens()` and `normalize()`; a generic group from CXSMILES,
on atoms without hydrogens, after `unfoldHydrogens()`, `foldHydrogens()`, `normalize()` and `alignAtoms()`; the drawing
of a generic group after `unfoldHydrogens()`; a repeating unit inside two copolymers after `unfoldHydrogens()`.

## Limitations

- The mean is one for the whole structure: when its bonds differ much in length, the distances suit none of its parts.
  A structure without bonds is measured by 1.0 whatever its scale.
- A new pair is placed around the stored atoms of a contracted superatom, though a picture shows only its label, so it
  can take in atoms that are not of the group. A parent whose brackets then no longer enclose the new pair of a nested
  group gets a new pair too.
- Where the label of a contracted superatom stands is stored in CDX and CDXML only. When its atoms are stored away from
  the label, a pair that fits in a CDXML file is replaced after the structure is saved to MOL and loaded back.
- Brackets kept from a file have the distances of the file. They can run through a neighbouring atom or overlap the
  brackets of another group as they did there, and stand closer than 0.4 to the new pair of a nested group.
- After `layout()` of a structure with monomers the bonds are not all 1.0 long, so saved and loaded back its labels are
  measured larger, and a bracket such a label touches is placed again, farther out.
- Nothing outside the group is considered: a bracket can run through a neighbouring atom, the `*` at a chain end or a
  label standing within 0.1 of the group; the labels and repeat patterns of nested groups are not kept clear, and a
  one-atom group without a label gets brackets 0.6 long; after `unfoldHydrogens()` the brackets of a unit in a zigzag
  chain enclose its neighbouring atoms, 0.02 inside at bond length 1.0, since the hydrogens of its end atoms with their
  labels and the margin reach 0.88 toward neighbours 0.87 away horizontally.
- Labels are measured with an estimated glyph width, 0.7 of the font size per character; the font type is
  not consulted.
- A picture draws a multiple group collapsed, and an atom of its unit can get a label there that the structure's
  atom has not: a bracket placed next to that atom can run through the label.
- Two groups with the same atoms and no parent link in the file get coinciding brackets.
- A group inside two groups that are not nested in each other is spaced only from its parent: a bracket of the
  other one can coincide with its own.
- A parent-link loop in a MOL file loads, but saving and cloning the structure still crash (pre-existing).
- `setXYZ()` leaves the brackets of the atom's groups where they were. CXSMILES loads its groups without brackets: a
  MOL converted from it has no `M  SDI` for them.
- Of the bracketed groups, CMF, the format Bingo stores structures in, carries only repeating units and generic groups:
  copolymers, components, mixtures, monomers and the rest are lost with their brackets. The brackets it carries come
  back where they were, but not their style: round ones come back square.
- CML carries the brackets of repeating units and generic groups; a CML file written with another bracketed type does
  not load. It also loses `*` atoms on load, so a unit that ended at them gets end labels and can get a new, wider pair.
- Folding a hydrogen that stands outside a group but is bonded to one of its atoms leaves the brackets of the group
  as they were: the label of that atom, which then shows one hydrogen more, can run through a bracket.
- The layout of a reaction can put the components of a mixture so close that their brackets overlap.
- A multiple group inside a bracketed group is not re-placed by `clean2d()`, so its parent may stretch to its
  old brackets.
