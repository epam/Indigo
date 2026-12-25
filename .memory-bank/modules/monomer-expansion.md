# Monomer expansion

> **Read when:** changing expanded monomer placement, display bounds, or persistence of occurrence transforms.
> **Skip when:** changing ordinary atom layout or working with monomer aliases only.

## Responsibility and entry points

`core/indigo-core/molecule/src/mm_expand.cpp#arrange` lays out expanded monomers as rigid fragments;
shared templates retain their geometry (invariant A23). Two operations use it:

- **Expansion**, `api/c/indigo/src/indigo_molecule_operations.cpp#indigoExpandMonomers`: sets the
  display flags of collapsed monomers and gives them poses. Monomers that are expanded already keep
  theirs, so with nothing new to expand the document and its molecule stay unchanged.
- **Layout and clean up**, `api/c/indigo/src/indigo_layout.cpp#arrangeAtoms`: the ordinary layout sees
  a monomer as a point, so `core/indigo-core/molecule/src/mm_expand.cpp#layoutExpandedMonomers` runs
  after it and lays out the monomers that are expanded already. If only such monomers are to be laid
  out, the ordinary layout is skipped: it would lose the order of strands and components they have.
  Smart layout makes no difference to monomers.

Both work on a molecule object too. It is arranged as a KET document made of it, and the drawing goes
back to the same atoms, because objects of the API address them by index. `layout()` of a KET
document lays out its molecule only: the JSON of the document keeps its places.

## What moves

`core/indigo-core/molecule/src/mm_expand.cpp#Scope` tells the cases apart.

- A newly expanded monomer gets a pose and a place. With a selection, only selected monomers expand.
- Layout of the whole drawing gives every expanded monomer a new pose and place, and collapsed ones
  linked to them follow the links: the ordinary layout may run a chain to the left, while expanded
  monomers go to the right. The drawing keeps its center, or each call would move it further. A
  drawing of expanded monomers only settles by the third call. Next to ordinary molecules or
  ambiguous monomers it may not: the cleaner, which sees points, and this layout pull in turn.
- Every other monomer, expanded or collapsed, keeps its pose. It keeps its place too, unless a new
  monomer needs the room: then it is shifted together with everything connected to it that also
  keeps its pose (`core/indigo-core/molecule/src/mm_expand.cpp#collectKeptBlocks`). Pinning such
  monomers for good puts new ones on top of them, because the canvas distance of collapsed monomers
  is smaller than an expanded monomer.
- The first monomer of a component that keeps its place is never shifted by its own component.
- A ring that gets a new member is laid out anew as a whole, with its single-monomer branches: a
  closed ring has no room for a longer member, and its members turn with their place on the circle.

## Layout

- Resolve connection endpoints by KET reference; do not parse numeric suffixes. In a new non-ring
  layout, prefer rightward R2-to-R1 and downward R3-to-R1 connections, measured between displayed
  attachment atoms. Backbone occurrences favor R1 and its leaving group on the left, R2 and its
  leaving group on the right, and R3 below, even for unoccupied ports. Align the R1-to-R2 attachment
  axis, or the leaving-group axis for shared anchors. Port occupancy must not change that frame.
  For a branch attached through R1 to another monomer's R3, prefer R1 at the top of the branch.
- `core/indigo-core/molecule/src/mm_expand.cpp#_settle` checks each place against what the component
  has drawn so far. If the preferred one is taken, it tries a longer link, then the direction of the
  port in the displayed pose, then fixed turns. A link that runs over a monomer is refused first and
  accepted only when nothing else fits. The last resort leaves the drawing on the preferred side.
- Fully movable R2–R1 backbone rings follow the covalent sequence clockwise, from each R2 to the
  next R1. Fit a common circle to the attachment atoms using rigid template spans and preferred
  connection lengths as chords.
- A ring with links of other kinds, or with members that stay collapsed, puts its members at equal
  angles on a circle, in the order of the links. `Graph::sssrVertices` lists the members of a cycle
  in no particular order, so walk the links instead of trusting it.
- For single-monomer R3–R1 branches on a movable backbone ring, try alternating radial sides. Accept
  an inward placement only if its visible atoms fit inside and clear the backbone, connections, and
  earlier branches. Reflecting a parent across its R1–R2 chord leaves both backbone attachments in
  place. Try the opposite side and, if needed, retry with more ring spacing.
- Hydrogen links between terminal R1 branches of two acyclic strands stay out of the covalent graph
  used for ring detection. If both strands are new, turn the lower one as a rigid unit to face the
  upper one; the upper strand is chosen by the input positions of the paired branches, not by the
  positions after the covalent walk, and ties are broken by document order. If one strand keeps a
  monomer in place, it stays, and the new strand goes to the side its branches look at. Two strands
  that both keep monomers are not paired.
- Components without new monomers never move. One that keeps a monomer in place, or was expanded by
  selection, moves only if it covers another component. The rest is packed by bounds.

## Collision checks

`core/indigo-core/molecule/monomer_footprint.h#FootprintIndex` finds neighbors by position. Comparing
every pair instead is quadratic, and a cyclic RNA of a few hundred nucleotides then takes seconds.
The clearance equals the share of the bond length at which
`core/indigo-core/molecule/src/structure_checker.cpp#overlapping_atoms` reports overlapping atoms.

## Display, cache, and serialization traps

- `core/indigo-core/molecule/transformation.h#DrawingPlacement` is the one definition of a displayed
  pose: rotation around the center of the template, then reflection, shift, position. Both
  `core/indigo-core/molecule/src/base_molecule_properties.cpp#BaseMolecule::applyTransformation` and
  the layout use it, and `core/indigo-core/molecule/transformation.h#fromAffineMatrix` takes a matrix
  apart in the same order. The order is part of the KET contract: Ketcher draws a pose the same way,
  and with the other order a monomer with both `rotate` and `flip` turns by twice its angle there
  while Indigo sees nothing wrong. To turn a drawing, use
  `core/indigo-core/molecule/transformation.h#turn`: a reflected one turns against its own angle.
- An identity transform does not center the source template, so the position of such a monomer is the
  origin of the template and not the center of its drawing. Before an expanded monomer gets a new
  pose, `core/indigo-core/molecule/src/mm_expand.cpp#release` turns one into the other. Wrap new rotations to
  `[-π, π]` before building displayed geometry, since wrapping a full turn can make the transform
  effectively identity. Preserved poses keep their original rotation.
- `core/indigo-core/molecule/src/base_molecule_properties.cpp#BaseMolecule::getAtomBoundingBox`
  follows KET `expanded` (`DisplayOption::Expanded` in the molecule). For a resolved, unambiguous,
  nonempty expanded fragment, measure it after applying the occurrence transform and position,
  without the atoms that leave at used attachment points. A template without an index is looked up by
  name and class: the base `A` and the amino acid `A` share a name. Otherwise, measure the alias at
  the monomer position, or just the point if labels are not measured.
- `core/indigo-core/molecule/src/ket_document.cpp#KetDocument::updateMolecule` redraws the molecule
  given out earlier, in place, so that API objects that address its atoms by index stay valid. It
  converts the document again and copies coordinates, poses, wedges of moved atoms, sequence numbers
  and brackets. Everything the document does not draw, such as a name or a charge set through the
  API, survives; coordinates set through the API, `layout()` included, do not, because the document
  never had them. An atom removed through the API frees its index for another one, so an index alone
  does not identify a monomer.
- Both KET JSON savers keep `transformation.shift` separate from `position`:
  `core/indigo-core/molecule/src/ket_document_json_saver.cpp#KetDocumentJsonSaver::saveMonomer` and
  `core/indigo-core/molecule/src/molecule_json_saver.cpp#writer.Key("shift")`. A shift-only transform
  still activates template centering; folding it into the position and dropping it changes the drawing.

## Verification

The core tests in `core/indigo-core/tests/tests/monomer_expansion_direction.cpp` assert displayed
attachment geometry, kept occurrences and expansion in steps;
`core/indigo-core/tests/tests/expanded_monomers_in_molecule.cpp` covers the molecule of a document and
the box of an expanded monomer. The `api/tests/integration/tests/formats/expand_monomers.py` test covers
serialized KET output, expansion in steps and expansion of molecule objects included;
`api/tests/integration/tests/layout/expanded_monomers.py` covers layout and clean up.
`core/indigo-core/tests/tests/monomer_pose.cpp` fixes the order of rotation and reflection with
literal points.
