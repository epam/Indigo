> **Read when:** you need what KET carries for S-groups — types, nesting, component order, repeat pattern, bracket
> type, the field and the display of a data S-group — or why a KET document with S-groups fails to load.
> **Skip when:** the question is the molfile side of S-groups ([molfile-data-sgroups.md](molfile-data-sgroups.md)),
> or how the reader is built.

# S-groups in KET

## Problem

KET is the format Ketcher exchanges with Indigo. Polymers, mixtures and formulations drawn for registration reach
MOL through it, so every S-group type, the component order and the nesting of S-groups have to survive
KET ⇄ MOL.

## Interface

Loading a KET document as a molecule or a query, and saving a structure to KET, through any wrapper, the WASM module
or the REST service.

## Expected behaviour

- WHEN an S-group has type `COM`, `MIX` or `FOR` THEN it is read and written; a component keeps its order under
  `componentOrder`.
- WHEN an S-group is a monomer, mer, crosslink, modification, graft or any polymer THEN it is read and written with
  type `MON`, `MER`, `CRO`, `MOD`, `GRA` or `ANY` (since Indigo 1.52; before, the reader and the writer refused them).
- WHEN an S-group has `parentId` THEN its parent is the S-group of the same molecule node whose `id` it is.
- WHEN no S-group of the whole document — molecule nodes, R-group fragments — has `parentId`, as in KET from Ketcher,
  THEN the parent of a group is the smallest group of its node whose atoms strictly contain its atoms, the first of
  two equal ones. A data S-group is nobody's parent; a group without atoms and a group whose atoms equal another's
  get none.
- WHEN a structure with nested S-groups is saved THEN every nested group gets `parentId` and every group referred to
  gets `id`; a structure without nesting is saved without either key, as before Indigo 1.50. A parent and a child without a
  common atom are saved in one molecule node.
- WHEN an S-group has a type in the wrong case or one KET does not carry, an atom or bond the node does not have, an
  atom listed twice, an empty `atoms` while it is not a data S-group, no `mul` or one outside 1–1000 on a multiple
  group, an `id` used twice or below 0, a `parentId` naming no group, a cycle of parents, `componentOrder` on another
  type or below 1, `id` or `parentId` on a query component, a `connectivity` or `subtype` that is not a string, or a
  repeat pattern other than `HT`, `HH`, `EU` or a copolymer subtype other than `ALT`, `RAN`, `BLO`, in capitals
  (Indigo 1.51 took them in any case) THEN the document fails to load, and the message names the group by its
  position in `sgroups` (from 0), its `id` and the molecule node.
- WHEN a repeating unit, a copolymer, one of the six types above or a generic group is read or saved THEN it carries
  `connectivity`; a group saved without a repeat pattern gets `EU`, and a group read without the key is `EU`. A
  generic group carries it since Indigo 1.52, and one whose `connectivity` is not a repeat pattern, which Indigo 1.51
  dropped, fails the load.
- WHEN `connectivity` or `subtype` is given to a type that does not take it THEN it is dropped, like any key outside
  the contract.
- WHEN a data S-group has neither atoms, bonds, crossing bonds nor a parent THEN it is data of the whole structure,
  which KET has no node for: it is saved in the first molecule node, in its place among the S-groups, and read back
  from there, also when the structure has several molecule nodes (since Indigo 1.52).
- WHEN a data S-group has bonds and no atoms (`M  SBL` without `M  SAL`) THEN KET saves it with its `bonds` and an
  empty `atoms`, in a reaction too.
- WHEN a molfile lists an atom of a group twice THEN KET gets it once, so every KET Indigo writes loads back.

Bracket type (since Indigo 1.52):

- WHEN an S-group other than a data S-group or a query component has `brackets` THEN the `type` of its `opening`
  and `closing` brackets is its bracket style: `square`, `parenthetic` (round) or `curly`. A bracket without `type`,
  a missing bracket and a group without `brackets` are square.
- WHEN the opening and the closing bracket have different types THEN the group reads as square, without an error.
- WHEN `brackets` is given to a data S-group or a query component THEN it is dropped unchecked, like any key outside
  the contract.
- WHEN `brackets` or one of its brackets is not an object, or a `type` is not a string or none of the three names
  in lower case, the `branch` bracket's included, THEN the document fails to load; the message names the key and
  its value: `S-group #0 of molecule #0 has 'brackets.opening' "curly", which is not an object`,
  `S-group #0 of molecule #0 has 'brackets.opening.type' "Curly", which is not a bracket type`.
- WHEN a group with round or curly brackets is saved THEN it carries `brackets` with that type on its `opening` and
  `closing` bracket. A square group, a style KET has no name for and a data S-group are saved without the key, so
  the KET of a structure with square brackets is as before Indigo 1.52.

Data S-groups (since Indigo 1.51):

- WHEN a data S-group is saved with `ket-saving-version` 2.1.0 or later THEN it carries `dataFieldDescription`
  (`fieldName`, `fieldValueType` `FORMATTED` / `NUMERIC` / `TEXT`, `fieldUnits`, `queryType` `DATA` / `QUERY`,
  `queryOperator`) and `dataDisplayInformation` (`position`, `display` `ATTACHED` / `DETACHED`, `placement`
  `ABSOLUTE` / `RELATIVE`, `displayUnits`, `displayedChars`, `fieldTag`, `daspPosition`), every field with a default
  written, and next to them the keys of KET 2.0 with the same values, deprecated until KET 3.0. Saved as 2.0 it
  carries the 2.0 keys only.
- WHEN the model holds a field type, a query type or an operator outside the names THEN KET writes the value as it
  is, in 2.1 as in 2.0, and reads it back as it is; a molfile refuses it when it is written (the molfile writer and
  readers hold the format's sets).
- WHEN a document has both an object and the 2.0 keys THEN the object is read and the keys are neither read nor
  checked; a field missing from an object reads as its default; a value outside its set — a type, a display, a
  placement, a `daspPosition` outside 1–9, a tag of more than one character, a field of the wrong JSON type, a
  position single precision cannot keep to four decimals (1234.5678) — fails the load with the object, the field
  and the value. A `queryOperator` outside the nine names (`EQUAL`, `NOT_EQUAL`,
  `LESS`, `LESS_OR_EQUAL`, `GREATER`, `GREATER_OR_EQUAL`, `BETWEEN`, `CONTAINS`, `LIKE`) is kept as the text it is,
  and written whenever it is set, with or without `QUERY`.
- WHEN the 2.0 keys are read THEN they are turned into the 2.1 objects they spell — `ket_keys.h` names the field of
  each key — and read by the one reader of 2.1, so a document means the same in either form: `placement: false` is
  `RELATIVE`, `true` or no key `ABSOLUTE`; `display: true` is `ATTACHED`, and without `display`, `dataDetached: false`
  is. Any display key — `x`, `y`, `placement`, `display`, `dataDetached`, `tag`, `displayedChars` — gives the value
  display information, at (0, 0) without `x` and `y`; without one the value is detached and absolute and has no
  position. A relative position is the offset from the centre of the group's atoms — of the nearest ancestor with
  atoms for a group without its own; a molfile counts from the first atom, and the conversion happens on the way in
  and out.
- WHEN a data S-group is written THEN `dataDisplayInformation` is built for a value with display information only,
  and the 2.0 keys are what the 2.1 objects spell: `fieldName` always; `x`, `y`, `display: true` on an attached label,
  `placement: false` on a relative one, `tag` and `displayedChars` only with the object. CML writes its display
  attributes the same way and reads any of them as display information. Display information is what a source said
  about the display: a molfile display record; CXSMILES coordinates (a detached value), `(-1)` (an attached one) or a
  tag; a display key of KET or attribute of CML; a display setter of the API, which keeps the flags and gives a
  value without a position (0, 0). Without it the value is written with no display and no position, and its reader
  places it. `dataDetached` is read but no longer written.
- WHEN a data S-group has `context` (`Fragment`, `Atom`, `Bond`, `Group`, `Multifragment`) THEN it is kept through
  KET, CMF and a copy of the structure.
- WHEN hydrogens are unfolded THEN a data S-group with `context` `Bond` keeps its atoms, the two ends of its bond,
  since Indigo 1.52; every other group gains the new hydrogens of its atoms.
- WHEN a KET value lies outside what a molfile holds — an operator outside the nine, a field name over 30 characters,
  a display coordinate beyond ten columns — THEN the KET loads; writing the molfile fails
  ([molfile-data-sgroups.md](molfile-data-sgroups.md)).

## Guarantees

- MOL → KET → MOL keeps repeating units, copolymers, monomers, mers, crosslinks, modifications, grafts, any
  polymers, components, mixtures and formulations with their subtypes, repeat patterns, component order and nesting,
  and the round brackets of every group but a data S-group. KET carries no bracket coordinates: a bracketed group
  (SRU, COP, COM, MIX, FOR, and since Indigo 1.52 GEN, MON, MER, CRO, MOD, GRA and ANY) gets its brackets anew when
  the KET is loaded, nested inside those of its parent ([sgroup-brackets.md](sgroup-brackets.md)); the bracket
  coordinates a MOL file had are not kept.
- KET → KET keeps curly brackets; a molfile, CDX, CDXML and CML write them square
  ([molfile-bracketed-sgroups.md](molfile-bracketed-sgroups.md), [cdx-sgroups.md](cdx-sgroups.md)).
- `id` is a reference inside one molecule node, not an identifier: a reader may renumber the groups once the
  references are resolved.
- The atoms of an S-group are saved in one molecule node, also when a monomer joins them.

## Limitations

- A molfile in which one group lies inside another without `M  SPL` / `PARENT` gains `PARENT` after a round trip
  through KET.
- Ketcher writes no `parentId`: after Ketcher edits a document, a data S-group without atoms and groups with equal
  atom sets lose their parent.
- A group keeps one bracket style: different opening and closing types read as square, the `branch` bracket is
  checked but not kept, and no bracket `position` is read.
- A superatom gets no brackets when a KET is loaded: a molfile written from that structure has no bracket coordinates
  for it.
- A data S-group carries no brackets in KET: a molfile written after KET has neither the style nor the coordinates
  of its brackets.
- KET keeps a label only on a repeating unit (`subscript`) and a superatom (its name): the label a molfile gives a
  copolymer, a monomer, mer, crosslink, modification, graft, any polymer, generic group, component, mixture or
  formulation is lost, and so is the V3000 label of a multiple group.
- A data S-group with neither atoms, bonds nor a parent is lost in KET when the structure has no molecule node (no
  atoms, or monomers only) and in the molecules of a reaction; a molfile keeps it.
- KET 2.0 has no place for "show the units": the flag is lost when a structure is saved as 2.0; the
  `dataDisplayInformation` object of 2.1 keeps it as `displayUnits`. Indigo before 1.51 wrote the flag under
  `display`, which means "attached" by the contract.
- A molfile always carries a display record, and CMF a position: a value without display information gets one, (0, 0),
  once it passes through either, attached when its source left the default (CXSMILES `SgD` without coordinates).
- Indigo before 1.51 reads `placement: false` as an absolute position, and compares the document version as a string,
  so it drops the text nodes of a document whose `ket_version` is 2.1.0.
