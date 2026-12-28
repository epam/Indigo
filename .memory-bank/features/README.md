# Features

> **Read when:** you need the promised behaviour of a capability, or you are documenting one.
> **Skip when:** the question is "how is it implemented" — that is `modules/`.

Observable behaviour of a capability, from the caller's side. No function names, no file paths: a
feature file must stay true across a refactor.

## Format

- **Problem** — what it is for.
- **Interface** — how it is reached: C API function, wrapper method, CLI flag, REST endpoint, option.
- **Expected behaviour** — `WHEN <input/state> THEN <result>` scenarios, including the error cases.
- **Guarantees** — what callers may rely on (round-trip fidelity, determinism, complexity).
- **Limitations** — the known edges, with the ticket number where one exists.

## Documented

- [valence-and-implicit-hydrogens.md](./valence-and-implicit-hydrogens.md) — the `valence-mode`
  option, the failure contract, and why a client may show a different number
- [haptic-bonds.md](./haptic-bonds.md) — bonds whose endpoint is a set of atoms: what round-trips
  today (KET, rendering) and what does not (V3000, the C API, layout)
- [ket-sgroups.md](./ket-sgroups.md) — S-groups in KET: component, mixture, formulation and the polymer types,
  nesting by `parentId` or by atom containment, the repeat pattern and the bracket type, the field and display
  objects of a data S-group, what makes a document fail to load
- [cdx-sgroups.md](./cdx-sgroups.md) — polymer S-groups in CDX and CDXML: which bracketed groups are read and
  written, where brackets, style and labels come from, what a round trip keeps and what it does not
- [molfile-data-sgroups.md](./molfile-data-sgroups.md) — data S-groups in molfiles: what the reader rejects and
  the writer refuses, when `auto` writes V3000, the V3000 field type, quoting and coordinate precision; what a copy,
  a removal of atoms or bonds and KET do with a data S-group without atoms
- [molfile-bracketed-sgroups.md](./molfile-bracketed-sgroups.md) — the repeat pattern, bracket style and label of
  every bracketed S-group type in molfiles: what V2000 and V3000 keep, what is written when the file gives none
- [cxsmiles-sgroups.md](./cxsmiles-sgroups.md) — S-groups in Extended SMILES: the keyword of each type, how atoms and
  parents are numbered, which strings fail to load, what a round trip keeps
- [sgroup-brackets.md](./sgroup-brackets.md) — brackets of polymer S-groups: when they are computed, where
  they stand, what is kept from a file
- [sgroup-rendering.md](./sgroup-rendering.md) — brackets, hooks, labels and repeat patterns of S-groups in a
  picture: which types are drawn, where the label stands, what stayed as it was
- [sgroup-data-values.md](./sgroup-data-values.md) — values of data S-groups: how they follow their atoms in
  layout, clean-up, aligning atoms and centering, and what Ketcher does not yet send
- [implicit-hydrogen-position.md](./implicit-hydrogen-position.md) — the side of an atom symbol its implicit
  hydrogens are drawn on, where a radical and a charge stand next to them, and what that does to brackets
- [electron-delocalisation.md](./electron-delocalisation.md) — pi systems: which atoms take part, how their
  electrons are counted, what is reported for each system, how a system is delocalised onto its attachment group
  and localised back, what the saved formats keep of it and how it is drawn

## Worth writing next

The capabilities whose behaviour is most often argued about in tickets, in rough priority order:

1. `stereochemistry` — what the loaders accept, what the checker rejects, what is silently dropped
2. `substructure-search` — matching semantics for queries, aromaticity handling, timeouts
3. `format-round-trip` — which conversions are lossless, and what is dropped where they are not
4. `structure-checker` — the check catalogue and what each code actually means
