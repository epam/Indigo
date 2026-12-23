# The loaders place the brackets of polymer S-groups anew and ignore those of the file

**Date:** 2026-12-23 · **Status:** Accepted · **Since:** Indigo 1.52

## Context

[sgroup-brackets-by-bounding-box.md](./sgroup-brackets-by-bounding-box.md) gave every bracketed group two vertical
brackets by one rule and kept the brackets a file came with while their atoms stayed. So one group had two looks: the
rule's after a layout, the file's after a load, and a file can turn its brackets, lay them horizontally, give one or
three, or put them far from the atoms. Ketcher has brackets along the left and right sides of a group only, so it
cannot show the others, and the team decided that brackets always run along the left and right sides of the bounding
box of their group.

## Decision

The loaders of MOL V2000 and V3000, CDX, CDXML and CML call `SGroupLayout::placeBracketsAnew()` once the S-groups and
their atoms are complete. Every bracketed group (`SGroupNesting::isBracketed`) with atoms gets the pair of the rule; the
bracket coordinates of the file are lost, its bracket style is kept. This replaces one sentence of the earlier record,
that brackets read from a file are kept while their atoms stay; its margins and nesting stand.

Not touched: multiple groups and superatoms, which the rule does not place; a structure of two or more atoms that all
stand at one point, which gives no box to place brackets by; brackets set through the API; CMF, which gives a stored
structure back as it was.

## Alternatives considered

- Draw a vertical pair in the picture only, whatever the structure stores. Rejected: a saved MOL file would still carry
  the other brackets to Ketcher, and the picture would disagree with the file.
- Replace only the brackets that deviate from the rule. Rejected: brackets that follow it with labels of the default
  size come back in the same place anyway, and a comparison would need a tolerance of its own.
- Keep any brackets of the file until Ketcher can show them. Rejected by the team for now: the feature is not supported
  end to end.

## Consequences

- A MOL file loaded and saved comes back with other bracket coordinates when its brackets did not follow the rule.
- So does a file saved after `layout()` with a larger `render-font-size` or with `render-label-mode` `all`: a file does
  not say which labels its brackets were placed for, and a loader measures them at the default. Until Indigo 1.52 such
  brackets were kept.
- One rule answers where the brackets of a loaded group stand, in the structure, in a picture and in every export.
- The bracket coordinates are still parsed, and malformed ones still fail a load. When Ketcher supports other
  positions, keeping them means calling `update()` in the loaders instead of `placeBracketsAnew()`, which keeps the
  brackets of the file and places the missing ones, and reading the bracket graphics of a generic group from CDX and
  CDXML, which the loader ignores.
