# Brackets of polymer S-groups

> **Read when:** a ticket is about where the brackets of a repeating unit, copolymer, component, mixture,
> formulation, generic group or another polymer type (monomer, mer, crosslink, modification, graft, any) stand,
> or when they appear or move.
> **Skip when:** the question is about superatoms, multiple groups or data S-groups (those are
> [sgroup-data-values.md](./sgroup-data-values.md)), or about how the brackets and labels look in a picture:
> that is [sgroup-rendering.md](./sgroup-rendering.md).

Verified on 2026-10-28.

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
a single one, while Ketcher has brackets along the left and right sides of a group only.

## Interface

Nothing to call. Brackets are computed when a structure is loaded from MOL, KET, CDX, CDXML or CML, after `layout()`
and after `clean2d()` of a molecule, a selection, a reaction or a pathway, and after `unfoldHydrogens()`,
`foldHydrogens()`, `normalize()` and `alignAtoms()`. They are saved to MOL V2000 (`M  SDI`) and V3000 (`BRKXYZ`), and
to CDX and CDXML as bracket graphics, where a group that has none, as from CXSMILES, gets them computed on the way out
([cdx-sgroups.md](./cdx-sgroups.md)). `layout()` measures atom labels at the session's `render-font-size` (with
`render-font-size-unit`) and `render-label-mode`.

## Expected behaviour

**When** a bracketed S-group (SRU, COP, COM, MIX, FOR, and since Indigo 1.52 GEN, MON, MER, CRO, MOD, GRA and ANY)
has no brackets, or a zero-length one among them, **then** it gets two vertical brackets in their place, 0.1 bond
lengths left and right of the box of its atom labels, running from 0.3 below that box to 0.3 above it, the opening
bracket on the left.

**When** a group is nested in another, **then** the parent's brackets stand 0.4 left and right of the child's
brackets and 0.3 above and below them, or 0.1 and 0.3 outside the parent's own atoms where those reach
further.

**When** `layout()` runs with `render-font-size` or `render-label-mode` set, **then** the labels are measured
at that font and in that mode, and the brackets move out with wider labels. Without the options, and always
on load and in `clean2d()`, labels are measured at the renderer's default font, 0.4 of a bond length, in the
terminal-hetero mode.

**When** a structure is loaded from MOL V2000 or V3000, CDX, CDXML or CML, **then** every bracketed group with atoms
gets its brackets by these rules, whatever brackets the file gives it, since Indigo 1.52: a rotation, a single bracket,
a third one or another distance from the atoms is lost. The bracket style is kept, but for a generic group from CDX and
CDXML, which is always square. A structure of two or more atoms that all stand at one point, as in a file without
coordinates, keeps the brackets of the file. The brackets of a multiple group and a superatom are read from MOL and CML
as they are.

**When** a structure is saved to MOL, CDX, CDXML or CML after `layout()` and loaded back, **then** its brackets come
back in the same place if the labels were measured at the default font and in the default mode. Brackets that
`render-font-size` or `render-label-mode` moved out go back to the place for default labels, since a file does not say
which labels they were placed for; before Indigo 1.52 they stayed.

**When** brackets are set through the API, which takes them for a repeating unit, a generic group and a multiple group
only, **then** they are kept as they are while the atoms of their group do not move, even when they do not follow these
rules. On a repeating unit and a generic group, a turn, a mirror or a scale by `alignAtoms()` replaces them even when
the atoms of the group stay, and so does saving to MOL, KET or CML and loading it back, for a repeating unit also to
CDX and CDXML.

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
`layout()` and `clean2d()`; a generic group, a monomer and a modification nested with a repeating unit, in four pairs;
a generic group and each of MON, MER, CRO, MOD, GRA and ANY read from KET; bracketed groups whose brackets in the file
are turned, horizontal, swapped, nested, far from the atoms, one or three, read from MOL V2000 and V3000, CML and, but
for the swapped ones, CDXML, next to a multiple group and a superatom that keep theirs in MOL and CML; a generic group,
a repeating unit, and a superatom with brackets from the file, after `unfoldHydrogens()`, after unfolding and folding,
after `alignAtoms()` turns, shifts and mirrors them, and after the standardizer's centering; a repeating unit on the
axis of a mirror, a relative value above a bond and a repeating unit without atoms after `alignAtoms()` mirrors them; a
repeating unit with an explicit hydrogen and a charged nitro group after `foldHydrogens()` and `normalize()`; a generic
group from CXSMILES, on atoms without hydrogens, after `unfoldHydrogens()`, `foldHydrogens()`, `normalize()` and
`alignAtoms()`; the drawing of a generic group after `unfoldHydrogens()`; a repeating unit inside two copolymers after
`unfoldHydrogens()`.

## Limitations

- Distances are in the default bond length, 1.0, whatever the bond length of the drawing: a structure drawn
  at another scale gets margins out of proportion.
- Nothing outside the group is considered: a bracket can run through a neighbouring atom, the `*` at a chain end or
  a label standing within 0.1 of the group; the labels and repeat patterns of nested groups are not kept clear, and
  a one-atom group without a label gets brackets 0.6 long; after `unfoldHydrogens()` the brackets of a unit in a
  zigzag chain enclose its neighbouring atoms, 0.02 inside, since the hydrogens of its end atoms with their labels
  and the margin reach 0.88 toward neighbours 0.87 away horizontally.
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
- CMF, the format Bingo stores structures in, gives a structure back with the brackets it was written with.
- Folding a hydrogen that stands outside a group but is bonded to one of its atoms leaves the brackets of the group
  as they were: the label of that atom, which then shows one hydrogen more, can run through a bracket.
- The layout of a reaction can put the components of a mixture so close that their brackets overlap.
- A multiple group inside a bracketed group is not re-placed by `clean2d()`, so its parent may stretch to its
  old brackets.
