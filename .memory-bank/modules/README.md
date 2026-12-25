# Modules

> **Read when:** you need the index of subsystem deep-dives, or you are about to write one.
> **Skip when:** you already know which module file you need — open it directly.

One file per subsystem. A module document exists to save an agent a day of reading; a module
document that restates the header file saves nothing and should not be written.

## Format

- **Responsibility** — what this subsystem owns, and what it deliberately does not.
- **Public interface** — the entry points other code is allowed to use.
- **Dependencies / Dependents** — who it calls, who calls it.
- **Constraints & traps** — the silent-failure list. This is the part that earns the file.

## Documented

- [base-containers.md](./base-containers.md) — `common/base_cpp/`: index stability, `PtrArray`,
  `PtrReusablePool` and the `Reusable` contract
- [bingo-oracle.md](./bingo-oracle.md) — Oracle cartridge: Docker harness, host venv, extproc path,
  the hand-coded config loader, `mango_*`/`ringo_*` parity, install and `cx_Oracle` gotchas
- [bingo-elastic-python.md](./bingo-elastic-python.md) — standalone Python library: API surface,
  fingerprint pre-filter + postprocess pattern, its own test suite
- [layout-sgroup-brackets.md](./layout-sgroup-brackets.md) — brackets of polymer S-groups: who places them
  and when, which brackets of a file stay, the unit of the margins, nesting, the font traps
- [render-sgroups.md](./render-sgroups.md) — `render2d/render_sgroups.*`: one drawer class per S-group type,
  the canvas they draw on, the bracket rules and the label text it shares with the CDXML export, how to add a type
- [cdxml-sgroups.md](./cdxml-sgroups.md) — bracketed groups of CDX and CDXML: the usage table, the reader and the
  writer, who hands them groups (molecule, reaction, R-group fragment), the id and coordinate-frame traps
- [cdx-loader.md](./cdx-loader.md) — binary CDX loading: input, property, and styled-text bounds
- [layout-sgroup-data.md](./layout-sgroup-data.md) — values of data S-groups: when they move, the fit of their atoms
  and its line and single-atom cases, what a whole-molecule move leaves to it
- [atom-labels.md](./atom-labels.md) — the side of an atom's implicit hydrogens: the one class that decides
  it, the drawn label and the core's estimate of its box, what must not be merged with label alignment
- [monomer-expansion.md](./monomer-expansion.md) — occurrence transforms, attachment-based layout,
  rings and paired strands, and KET cache and serialization constraints

## Not yet written

Listed so that their absence is visible rather than mistaken for "nothing to know here". Write one
when a task forces you to reconstruct the knowledge anyway.

- `indigo-core-graph` — the graph layer, automorphism and canonical ranking (the storage side is
  covered by [base-containers.md](./base-containers.md))
- `molecule-loaders` — the loader/saver matrix, shared options plumbing, error contracts; the bracketed groups of
  CDX and CDXML are covered by [cdxml-sgroups.md](./cdxml-sgroups.md)
- `layout` — the 2D layout pipeline and its cross-platform reproducibility limits (invariant A10); the
  S-group bracket part is covered by [layout-sgroup-brackets.md](./layout-sgroup-brackets.md), the data values by
  [layout-sgroup-data.md](./layout-sgroup-data.md)
- `render2d` — rendering pipeline, cairo backend, font and platform dependencies; the S-group part is
  covered by [render-sgroups.md](./render-sgroups.md), the hydrogens of atom labels by
  [atom-labels.md](./atom-labels.md)
- `c-api` — the FFI surface, session/object registry, `INDIGO_BEGIN`/`INDIGO_END` machinery
- `wrappers` — how the Python/Java/.NET/WASM bindings are generated and kept in step
- `indigo-service` — the FastAPI REST service and its Docker packaging
- `bingo-postgres` — the Postgres cartridge and its differences from Oracle
