> **Read when:** you need what Extended SMILES carries for S-groups: which types are read and written, their label,
> repeat pattern and parent, which strings fail to load, what a round trip keeps.
> **Skip when:** the question is another field of the block after the string (stereo groups, radicals, R-groups), or
> S-groups in another format: [ket-sgroups.md](./ket-sgroups.md), [cdx-sgroups.md](./cdx-sgroups.md),
> [molfile-bracketed-sgroups.md](./molfile-bracketed-sgroups.md).

# S-groups in Extended SMILES

## Problem

ChemAxon's Extended SMILES (CXSMILES) puts what a SMILES string cannot say into a block between two bars after it:
`CCCC |Sg:n:1,2:n:ht|` is butane with a repeating unit on its two middle atoms. Before Indigo 1.52 only repeating
units, generic groups and data groups were written, all others were dropped without a warning, and a string with one of
the others did not load. The atoms were written with the numbers of the source structure, so where the string
lists them in another order the group came back on other atoms. Nesting was lost.

## Interface

Loading a SMILES string with a block after it as a molecule or a query, and `smiles()` with the option
`smiles-saving-format` at its default, `chemaxon`, through any wrapper, the WASM module or the REST service.

## Expected behaviour

A bracketed group is the field `Sg:<keyword>:<atoms>:<label>:<repeat pattern>`, a data group
`SgD:<atoms>:<name>:<value>:<query operator>:<unit>:<tag>:<coordinates>`, the nesting of all of them one field
`SgH:<parent>:<child>.<child>,<parent>:<child>`.

| Keyword | S-group | Repeat pattern |
| --- | --- | --- |
| `n` | repeating unit | yes |
| `mon`, `mer` | monomer, mer | yes |
| `co`, `alt`, `ran`, `blk` | copolymer without a subtype, alternating, random, block | yes |
| `xl`, `mod`, `grf`, `any` | crosslink, modification, graft, any polymer | yes |
| `gen` | generic group | yes |
| `c`, `mix`, `f` | component, mixture, formulation | no |

Export:

- WHEN an S-group has a type of the table, or is a data group, and has atoms THEN it is written, its atoms by their
  places in the string, from 0.
- WHEN a type takes a repeat pattern THEN it is written as `ht`, `hh` or `eu`. WHEN none is set THEN it is `eu`, as in
  a molfile and in KET; for a generic group the field stays empty.
- WHEN a text, such as a label, a name, a value or a unit, has one of the characters `, ; : | { } $` THEN it is written
  as its code, `&#44;` for a comma. The colon after the label is always there, also when nothing follows it:
  `Sg:gen:0,1::`.
- WHEN an S-group has a parent THEN `SgH` names both by their numbers: the S-groups of the string, `Sg` and `SgD`
  together, counted from 0 in the order they are written. `SgH:0:1.2,1:3` puts groups 1 and 2 in group 0 and group 3 in
  group 1. It is the last field of the block, because RDKit refuses a string with another field after it.
- WHEN the parent is not written, as a multiple group is not, THEN the group is put in its nearest ancestor that is.
- WHEN parents form a loop THEN the groups of the loop and those under it are written without parents.
- WHEN a group names an atom the molecule does not have, as a data group of a molfile may, THEN the whole group is not
  written, as such a group is skipped on loading; its children go to its nearest ancestor.
- WHEN the source does not name a parent THEN none is written, although the atoms of one group may lie inside another: a
  molfile names it in `M  SPL` or `PARENT` only, while KET derives it from the atoms, so the same drawing may come with
  `SgH` from KET and without it from a molfile.

Import:

- WHEN a keyword of the table is read THEN it gives an S-group of that type with its atoms, label and repeat pattern;
  every field after the atoms may be missing. A keyword is lower case only. The bonds and the bracket after the repeat
  pattern are read past, and the group has no brackets ([sgroup-brackets.md](./sgroup-brackets.md) says when it gets
  them).
- WHEN the repeat pattern is none of `ht`, `hh` and `eu` THEN it counts as not set. WHEN it is given to a component, a
  mixture or a formulation THEN it is skipped.
- WHEN `SgH` stands after the groups it names THEN they get their parents, also with other fields after it. WHEN it
  names two parents for one group THEN the last one counts.
- WHEN a group names an atom the molecule does not have THEN the whole group is skipped and the rest of the string is
  read; its children go to its nearest ancestor. Indigo wrote such strings before 1.52, for a structure some of whose
  atoms were removed, by folding hydrogens for example. KET refuses such a group ([ket-sgroups.md](./ket-sgroups.md)).
- WHEN fields follow the fragments of R-groups (`RG:`) THEN they are read, although before Indigo 1.52 they were skipped
  without a warning, and after the logic of the R-groups (`LOG=`) they made the string fail. The groups of a fragment
  stand in a block of its own, inside the braces, and are numbered there from 0. So a string that loaded before may fail
  now, as it does without R-groups: `*CC |$_R1;;$,RG:_R1={C},s:1:2|` still loads as a query, but as a molecule it gives
  `'s' is allowed only within queries`; `u` and `rb` do the same.
- WHEN the string cannot be right THEN it does not load:

  | String | Error of the SMILES loader |
  | --- | --- |
  | a keyword outside the table | `Unsupported Sg type 'abc'`; without the keyword if it is not all ASCII |
  | no colon after the keyword | `colon expected after 'Sg:mon'` |
  | `SgH` names a group that is not listed before it | `'SgH' refers to S-group 2, which is not listed before it` |
  | parents that form a loop | `'SgH' makes an S-group its own ancestor` |
  | no colon after `SgH` | `colon expected after 'SgH'` |
  | no colon after a parent in `SgH` | `colon expected after the parent in 'SgH'` |
  | no number of the first parent or of a child in `SgH` | `S-group number expected in 'SgH'` |

## Guarantees

- MOL → Extended SMILES → MOL keeps, for every S-group with atoms, all of them in the molecule, whose type is in the
  table: type, copolymer subtype, label, repeat pattern, atoms and the parent, or the nearest ancestor that is written.
  For a data group it keeps the name, the value, the query operator, the unit, the tag, the atoms and the parent. The
  same holds for KET but for the label, which KET itself has for a repeating unit only.

## Limitations

- A multiple group and a superatom have no keyword and are not written; their atoms are.
- What has no field, or Indigo does not write it, does not come back: the number of a component, the subtype of a group
  other than a copolymer, the place and the style of brackets; of a data group its bonds, the type of the field, the
  type of the query and everything about the display of the value but the tag.
- An S-group without atoms of its own is not written.
- A line break in the value of a data group goes into the string as it is, and Indigo cannot load that string.
- Reactions: no S-group is written into the block. A reaction string with an `Sg` or `SgD` field is not supported: it
  fails to load with an error about another field, or loads without the group.
- `smiles-saving-format` at `daylight` writes no block. A repeating unit becomes `{-}` and `{+n}` in the string; nested
  ones fail with `overlapping (nested?) repeating units can not be saved`, one at the end of a chain with `repeating
  units must have exactly two outgoing bonds, has 1`. S-groups of the other types are dropped.
- SMARTS has no block: every S-group is dropped. Canonical SMILES has none either: a structure with a repeating unit
  fails with `can not canonicalize a polymer`, S-groups of the other types are dropped.
