> **Read when:** you need what CDX and CDXML carry for polymer S-groups (repeating unit, copolymer, component,
> mixture, formulation): what is read, what is written, what a round trip through them keeps.
> **Skip when:** the question is another kind of bracketed group (multiple group, generic group, superatom), or how
> the reader and the writer are built: that is [../modules/cdxml-sgroups.md](../modules/cdxml-sgroups.md).

<!-- STUB: covers the five S-group types of #3956. Multiple groups, generic groups, superatoms and the usages that
are not read (monomer, mer, crosslink, graft, modification, any polymer, #4065) are not described. Nothing here was
checked in ChemDraw itself: the input side rests on two ChemDraw files and the format specification. -->

# Polymer S-groups in CDX and CDXML

Since Indigo 1.51. Verified on 2026-11-27 at `66361479e`.

## Problem

ChemDraw draws a polymer, a mixture or a formulation as a bracketed group: an object that lists the atoms inside the
brackets, with the bracket graphics and the crossing bonds attached to it. Before 1.51 Indigo read only the
repeating unit of these, without its crossing bonds, brackets or their style, skipped a group nested in another, and
wrote none of them: on export the S-groups were dropped without a warning while their atoms stayed. A binary CDX
file whose bracketed group had a repeat pattern did not load at all (#3960), and a reaction got one copy of a
repeating unit for each of its crossing bonds (#4051).

## Interface

Loading CDXML, binary CDX or base64 CDX as a molecule or a reaction, and saving a molecule or a reaction to them,
through any wrapper. There is no option.

## Expected behaviour

Import:

- WHEN the `BracketUsage` of a bracketed group is `SRU` THEN it is a repeating unit; `Copolymer` a copolymer
  without a subtype; `CopolymerAlternating`, `CopolymerRandom`, `CopolymerBlock` a copolymer with that subtype;
  `Component` a component; `MixtureUnordered` a mixture; `MixtureOrdered` a formulation.
- WHEN a repeating unit has no `SRULabel` THEN its label is `n`. WHEN a repeating unit or a copolymer has no
  `PolymerRepeatPattern` THEN it is head-to-tail. WHEN `ComponentOrder` is 0 or absent THEN the component is not
  numbered.
- WHEN a group holds `crossingbond` objects THEN the bonds they name are the crossing bonds of the S-group.
- WHEN a group is nested in another THEN its S-group is a child of the S-group of that one.
- WHEN a group refers to bracket graphics THEN they give its brackets: a single bracket graphic one bracket with the
  ends it has in the file, a pair graphic the two brackets on the left and right sides of its box. The style is
  square for `Square` and `SquarePair`, round for `Round`, `RoundPair` and an absent `BracketType`; `Curly` and
  `CurlyPair` are read as square. A group has one style, that of the first bracket graphic it refers to.
- WHEN a group has no `BracketUsage` or no `PolymerRepeatPattern` of its own THEN the value of its bracket graphics
  is taken; when both have one, the value of the group is. A usage on a bracket graphic counts only when it is one
  of the usages above: with any other the group is read as a group without a usage.
- WHEN a group refers to no bracket graphic THEN its S-group has no brackets; a layout or a picture places them
  ([sgroup-brackets.md](./sgroup-brackets.md)).
- WHEN a group of one of these usages names no atom of the file THEN it gives no S-group.
- WHEN the atoms a group names belong to a fragment of an R-group THEN the S-group is in that fragment. A group
  that names an atom of the molecule itself stays in the molecule.
- WHEN the file is loaded as a reaction THEN one bracketed group gives one S-group, in the reactant, product or
  intermediate whose atoms it names. A group nested in one that names no atom is read all the same, as in a
  molecule.
- WHEN `PolymerRepeatPattern` or `BracketType` has a value outside its list THEN the load fails with
  `PolymerRepeatPattern: '<value>' is not a repeat pattern` or `BracketType: '<value>' is not a bracket type`,
  also on a bracket graphic that no group refers to. A `BracketUsage` outside the list is skipped on a bracket
  graphic.

Export:

- WHEN a molecule has an S-group of one of the five types with atoms THEN it is written as a bracketed group on the
  page, with its atoms, its usage (the copolymer subtype included), the repeat pattern of a repeating unit or a
  copolymer (`EitherUnknown` when none is set), the label of a repeating unit and the order of a numbered
  component. A child S-group is written inside the group of its parent.
- WHEN an S-group has no brackets THEN they are computed first, by the rules of
  [sgroup-brackets.md](./sgroup-brackets.md). A group whose atoms all stand at one point gets none: it is written
  without bracket graphics, with all its crossing bonds together.
- Each bracket is written as a bracket graphic, `Square` or `Round` by the style, and the group refers to it with
  the crossing bonds that pass through it; a crossing bond that crosses no bracket goes with the nearest one.
- The closing bracket, the rightmost one, also carries the usage, the repeat pattern and the label a picture shows
  for the group ([sgroup-rendering.md](./sgroup-rendering.md)), as the object tag `bracketusage` with its text.
- Binary CDX holds the same content as CDXML, in both directions.

## Guarantees

- MOL V3000 → CDXML or CDX → MOL V3000 and KET → CDXML or CDX → KET keep, for every S-group of the five types with
  atoms: type, copolymer subtype, label, repeat pattern, component order, parent, atoms and crossing bonds. The MOL
  round trips keep the brackets and their style too; the drawing as a whole may come back shifted.
- A file with neither bracketed groups nor bracket graphics is read as before, and a structure without S-groups of
  the five types is written as before. A bracket graphic alone can now fail a load that used to pass: the error
  cases above.

## Limitations

- A repeating unit without a label comes back with the label `n`, and a repeating unit or a copolymer without a
  repeat pattern comes back as either-or-unknown.
- The subtype of a repeating unit is not written: CDX has usages for the subtypes of a copolymer only.
- An S-group without atoms is not written.
- An abbreviation (a nickname node) listed among the objects of a group gives the group no atoms.
- Next to a multiple group (#4065): a crossing bond that the multiplication replaces is lost, and the copies it
  adds do not join the group around them.
- A group nested in a group whose usage is not read gets no parent, and an S-group whose parent is of a type that is
  not written is written on the page.
- R-groups: only the first fragment of an R-group and only the first R-group of a molecule are read back from the
  files Indigo writes (older than these groups), so the groups of the others are lost with them; an attachment
  atom of a fragment is not read back, and a group that held it comes back without it.
- In a reaction only reactants, products and intermediates take groups. A group on an agent above or below the
  arrow, or on a molecule outside the step, is skipped, and when it has crossing bonds the load fails:
  `Couldn't find the molecule with atoms matching the bracket <id>`.
- A group that refers to a pair graphic after single ones keeps only the brackets of the pair.
- A `ComponentOrder` above 32767 does not survive binary CDX: the field has 16 bits.
- A `BracketUsage` outside the list on the group itself fails the load with the text of a missing table key.
