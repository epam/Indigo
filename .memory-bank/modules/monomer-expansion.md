# Monomer expansion

> **Read when:** changing expanded monomer placement, display bounds, or persistence of occurrence transforms.
> **Skip when:** changing ordinary atom layout or working with monomer aliases only.

## Responsibility and entry points

The C API entry `api/c/indigo/src/indigo_molecule_operations.cpp#indigoExpandMonomers` uses the KET
document expansion path, implemented by `core/indigo-core/molecule/src/mm_expand.cpp#indigoExpand`.
Expansion sets occurrence display flags and lays out rigid fragments; shared templates retain their
geometry (invariant A22). Already-expanded occurrences are fixed, even when selected or poorly
placed. They provide attachment anchors for newly expanded neighbors. With nothing new to expand,
the operation leaves both the document and cached molecule unchanged.

## Layout

- Resolve connection endpoints by KET reference; do not parse numeric suffixes. In a new non-ring
  layout, prefer rightward R2-to-R1 and downward R3-to-R1 connections, measured between displayed
  attachment atoms. Backbone occurrences favor R1 and its leaving group on the left, R2 and its
  leaving group on the right, and R3 below, even for unoccupied ports. Align the R1-to-R2 attachment
  axis, or the leaving-group axis for shared anchors. Port occupancy must not change that frame.
  For a branch attached through R1 to another monomer's R3, prefer R1 at the top of the branch.
- Fully movable R2–R1 backbone rings follow the covalent sequence clockwise, from each R2 to the
  next R1. Fit a common circle to the attachment atoms using rigid template spans and preferred
  connection lengths as chords. Mixed-port and fixed rings keep the general layout path.
- For single-monomer R3–R1 branches on a movable ring, try alternating radial sides. Accept an
  inward placement only if its visible atoms fit inside and clear the backbone, connections, and
  earlier branches. Reflecting a parent across its R1–R2 chord leaves both backbone attachments in
  place. Try the opposite side and, if needed, retry with more ring spacing.
- Hydrogen links between terminal R1 branches of two movable acyclic strands stay out of the
  covalent graph used for ring detection. Turn the lower strand as a rigid unit to face the upper
  strand, align paired R1 atoms, and pack the strands together. Choose the upper strand from the
  paired branches' input positions, not the positions after the covalent walk; break ties by
  document order.

## Display, cache, and serialization traps

- `core/indigo-core/molecule/src/base_molecule_properties.cpp#BaseMolecule::applyTransformation`
  applies reflection before rotation. An identity transform does not center the source template.
  Wrap new rotations to `[-π, π]` before building displayed geometry, since wrapping a full turn
  can make the transform effectively identity. Preserved poses keep their original rotation.
- `core/indigo-core/molecule/src/base_molecule_properties.cpp#BaseMolecule::getAtomBoundingBox`
  follows KET `expanded` (`DisplayOption::Expanded` in the molecule). For a resolved, unambiguous,
  nonempty expanded fragment, measure it after applying the occurrence transform and position.
  Otherwise, measure the alias at the monomer position, or just the point if labels are not measured.
- After updating the occurrence layout, call `core/indigo-core/molecule/src/ket_document.cpp#KetDocument::updateMolecule`
  with the newly expanded monomer IDs to synchronize only those positions, transforms, and display
  flags in place. It does not create a cache or
  invalidate existing molecule references.
- Both KET JSON savers keep `transformation.shift` separate from `position`:
  `core/indigo-core/molecule/src/ket_document_json_saver.cpp#KetDocumentJsonSaver::saveMonomer` and
  `core/indigo-core/molecule/src/molecule_json_saver.cpp#writer.Key("shift")`. A shift-only transform
  still activates template centering; folding it into the position and dropping it changes the drawing.

## Verification

The core tests in `core/indigo-core/tests/tests/monomer_expansion_direction.cpp` assert displayed
attachment geometry, fixed occurrences, and preservation of already-expanded layouts. The
`api/tests/integration/tests/formats/expand_monomers.py` test covers serialized KET output.
