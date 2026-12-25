# S-groups in the renderer

> **Read when:** you touch `core/render2d/render_sgroups.*`, `core/indigo-core/molecule/sgroup_brackets.*` or
> `sgroup_bracket_label.*`, or the way `MoleculeRenderInternal` draws S-groups, or you add the drawing of an
> S-group type.
> **Skip when:** you only need the promised picture: that is
> [../features/sgroup-rendering.md](../features/sgroup-rendering.md).

Since Indigo 1.51.

## Responsibility

Turns the S-groups of a molecule into the items the renderer draws: brackets with hooks, labels, repeat
patterns, data values. It does not decide where brackets stand in the structure (the layout does,
[layout-sgroup-brackets.md](./layout-sgroup-brackets.md)); for a bracketed group that arrives without brackets
it runs the same layout class on the renderer's private copy of the molecule.

## Public interface

Two classes in `core/render2d/render_sgroups.h`, used by `MoleculeRenderInternal::_initSGroups` only, and two in
the core that the drawers call:

- `SGroupRenderer::create(sgroup)` gives the drawer of a type, `nullptr` only for a value that is no S-group type:
  since Indigo 1.52 every type has a drawer. `draw(sgroup, frame, canvas)` adds the items of the group;
  `frameForChildren` is what a relative data value without atoms of its own is drawn from, passed down the tree of
  groups.
- `SGroupCanvas`: what a drawer may know and do. Atom positions and label boxes on the page, whether two atoms are
  bonded, the structure-to-page transform, the line width, and adding a bracket or a measured text to the group being
  drawn. It is a friend of `MoleculeRenderInternal` and calls its transform and its text bookkeeping, so neither
  exists twice.
- `SGroupBrackets` (`core/indigo-core/molecule/sgroup_brackets.h`): the rules read off brackets already on the
  page: the closing bracket, the lower and the upper end, the side of the hooks, the gap of a pair.
- `SGroupBracketLabel::text(sgroup)` (`core/indigo-core/molecule/sgroup_bracket_label.h`): the label of a
  polymer S-group, a component, a mixture and a formulation, empty for the other types; `BracketedGroupRenderer`, the
  base of the drawers of these eleven types, returns it from `_label`. `SGroupRenderer` itself does not: invariant
  A21. `PatternedGroupRenderer` between them adds the repeat pattern for the types that have one: all but the monomer,
  the component, the mixture and the formulation.

To draw a type differently: a subclass that overrides what differs (`_brackets`, `_hookLength`, `_labelOffset`,
`_placeLabel`, `_label`, `_repeatPattern`, `frameForChildren`, or `draw` itself as `DataSGroupRenderer` does)
and one line in `create`.

## Dependencies / Dependents

Reads `SGroup` and its subclasses; writes `MoleculeRenderData` (`sgroups`, `brackets`, `textitems`); measures
text through `RenderContext::setTextItemSize`. `MoleculeRenderInternal::_placeMissingBrackets` calls
`SGroupLayout::update()` on the renderer's copy. The items are drawn by `_renderSGroups`, which the
change did not touch.

## Constraints & traps

- **The two classes in the core have a second caller.** The export to CDX and CDXML takes the closing bracket
  from `SGroupBrackets` and writes the text of `SGroupBracketLabel` next to it
  ([cdxml-sgroups.md](./cdxml-sgroups.md)). A change of the label text or of the closing-bracket rule changes those
  files and their references (`api/tests/integration/tests/formats/ref/sgroup/`), not only pictures.
- **Page coordinates have y down.** The rules are stated with y up; `SGroupBrackets` is the one place
  where "lower" means the greater y and "upper" the smaller. A label position computed anywhere else must go
  through its functions, or it lands on the wrong end of a swapped or turned bracket.
- **Three units of length.** `SGroupRenderer::LABEL_OFFSET` and `BRACKET_HOOK` are in drawing units, where one
  unit is the nominal bond and the font size and the line width are given too; they are not multiplied by the
  scale. `HOOK_SHARE_OF_BRACKET` (generic groups, superatoms) is a share of the bracket's length. The renderer's
  own pair around atom labels and the superatom's label offset are in line widths (`lineWidth`), as they were
  before the change.
- **Missing brackets are placed in `render()`, not in `setMolecule`.** The scale is known only after
  `_precalcScale`; `_placeMissingBrackets` gives `SGroupLayout` one drawing unit in molecule coordinates
  (`1 / _scale`) as the bond length and the label font in the same coordinates, so the pair follows the drawn
  bond and `render-font-size`. A bracketed group with fewer than two brackets counts as having none
  (`_lacksBracketPair`): its single bracket is cleared on the copy first. A generic group is bracketed in this
  sense (`SGroupNesting::isBracketed`), so it gets the layout's pair here too; `GenericGroupRenderer` falls back to
  its own pair around the atoms only when the layout places none.
- **The bracket style is a shape, not a type.** `SGroupRenderer::draw` hands `brk_style` to `SGroupCanvas::addBracket`,
  and `RenderContext::drawBracket` chooses the path (`core/render2d/src/render_context.cpp#_roundBracketPath`,
  `core/render2d/src/render_context.cpp#_curlyBracketPath`); no drawer looks at it. Both shapes are Bezier curves in the
  frame of the bracket (`core/render2d/src/render_context.cpp#BracketFrame`), computed with `sqrt` only, so a picture
  does not depend on the elementary functions of a platform (invariant A10). The depth of a shape is the hook, capped at
  half the bracket: a deeper arc would be longer than the square bracket. `SHIFT_OUTWARDS` moves a shape out by half its
  depth, so a round or a curly bracket reaches past the line that everything placed by `SGroupBrackets` is measured
  from.
- **A text item is placed by its top left corner** (`bbp`), after `setTextItemSize` has measured it:
  `SGroupCanvas::addText` measures, the caller places. Anything anchored at the bottom needs `bbsz.y`, so it
  cannot be placed before the measurement.
- **The molecule is copied** in `setMolecule` when a bracketed group lacks a pair (`_hasMissingBrackets`), as it
  already is for contracted superatoms and multiple groups (`_prepareSGroups`); the brackets go to the copy, the
  caller's molecule is not changed. A multiple group is collapsed before drawing, so its drawer sees the
  remaining atoms. The copy renumbers atoms and bonds when the original has gaps: ids shown in the picture go
  through `_originalAtom` and `_originalBond`, which map back only for a copy made for brackets alone
  (`_copy_only_renumbers`). After a collapse the ids are those of the copy, as before:
  `BaseMolecule::collapse` writes copy indices into the bond mapping.
- **Hooks of a pair are capped by its gap, for bracketed and multiple groups.** `SGroupRenderer::_hookLength`
  returns the shorter of `BRACKET_HOOK` and `LONGEST_HOOK_SHARE_OF_GAP` of `SGroupBrackets::pairGap()`. Generic
  groups and superatoms override it and are not capped: their hooks stay 0.15 of the bracket, however narrow
  the pair. Three or more brackets, or two in one place, are not capped.
- **The colour property is not a drawing.** A data S-group named by `render-atom-color-property` colours its
  atoms and is skipped, children included, before any drawer runs (`MoleculeRenderInternal::_colorAtomsFrom`).
- **An unnamed superatom no longer gets an empty text item.** Before the change that item widened the picture;
  references of such pictures are a little smaller now (`sa-mono` in the rendering tests).
- **A relative data value with no origin is not drawn.** Before the change it was added with a NaN position;
  now `DataSGroupRenderer::draw` returns before adding it.
- **An attached value stands at the middle of its bond only where it fits** (since Indigo 1.52,
  `core/render2d/src/render_sgroups.cpp#_placeOnBond`): two bonded atoms, a text box whose diagonal is no longer than
  the bond, and `GAP_TO_ATOM` to the boxes of both atoms (`core/render2d/src/render_sgroups.cpp#SGroupCanvas::atomBox`:
  the label, or the point of an atom without one). The length matters apart from the labels: on a vertical or slanted
  bond a long value touches no label and still runs over the bonds around.
- **On a steep bond the value stands to the right of the middle, not on it.** The line of a steep bond runs along the
  upright strokes of the text and hides them; the line of a flatter one crosses them, and the value is centred on it.
  Steep is a slope above `core/render2d/render_sgroups.h#STEEP_BOND_SLOPE`, about 50 degrees from the horizontal. The
  text box is moved right until it would be `GAP_TO_ATOM` clear of a triple bond
  (`core/render2d/src/render_sgroups.cpp#SGroupCanvas::tripleBondHalfWidth`), so from a single bond it stands farther.
  The gap to the atoms is tested after the move, and the length of the value before it.
- **An attached value with neither atoms nor bonds is not drawn** (since Indigo 1.52): it has no atom to stand next
  to, and `DataSGroupRenderer::draw` returns first. Data of the whole molecule, and the groups without atoms or bonds
  that go with it, are skipped earlier, in `MoleculeRenderInternal::_initSGroups`, which still draws a group with
  atoms or bonds under them (invariant A22).
- **The collapse of a multiple group keeps a group without atoms while an ancestor keeps an atom.**
  `BaseMolecule::collapse` removes atoms, and since Indigo 1.52 a removal keeps such a group (invariant A22), so a
  detached value of it is drawn where its position says; before, the collapse dropped every group without atoms.
