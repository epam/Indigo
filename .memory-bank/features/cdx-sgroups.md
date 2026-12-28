> **Read when:** you need what CDX and CDXML carry for polymer S-groups (repeating unit, copolymer, component,
> mixture, formulation): what is read, what is written, what a round trip through them keeps.
> **Skip when:** the question is another kind of bracketed group (multiple group, generic group, superatom), or how
> the reader and the writer are built: that is [../modules/cdxml-sgroups.md](../modules/cdxml-sgroups.md).

<!-- STUB: covers repeating units, copolymers, components, mixtures and formulations. Multiple groups, generic groups,
superatoms and the usages that are not read (monomer, mer, crosslink, graft, modification, any polymer) are not
described. Nothing here was checked in ChemDraw itself: the input side rests on two ChemDraw files and the format
specification. -->

# Polymer S-groups in CDX and CDXML

Since Indigo 1.51.

## Problem

ChemDraw draws a polymer, a mixture or a formulation as a bracketed group: an object that lists the atoms inside the
brackets, with the bracket graphics and the crossing bonds attached to it. Before 1.51 Indigo read only the
repeating unit of these, without its crossing bonds, brackets or their style, skipped a group nested in another, and
wrote none of them: on export the S-groups were dropped without a warning while their atoms stayed. A binary CDX
file whose bracketed group had a repeat pattern did not load at all, and a reaction got one copy of a repeating unit
for each of its crossing bonds.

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
- WHEN a group of one of these usages refers to bracket graphics THEN they give its brackets: a single bracket graphic
  one bracket with the ends it has in the file, a pair graphic the two brackets on the left and right sides of its box.
  Since Indigo 1.52 they stay only when they fit the group: brackets that do not fit, and a group without any, get two
  vertical ones by the rules of [sgroup-brackets.md](./sgroup-brackets.md), which also says when brackets fit. The
  graphics give the bracket style either way: square for `Square` and `SquarePair`, round for `Round`, `RoundPair` and
  an absent `BracketType`; `Curly` and `CurlyPair` are read as square. A group has one style, that of the first bracket
  graphic it refers to.
- WHEN a generic group is read THEN it gets square brackets by those rules, whatever its graphics.
- WHEN a group has no `BracketUsage` or no `PolymerRepeatPattern` of its own THEN the value of its bracket graphics
  is taken; when both have one, the value of the group is. A usage on a bracket graphic counts only when it is one
  of the usages above: with any other the group is read as a group without a usage.
- WHEN a group names a node drawn as an abbreviation (a nickname such as `Ph`, or a fragment node) THEN the atoms
  of the fragment behind it are in the S-group; an atom that the group names both ways counts once.
- WHEN a group of one of these usages names no atom of the file THEN it gives no S-group.
- WHEN the atoms a group names belong to a fragment of an R-group THEN the S-group is in that fragment. A group
  that names an atom or an abbreviation of the molecule itself stays in the molecule.
- WHEN the file is loaded as a reaction THEN one bracketed group gives one S-group, in the reactant, product,
  intermediate or agent whose atoms it names itself. A nested group whose atoms are in another molecule than those
  of its parent goes to that molecule without a parent; a group nested in one that names no atom is read all the
  same, as in a molecule.
- WHEN a group is next to a multiple group, inside it or around it THEN the multiple group is repeated only after
  all the groups are read: a group keeps the crossing bond the repetition replaces, as the bond to the first copy for
  a group inside and the bond from the last copy for a group next to it or around it. The copies join a group of the
  five types that holds all the atoms of the multiple group and more, or the same atoms when the multiple group is
  nested in it. A group of the five types or a generic group over the repeated atoms is not repeated with them.
- WHEN a `GraphicID`, a `BondID`, an `InnerAtomID`, the id of a bracket graphic or a `ComponentOrder` is not a
  whole number from 0 up THEN it is skipped: that bracket or crossing bond is not used, the component is not
  numbered, and the rest of the group is read.
- WHEN `PolymerRepeatPattern` or `BracketType` has a value outside its list THEN the load fails with
  `PolymerRepeatPattern: '<value>' is not a repeat pattern` or `BracketType: '<value>' is not a bracket type`,
  also on a bracket graphic that no group refers to. A `BracketUsage` outside the list is skipped on a bracket
  graphic.

Export:

- WHEN a molecule has an S-group of one of the five types with atoms THEN it is written as a bracketed group on the
  page, with its atoms, its usage (the copolymer subtype included), the repeat pattern of a repeating unit or a
  copolymer (`EitherUnknown` when none is set), the label of a repeating unit and the order of a numbered
  component. A child S-group is written inside the group of its parent. The groups whose parents form a loop, also
  through groups of other types, are written on the page; a group whose parent is in such a loop stays inside it.
- WHEN an S-group has no brackets THEN they are computed first, by the rules of
  [sgroup-brackets.md](./sgroup-brackets.md). A group of a structure of two or more atoms that all stand at one point
  gets none: it is written without bracket graphics, with all its crossing bonds together.
- Each bracket is written as a bracket graphic, `Round` for round brackets and `Square` for any other style, curly
  included, and the group refers to it with its crossing bonds. WHEN a group has two brackets and two crossing bonds
  THEN each bracket gets one of them, since Indigo 1.52: of the two possible pairings, the one with the smaller total
  distance between bonds and brackets; when both totals are equal, as on a vertical chain, the one in the order the
  S-group stores. WHEN the two bonds come from two atoms of the group and cross the same bracket THEN that bracket gets
  both and the other none; a bond that passes beside the end of a bracket does not cross it. WHEN the numbers are other
  THEN a crossing bond goes with the bracket it crosses, or with the nearest one.
- A bracket graphic runs so that the inside of the group, the middle of all its brackets, lies on the right of the
  way from its first end to its second, page y down, whatever order the S-group stores: so ChemDraw writes them, the
  opening bracket upwards and the closing one downwards. A group with one bracket keeps its order.
- The closing bracket, the rightmost one, also carries the usage, the repeat pattern and the label a picture shows
  for the group ([sgroup-rendering.md](./sgroup-rendering.md)), as the object tag `bracketusage` with its text.
- Binary CDX holds the same content as CDXML, in both directions.

## Guarantees

- MOL V3000 → CDXML or CDX → MOL V3000 and KET → CDXML or CDX → KET keep, for every S-group of the five types with
  atoms: type, copolymer subtype, label, repeat pattern, component order, parent (but for the groups of a loop of
  parents), atoms and crossing bonds. The MOL round trips keep the bracket style too, and brackets that fit their group
  keep their place against the atoms, each one turned so that the inside of its group lies on its right; the drawing as
  a whole may come back shifted. The KET round trips keep round brackets round since Indigo 1.52; curly ones come back
  square.
- A file with neither bracketed groups nor bracket graphics is read as before, and a structure without S-groups of
  the five types is written as before. A bracket graphic alone can now fail a load that used to pass: the error
  cases above.

## Limitations

- A repeating unit without a label comes back with the label `n`, and a repeating unit or a copolymer without a
  repeat pattern comes back as either-or-unknown.
- The subtype of a repeating unit is not written: CDX has usages for the subtypes of a copolymer only.
- An S-group without atoms is not written.
- KET collapses a multiple group on saving and drops a crossing bond that touches a copy, so a group next to one
  loses that bond in KET only.
- A multiple group inside another one: the outer group is repeated first, so its copies lack the repetitions of the
  inner one.
- A group nested in a group whose usage is not read gets no parent, and an S-group whose parent is of a type that is
  not written is written on the page.
- R-groups: only the first fragment of an R-group and only the first R-group of a molecule are read back from the
  files Indigo writes (older than these groups), so the groups of the others are lost with them; an attachment
  atom of a fragment is not read back, and a group that held it comes back without it.
- In a reaction a group on a molecule outside the step is skipped. When a group on the page itself, not nested in
  another, has crossing bonds and neither it nor a group nested in it names an atom of a molecule of the step, the
  load fails: `Couldn't find the molecule with atoms matching the bracket <id>`, the id of its first attachment as
  the file writes it.
- A group that refers to a pair graphic after single ones keeps only the brackets of the pair.
- In a molecule with R-groups the outer group decides where the whole tree goes: a group nested in a group of the
  molecule that names only atoms of a fragment gives no S-group.
- A mixture whose atoms are in two reactants stays with the first of them; the component of the second has no
  parent.
- The ids of atoms and bonds and the `BracketedObjectIDs` of a molecule that are not numbers still fail the load
  with `stoi`, as before 1.51; in a reaction so does the id of any object on the page, while a group whose
  `BracketedObjectIDs` hold no number is skipped.
- A `ComponentOrder` above 32767 does not survive binary CDX: the field has 16 bits.
- A `BracketUsage` outside the list on the group itself fails the load with the text of a missing table key.
