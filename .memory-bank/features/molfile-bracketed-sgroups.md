> **Read when:** you need what a molfile keeps of a bracketed S-group (every type but a data S-group): its repeat
> pattern, the style of its brackets and its label, in V2000 and V3000.
> **Skip when:** the question is a data S-group other than the style of its brackets
> ([molfile-data-sgroups.md](molfile-data-sgroups.md)), where brackets stand ([sgroup-brackets.md](sgroup-brackets.md)),
> the KET side ([ket-sgroups.md](ket-sgroups.md)) or how a picture draws them
> ([sgroup-rendering.md](sgroup-rendering.md)).

# Bracketed S-groups in molfiles: repeat pattern, bracket style, label

## Problem

A polymer drawn for registration carries, besides its atoms, how its units join (the repeat pattern: head-to-head,
head-to-tail, either unknown), whether its brackets are square or round, and a label next to them. V2000 keeps them
in `M  SCN`, `M  SBT` and `M  SMT`, V3000 in the keys `CONNECT`, `BRKTYP` and `LABEL` of the S-group line. Since
Indigo 1.52 all of them survive reading, writing and copying the structure for every bracketed type but a data
S-group, with the exceptions under Limitations.

## Interface

Loading a molfile or an SDF entry; `molfile()` / `saveMolfile` with the option `molfile-saving-mode` (`auto`, `2000`,
`3000`), through any wrapper, the WASM module or the REST service.

## Expected behaviour

- WHEN a repeating unit, copolymer, monomer, mer, crosslink, modification, graft, any polymer or generic group (`SRU`,
  `COP`, `MON`, `MER`, `CRO`, `MOD`, `GRA`, `ANY`, `GEN`) has a repeat pattern `HH`, `HT` or `EU` THEN it is read and
  written in V2000 and V3000. WHEN it has none THEN it is written as `EU`. Other types have no repeat pattern: any code
  given to one is skipped, as before Indigo 1.52.
- WHEN the repeat pattern of a type that carries one is none of `HH`, `HT` and `EU` THEN the file fails to load, also
  when the end of the line cuts the code short: `molfile loader: M SCN of Sgroup 1: 'XX' is not a repeat pattern`,
  `molfile loader: CONNECT of Sgroup 1: 'XX' is not a repeat pattern`.
- WHEN a group of any type has round brackets (V2000 `M  SBT` value 1, V3000 `BRKTYP=PAREN`) THEN they stay round,
  whether the file gives bracket coordinates or not. `M  SBT` value 0 and `BRKTYP=BRACKET` are square, the default,
  which is not written. A data S-group keeps the style only when it has bracket coordinates.
- WHEN `M  SBT` gives another number or `BRKTYP` another word THEN the file fails to load: `molfile loader: M SBT of
  Sgroup 1: '2' is not a bracket style`, `molfile loader: BRKTYP of Sgroup 1: 'CURLY' is not a bracket style`.
- WHEN an `M  SBT` value is not a number THEN the file fails to load: `scanner: readIntFix(3): invalid number
  representation: "abc"`; WHEN the value is missing THEN `molfile loader: Unexpected end of M SBT`.
- WHEN a group of any type but a data S-group has a label (V2000 `M  SMT`, V3000 `LABEL`) THEN it is read and written
  in both versions. A V3000 label with a blank, a tab, a quote, a double quote, `=`, `(` or `)`, or one that ends in
  a hyphen, which at the end of a line continues it, is written in double quotes, a double quote inside doubled, and
  read back the same way; this holds for a superatom too. WHEN V3000 gives `LABEL` twice THEN the first is kept.
- WHEN `M  SBT` names an S-group beyond those declared by `M  STY` THEN the file fails to load: `molfile loader: M SBT
  refers to undefined Sgroup 3`. A line that ends early does not consume the next one.

## Guarantees

- V2000 ⇄ V3000, `clone()`, `merge` and the components of a structure keep the repeat pattern, the bracket style and
  the label.
- KET keeps the repeat pattern of every type above and the round brackets of every type but a data S-group; it
  keeps the label of a repeating unit and a superatom only ([ket-sgroups.md](ket-sgroups.md)).

## Limitations

- A molfile has no curly brackets: a structure with curly ones, which KET can give and CDX and CDXML do not, is
  written with square ones.
- A multiple group keeps its label in V3000 only: in V2000 `M  SMT` holds its multiplier.
- A label wholly in double quotes and without a blank, `"x"`, comes back from V2000 as `x`: V2000 puts in double
  quotes only a label with a blank, and the reader takes one pair off.
- A file that gives a group no repeat pattern is written with `EU`: "none" and "either unknown" are one value.
