# Brackets and labels of S-groups in a picture

> **Read when:** a ticket is about how an S-group looks in PNG, SVG, PDF or EMF: its brackets, their hooks, its
> label or its repeat pattern.
> **Skip when:** the question is where the brackets stand in the structure: that is
> [sgroup-brackets.md](./sgroup-brackets.md).

Verified on 2026-11-13. Since Indigo 1.51.

## Problem

A picture showed the brackets and the label of repeating units, multiple groups, superatoms and generic groups
only. A copolymer, a component, a mixture or a formulation had its brackets in the file and nothing in the
picture: a block copolymer of two repeating units showed the two inner pairs with `n` and nothing around them.
A structure without bracket coordinates got a pair placed by rules of the renderer's own, not those of the
layout, and the hooks of a bracket grew with its length. Until Indigo 1.52 the polymer types MON, MER, CRO, MOD, GRA
and ANY were not drawn, and round and curly brackets were drawn as square ones.

## Interface

Nothing to call: every rendering of a molecule or a reaction, in every output format, with no option.

## Expected behaviour

**When** a bracketed S-group (repeating unit, copolymer, component, mixture, formulation, and since Indigo 1.52
monomer, mer, crosslink, modification, graft and any polymer) has two or more brackets, none of zero length, **then**
they are drawn where they are, in any direction. A bracketed group loaded from a file with coordinates has two vertical
ones ([sgroup-brackets.md](./sgroup-brackets.md)); other directions come from the API, and for a multiple group from
the file too.

**When** such a group has no brackets, a single one, or a zero-length one among them (CXSMILES, a structure built
through the API), **then** it is drawn with a pair placed by the rules of [sgroup-brackets.md](./sgroup-brackets.md),
at the font and in the label mode of the rendering; the structure itself is not changed. The margins of those rules
are measured in the bond length of the drawing, so the pair does not depend on the bond length of the input. Since
Indigo 1.52 a generic group gets its pair the same way; its hooks stay 0.15 of the bracket's length.

**When** a bracket of a bracketed group or of a multiple group is drawn, **then** its hooks are 0.15 bond lengths
long, perpendicular to the bracket and turned towards the centre of the group's atoms. When such a group has
exactly two brackets, no hook is longer than a third of the distance between their middles, so the hooks of a
narrow pair do not meet. The hooks of generic groups and superatoms stay 0.15 of the bracket's length, as
before, whatever the distance between the brackets.

**When** the bracket style of a group is round or curly (`BRKTYP=PAREN` and `M  SBT` 1 in a molfile, `Round` or
`RoundPair` in CDXML, `parenthetic` and `curly` in KET), **then** its brackets are drawn as arcs or as braces since
Indigo 1.52, for every type drawn with brackets. The shape has the ends and the length of the square bracket along its
line and the depth of its hooks, but no more than half the bracket's length, and is moved outwards by half that depth:
half of it stands inside the line of the square bracket and half outside. Labels and repeat patterns stand where the
square bracket has them.

**When** atom or bond ids are shown, **then** they are the ids of the molecule given to the renderer, also when
it draws from a copy made to place brackets. With a multiple group or a contracted superatom in the structure
they are the ids of the collapsed copy, as before.

**When** a superatom is contracted, **then** its label stands where the file says, otherwise in the middle of its atoms
that are bonded outside it, each counted once, or of all its atoms when none is. Before Indigo 1.52 an atom counted once
for every bond it has outside, in a query always and in a molecule when two atoms of the superatom are bonded to the
same outside atom, so the label can have moved where these atoms have different numbers of outside bonds.

**When** a group has a label, **then** it stands at the lower end of the closing bracket: its top edge level with that
end, its left edge 0.05 bond lengths right of the bracket, horizontal whatever the bracket's direction. The closing
bracket is the rightmost one by its middle, of brackets one above the other the lower one; the lower end is the one
lower on the page, of a horizontal bracket its left end. This holds for brackets stored in any order, swapped in the
file or turned with the molecule. The labels: a repeating unit its label from the file or `n`; a copolymer `co`, or
`alt`, `ran`, `blk` by its subtype; a component `c`, or `cN` by its order; a mixture `mix`; a formulation `f`; since
Indigo 1.52 a monomer `mon`, a mer `mer`, a crosslink `xl`, a modification `mod`, a graft `grf`, any polymer `anyp`; a
multiple group its multiplier. A superatom's label stays where it was: its bottom edge level with the lower end, a
line width right of the bracket. A generic group has no label.

**When** a repeating unit or a copolymer, or since Indigo 1.52 a mer, a crosslink, a modification, a graft or any
polymer, has a repeat pattern other than head-to-tail, **then** `hh` (head-to-head) or `eu` (either, unknown, or not
set) stands at the upper end of the closing bracket: its bottom edge level with that end, the same offset to the
right.

**When** groups are nested, **then** all of them are drawn. Labels and repeat patterns do not move to make room:
they may overlap the bracket of a parent or of a neighbouring group.

**When** a data S-group has a value, **then** it is drawn where its position says, as before, and since Indigo 1.52
also in a structure with a multiple group: the picture collapses that group, which removes atoms, and before Indigo
1.52 every group without atoms went with them. A relative value without atoms of its own, whose parents give it no
frame, is not drawn; before this change it had no position and was not visible either. An attached value (`FIELDDISP`
with `A`, or no `FIELDDISP`) stands right of the first atom of its group. Since Indigo 1.52 the attached value of a
group of exactly two atoms joined by a bond stands at the middle of that bond instead, when it is no longer than the
bond (by the diagonal of its text box) and stays two line widths clear of both atoms and their labels: centred on the
bond, or, when the bond is steeper than about 50 degrees, to the right of it, at least two line widths clear of it. An
attached value of a group with neither atoms nor bonds has no place of its own and is not drawn (since Indigo 1.52);
one of a group with bonds only has no first atom either and is drawn over the structure, as before.

**When** a data S-group holds data of the whole molecule ([molfile-data-sgroups.md](molfile-data-sgroups.md)),
**then** it is not drawn, wherever its position says, nor are the groups without atoms or bonds that go with it,
as before Indigo 1.52. A group with atoms or bonds under it is drawn as if the data were not there.

## Guarantees

Deterministic for given coordinates; the same drawing in PNG, SVG, PDF and EMF. The structures of the
feature's rendering test are pinned as SVG in the integration harness, one reference for the CI platforms,
since the glyphs come from the font built into the renderer; an ARM Mac differs in the sixth decimal of the
coordinates.

## Limitations

- A repeating unit of one atom without a label has brackets 0.2 bond lengths apart: a narrow pair with short
  hooks.
- The hooks of a generic group or a superatom are not shortened for a narrow pair, as before: when its brackets
  stand closer than 0.3 of their length, the hooks meet or cross.
- A bond length is the unit of the drawing, the one the font size and the line width are given in. It is the
  average bond of the input unless the renderer stretches the bonds (a very long atom label, input bonds longer
  than 2.5); there hooks, offsets and margins keep their size and do not grow with the bonds.
- Brackets placed on load are drawn as stored. A loader measures them by the mean bond length of the molecule at the
  default font, so they can differ from the pair the renderer places for the same structure read without brackets: with
  another `render-font-size` or `render-label-mode`, without bonds, with a multiple group or a contracted superatom,
  where the renderer stretches the bonds, and in a reaction, which is drawn at one scale.
- Nothing keeps a label clear of the bracket of a neighbouring group, or a bracket clear of a label standing
  within its margin.
- A multiple group whose file has fewer than two real brackets gets the renderer's own pair, three line widths
  outside its atom labels, as before, not the pair of the layout's rules.
- A value centred on its bond is crossed by the line of the bond: nothing is cleared under the text. Only a value at a
  steep bond stands clear of it. A value that is itself a stroke along a flat bond, such as `-` on a horizontal one,
  merges with its line.
- The picture of an unnamed superatom no longer reserves room for its empty label, so it is a little smaller
  than before.
