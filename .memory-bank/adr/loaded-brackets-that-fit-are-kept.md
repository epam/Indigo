# The loaders keep the brackets of a polymer S-group that fit it and place a new pair otherwise

**Date:** 2026-12-23 · **Status:** Accepted · **Since:** Indigo 1.52

## Context

[sgroup-brackets-by-bounding-box.md](./sgroup-brackets-by-bounding-box.md) gave every bracketed group two vertical
brackets by one rule and kept the brackets a file came with while their atoms stayed. A file can turn its brackets, lay
them horizontally, give one or three, or put them far from the atoms. Ketcher has brackets along the left and right
sides of a group only, so it cannot show the others, and the team decided that brackets always run along the left and
right sides of the bounding box of their group. Many files have such a pair already, at other distances than those of
the rule, and the rule looks at nothing outside the group, so a pair it places can stand worse than the one it replaces.

## Decision

The loaders of MOL V2000 and V3000, CDX, CDXML and CML call `SGroupLayout::replaceUnfitBrackets()` once the S-groups and
their atoms are complete. The brackets of a bracketed group (`SGroupNesting::isBracketed`) with atoms fit it when there
are exactly two, both vertical, each at the height of the atoms, one on each side of the atoms and of the brackets
nested in the group, and no label of its atoms touches them. A bracket is vertical when one end stands aside from the
other by no more than 1 % of its height: a file rounds its coordinates, and a slant that small is not seen. A contracted
superatom held in the group counts as one point, where a picture shows its label. Such a pair stays as the file has it,
its order, direction and slant included. Every other bracketed group with atoms gets the pair of the rule. The bracket
style of the file is kept either way. This replaces one sentence of the earlier record, that brackets read from a file
are kept while their atoms stay.

Not touched: multiple groups and superatoms, which the rule does not place; a structure of two or more atoms that all
stand at one point, which gives no box to place brackets by; brackets set through the API; CMF, which gives back the
coordinates it stored.

## Alternatives considered

- Place every pair anew, whatever the file has. Rejected: brackets that were right moved, and some came to stand on the
  labels and brackets of neighbours.
- Test the atoms of a contracted superatom where they are stored. Rejected: a unit drawn with `Ph` lost its pair for one
  around the hidden ring, which also took in the next atom of the chain.
- Ask for the margins of the rule too. Rejected: a pair another program drew has other distances, so nearly every pair
  would be replaced, and the comparison would need a tolerance.
- Draw a vertical pair in the picture only, whatever the structure stores. Rejected: a saved MOL file would still carry
  the other brackets to Ketcher, and the picture would disagree with the file.
- Keep any brackets of the file until Ketcher can show them. Rejected by the team for now: the feature is not supported
  end to end.

## Consequences

- A MOL file loaded and saved comes back with the bracket coordinates it had when its pairs fit, and with other ones
  when they do not.
- One group can look different in two files. What always holds after a load is what the test asks for, not the margins:
  a kept pair can stand closer to the atoms, or to the new pair of a nested group, than a placed one would, and pairs of
  neighbouring groups that overlap in the file stay so.
- Brackets still collide in some pictures. A structure counts when one of its brackets touches, crosses or is partly
  hidden by a label, or touches another bracket; one that only comes close does not count. Of the 211 structures of the
  integration tests that are drawn with brackets after a load, these count:
  - 75 when the loaders kept whatever brackets a file had;
  - 68 with every pair placed anew by margins in the default bond length;
  - 45 with this decision and [bracket-margins-by-mean-bond-length.md](./bracket-margins-by-mean-bond-length.md).
- The bracket coordinates are still parsed, and malformed ones still fail a load. When Ketcher supports other positions,
  the test (`core/indigo-core/layout/src/sgroup_layout.cpp#_hasFittingBrackets`) is the one place to loosen; a generic
  group from CDX and CDXML also needs its bracket graphics read, which the loader ignores.
