# Architecture Decision Records

> **Read when:** you are about to reverse, extend, or re-argue a structural decision.
> **Skip when:** you are implementing inside an existing structure.

One file per decision, named `<slug>.md` — the date belongs in the header, not in the file name.
Records are immutable: a decision that is later reversed gets a **new** record that supersedes the
old one, and the old one gains a `Superseded by:` line. Editing history away destroys the only
reason to keep it.

## Format

```markdown
# <Decision in one line>

**Date:** YYYY-MM-DD · **Status:** Accepted | Superseded by <file> · **Since:** Indigo X.YY

## Context
What forced a choice. Constraints, measurements, the state of the code at the time.

## Decision
What was chosen, stated so that a reader can check whether the code still complies.

## Alternatives considered
Each with the reason it lost. An ADR with no rejected alternative is a note, not a decision record.

## Consequences
What this makes easy, what it makes hard, and what must now be maintained forever.
```

## When to write one

Write a record when a change sets a precedent others will follow or fight: a new container or
ownership model, a new layer or boundary, a dependency added or dropped, an option/contract that
becomes public, a deliberate deviation from a format specification.

Do **not** write one for a bug fix, a refactor with no interface change, or a decision already
recorded in a ticket that the code links to.

## Records

- [owning-containers.md](./owning-containers.md) — objects are owned by
  `PtrArray` and `PtrReusablePool`, not by `ObjArray` or `std::vector<T>`; the `Reusable` contract
- [haptic-bond-endpoints.md](./haptic-bond-endpoints.md) — an attachment group is stored beside the
  graph, never as a vertex, so graph algorithms stay correct on organometallics by construction
- [public-components-follow-haptic-bonds.md](./public-components-follow-haptic-bonds.md) — the public
  component API follows haptic bonds through `moleculeComponents()`; graph algorithms keep the
  graph's components
- [salt-detection-in-the-core.md](./salt-detection-in-the-core.md) — `checkSalt` / `stripSalt` are
  one implementation behind the C API; the wrappers call it and keep no patterns of their own
- [sgroup-brackets-by-bounding-box.md](./sgroup-brackets-by-bounding-box.md) — polymer S-group brackets
  are placed by the layout, two vertical brackets around the group's bounding box, not through the crossing
  bonds and not by the renderer
- [loaded-brackets-that-fit-are-kept.md](./loaded-brackets-that-fit-are-kept.md) — the loaders keep the pair a file
  gives a polymer S-group when it fits the group, and place the pair of the layout's rule otherwise
- [bracket-margins-by-mean-bond-length.md](./bracket-margins-by-mean-bond-length.md) — outside `layout()` the margins of
  S-group brackets are measured by the mean bond length of the structure, not by the default one
- [sgroup-parent-links.md](./sgroup-parent-links.md) — an S-group parent is resolved by one rule;
  KET sets the pool position only; a copy or a removal never leaves a stale link
- [sgroup-renderers-per-type.md](./sgroup-renderers-per-type.md) — the renderer draws S-groups through one
  class per type over a shared default, and places no brackets of its own for bracketed groups
- [implicit-hydrogen-side-one-rule-in-the-core.md](./implicit-hydrogen-side-one-rule-in-the-core.md) — one class
  in the core decides the side of implicit hydrogens for the drawing and for the label box, by the rule of its
  ticket

Still worth reconstructing from the analyses in `indigo-common/Task/`: the valence-model
configuration contract (BIOVIA 2009 vs 2017), and the decision to route non-local formats through
Indigo rather than duplicating parsers in Ketcher.
