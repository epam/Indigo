# Outside `layout()` the margins of S-group brackets are measured by the mean bond length of the structure

**Date:** 2026-12-23 · **Status:** Accepted · **Since:** Indigo 1.52

## Context

[sgroup-brackets-by-bounding-box.md](./sgroup-brackets-by-bounding-box.md) took the default bond length, 1.0, as the
unit of the margins, and named the price: a structure drawn at another bond length gets margins out of proportion.
`layout()` draws bonds of that length, but `clean2d()` and the loaders of MOL and KET placed brackets on structures at
the scale of their file, and since Indigo 1.52 so do the loaders of CDX, CDXML and CML and the calls that add or remove
hydrogens. With short bonds the brackets stood far from the atoms and on their neighbours; with long ones the labels,
which a picture draws in proportion to the bonds, were larger than estimated and ran through the brackets. In 116
drawings of structures with bonds 0.7 to 2.1 long, 45 had a bracket on a label or on another bracket.

## Decision

`SGroupLayout(molecule)`, the constructor that is given no font, measures at the moment it places brackets: the mean
length of the bonds is the unit of the margins and spaces, and the label font is the default share, 0.4, of it. The
copies of the atoms of a multiple group are left out. A structure without bonds is measured by 1.0. The numbers of the
rule, 0.1, 0.3 and 0.4, stay.

The callers that know their scale give it: `layout()` and the layouts of reactions and pathways the default bond length,
the renderer the unit of its drawing. `MoleculeLayout::updateSGroups()` has a font but no scale: it passes the font for
the default bond length, and `SGroupLayout` multiplies it by the mean.

## Alternatives considered

- Keep the constant. Rejected for the drawings above: by the mean length 2 of the 116 had such a defect.
- Measure once, when the object is constructed. Rejected: `unfoldHydrogens()` adds bonds mostly 1.0 long whatever the
  scale, the picture is then scaled by the new mean, and the brackets placed by the old one stand out of proportion in
  it.
- Leave out the bonds to hydrogens. Rejected for the same reason: the picture counts them.
- Count the copies of a multiple group. Rejected: they lie on the atoms they repeat, so the bonds that join two repeats
  have no length, or run back across a long unit; with 16 copies of one atom the mean fell from 1.0 to 0.375.
- Follow the renderer in the rest too: the distance between the closest atoms for a structure without bonds, one scale
  for a whole reaction. Rejected: a loader measures one molecule and knows of no reaction, and the distance between
  loose atoms says nothing of the scale.

## Consequences

- The pair a loader places and the pair the renderer places for the same structure without brackets agree for a single
  molecule with bonds, without multiple groups and contracted superatoms, at the default font and label mode, unless the
  renderer stretches the bonds.
- Brackets grow with the drawing: at another scale they stand in the same proportion to the bonds and labels.
- The unit now depends on the caller. A new caller of the one-argument constructor gets the mean length; one that has a
  scale of its own must pass it.
- Structures whose bonds differ much in length are measured by a mean that fits none of them, and a structure with
  monomers is not drawn at 1.0 by `layout()`: loaded back, its labels are measured larger, and a bracket such a label
  reaches is placed again.
