# S-group brackets in the layout

> **Read when:** a ticket is about where the brackets of a polymer S-group stand, or you touch
> `core/indigo-core/layout/sgroup_*` or anything that moves atoms.
> **Skip when:** you only need the promised behaviour: that is
> [../features/sgroup-brackets.md](../features/sgroup-brackets.md).

Verified on 2026-11-11.

## Responsibility

Computes the two brackets of every **bracketed** S-group: SRU, COP, COM, MIX, FOR, the generic group GEN and the
polymer types MON, MER, CRO, MOD, GRA and ANY (`core/indigo-core/layout/src/sgroup_nesting.cpp#isBracketed`), from
the coordinates of the atoms, and decides when a group gets new brackets. It does not draw them (render2d), does
not place the brackets of a multiple group
(`core/indigo-core/layout/src/molecule_layout.cpp#_placeSGroupBracketsHorizontal`) or of a superatom (the
renderer's own rules), and looks at nothing outside the group: not at neighbouring atoms, not at the labels of
nested groups.

## Public interface

One class, three calls and a static helper, shared with the values of data S-groups
([layout-sgroup-data.md](./layout-sgroup-data.md)). `SGroupLayout layout(molecule, font_size, label_mode, bond_length)`
remembers where the atoms stand; `layout.update()` places brackets for the groups that have none
(`SGroup::hasBrackets()` is false) and for those whose own atoms moved since construction, for those that gained atoms,
an atom whose index held none at construction, and for those that hold fewer atoms than at construction
(`core/indigo-core/layout/sgroup_layout.h#void update()`); `layout.placeBracketsAnew()` places a pair for every
bracketed group with atoms, whatever brackets it has, and moves no value
(`core/indigo-core/layout/sgroup_layout.h#placeBracketsAnew`). Both place nothing in a structure of two or more atoms
that all stand at one point. The font size is in the coordinates of the molecule and defaults to the renderer's font at
the default bond length (`core/indigo-core/layout/sgroup_layout.h#DEFAULT_FONT_SIZE`), the label mode to
terminal-hetero.

Callers:

| Caller | Constructed | `update()` called | Font |
| --- | --- | --- | --- |
| `MoleculeLayout::_make`: `layout()`, reaction, pathway and R-group layout | before the layout graph runs | after the atoms and the multiple-group brackets are written back | `render-font-size`, `render-label-mode` of the session through `core/indigo-core/layout/molecule_layout.h#setLabelOptions`, called by `api/c/indigo/src/indigo_layout.cpp#setLabelOptions`, `ReactionLayout` and `PathwayLayout` |
| `MoleculeLayout::updateSGroups`: the KET loader | at once | at once: every group there has placeholders | default |
| `MoleculeCleaner2d::do_clean`: `clean2d()`, both passes | after the trivial-structure returns | after the coordinates are written back | default |
| `MolfileLoader::_postLoad` | at once | `placeBracketsAnew()` at once: the `SDI` / `BRKXYZ` of a bracketed group are replaced | default |
| `MoleculeCdxmlLoader::_parseCollections`: the molecule and each R-group fragment; `ReactionCdxmlLoader::loadReaction`: each molecule | at once, after the multiple groups are repeated | `placeBracketsAnew()` at once | default |
| `CmlLoader::_loadMoleculeElement` | at once, after the S-groups are read | `placeBracketsAnew()` at once | default |
| `ReactionLayout::make`, `PathwayLayout::make`: the metalayout's move and scale of whole molecules | before `Metalayout::process()` / `buildLayoutTree()` | after `process()` / `applyLayout()` | the same options |
| `MoleculeRenderInternal::_placeMissingBrackets`: a drawing of a bracketed group without a pair of brackets | at once, on the renderer's copy of the molecule | at once | the font and the bond length of the drawing, its `render-label-mode` |
| `MoleculeCdxmlSaver::saveMoleculeFragment`: the export to CDX and CDXML | at once, on the saver's copy of the molecule | at once: only groups without brackets change | default |
| `UnfoldAndLayoutHydrogens`: `unfoldHydrogens()` and `foldUnfoldHydrogens()` of a molecule, a reaction or a pathway | before the hydrogens are added | after they are laid out | default |
| `_foldHydrogens` (`api/c/indigo/src/indigo_misc.cpp#_foldHydrogens`): `foldHydrogens()` and `foldUnfoldHydrogens()` of a molecule, a reaction or a pathway | before the hydrogens are removed | after | default |
| `indigoNormalize`: `normalize()` | before the hydrogens are removed | after the charges are neutralized | default |
| `indigoAlignAtoms` | after the atoms and, through `transformPositions`, the brackets and values have moved | at once after a shift; after a turn, a mirror or a scale `placeBracketsAnew()` instead, for every bracketed group with atoms | default |

`SGroupLayout::setBrackets(sgroup, box)` (`core/indigo-core/layout/sgroup_layout.h#setBrackets`) replaces the
brackets of a group with the pair on the left and right sides of a box, in the order of invariant A12. `update()`
and `placeBracketsAnew()` place every pair through it, and the CDXML reader calls it for a pair bracket graphic
([cdxml-sgroups.md](./cdxml-sgroups.md)).

`Metalayout::adjustMol`, `BaseMolecule::scale` and `BaseMolecule::offsetCoordinates` carry every group's real
brackets along through `core/indigo-core/molecule/molecule_sgroups.h#transformPositions` (invariant A13), with the
positions of data values ([layout-sgroup-data.md](./layout-sgroup-data.md)); that is what the brackets of the other
S-group types get, and what the reaction and pathway layouts then override for the bracketed types, because a scale
changes the margins. `indigoAlignAtoms` calls `transformPositions` itself and keeps what it carried after a shift;
after a turn, a mirror or a scale it calls `placeBracketsAnew()`, so every bracketed group with atoms keeps two
vertical brackets with the opening one on the left, also when its own atoms stay. A turn below about 0.001 rad or a
scale within 0.001 of 1 counts as a shift (`api/c/indigo/src/indigo_molecule_operations.cpp#_turnsOrScales`). The
standardizer centres through `offsetCoordinates`.

## How a group is placed

Groups are taken deepest first (`SGroupNesting::bracketedDeepestFirst`), so a parent sees the brackets of its
children. For one group (`core/indigo-core/layout/src/sgroup_layout.cpp#_bracketsBox`):

1. **Atoms box**: the union of its atoms' boxes, each the centre of an atom drawn without a label and the box of
   its label otherwise, as `core/indigo-core/molecule/src/base_molecule_properties.cpp#getAtomBoundingBox`
   estimates it (`core/indigo-core/layout/src/sgroup_layout.cpp#_atomsBox`).
2. **Margin and space**: the atoms box grows by the margin, 0.1 bond lengths to the left and the right and 0.3
   up and down; the box spanned by each child's brackets grows by the space, 0.4 to the left and the right and
   0.3 up and down. The brackets stand on the left and the right side of the union of these boxes, so
   whichever reaches further wins (`core/indigo-core/layout/sgroup_layout.h#HORIZONTAL_MARGIN`). A group
   without children gets exactly the margin; a parent whose children cover its atoms gets exactly the space
   past their brackets.

That is the whole rule. The ticket's two pictures are the fixtures
`api/tests/integration/tests/layout/molecules/sgroups/ticket-single-sru.mol` and
`api/tests/integration/tests/layout/molecules/sgroups/ticket-nested-copolymer.mol`, pinned as loaded and after `layout()` by
`api/tests/integration/tests/layout/sgroup_brackets.py`, next to the fourteen earlier mock-ups.

## Nesting

`SGroupNesting` takes the parent the structure names — through `MoleculeSGroups::resolveParents`, as everything
else that needs a parent (invariant A15) — when it is a bracketed group containing the child's atoms, otherwise
the smallest bracketed group strictly containing them
(`core/indigo-core/layout/src/sgroup_nesting.cpp#_findParent`). Two groups with the same atoms and no parent
link are **not** nested, and their brackets coincide. A parent loop from the file is cut. A multiple group can
be a child, never a parent.

`update()` builds the nesting only when a group needs brackets, from the groups as they are then: after
`unfoldHydrogens()` a group is nested by its atoms with their hydrogens, which can change its parent. The atoms of
each group are sorted once, an atom listed twice counted once, and the parent of a group is looked for only among the
bracketed groups that hold its smallest atom (`core/indigo-core/layout/src/sgroup_nesting.cpp#_findParent`), so
groups side by side cost time linear in their atoms; the depth of a group is a walk up its parents.

## Constraints & traps

- **The unit is the `bond_length` of the constructor**, `LayoutOptions::DEFAULT_BOND_LENGTH` unless given. The
  layout and the loaders leave the default: a structure they handle at another scale gets margins of 0.1 and
  0.3 absolute, out of proportion with its bonds. The renderer passes the bond length of its drawing
  ([render-sgroups.md](./render-sgroups.md)).
- **Nothing outside the group is looked at.** A bracket runs through a neighbouring atom, the `*` at a chain
  end or a label when it stands within the margin; the texts of a child (`n`, the repeat pattern) are not
  part of the child's bracket box, so a parent bracket 0.4 away can still touch a long one. There is no least length: a
  one-atom group without a label gets brackets 0.6 long.
- **The font comes from the layout options only in `layout()`.** The option is a size relative to the bond length
  (`core/indigo-core/layout/metalayout.h#getFontSizeInAngstroms`); 40 pt at the default 100 px bond is the default 0.4.
  Loaders and `clean2d()` have no options and measure at the default, so the brackets a structure gets on load can
  differ from those `layout()` with a font option gave it, also when the file holds them: before Indigo 1.52 a loader
  kept those.
- **Label sizes are estimates**: 0.7 of the font size per character, with the hydrogens on the side the
  renderer draws them, beside the symbol or above or below it ([atom-labels.md](./atom-labels.md)). The font
  type is not consulted.
- **A loader places the pairs anew, `update()` keeps what it finds.** Since Indigo 1.52 the loaders of MOL, CDX, CDXML
  and CML call `placeBracketsAnew()` as their last step on the S-groups, so the coordinates they read for a bracketed
  group are lost ([../adr/loaded-brackets-are-placed-anew.md](../adr/loaded-brackets-are-placed-anew.md)), but for a
  group without atoms and a structure whose atoms all stand at one point. A new loader needs the same call, after
  everything that adds atoms to a group: without it the brackets of its files stay where they are, and no error shows
  it. The CMF loader does not call it, since it gives a stored structure back as it was, and the CXSMILES loader does
  not either: it leaves placeholders (A14), also when the string has atom coordinates, and the renderer and the CDX and
  CDXML export place the pair on their copies.
- **A fixture no longer brings unusual brackets of a bracketed group to the code under test**: the loader has replaced
  them, and the test stays green without checking what it was written for. A test that needs them sets them with
  `setSGroupBrackets` after the load, as `api/tests/integration/tests/formats/cdx_polymer_sgroups.py#OWN_BRACKETS`
  does, which works for a repeating unit and a generic group.
- **Brackets are kept by `update()` while the group's atoms stay**, even when a child gets new brackets underneath
  them. A layout of a selection therefore re-places only the groups it moved, including the unselected fragments the
  layout packs anew. A turn, a mirror or a scale by `alignAtoms()` re-places every bracketed group with atoms, those
  whose atoms stay included.
- **References with layout coordinates are generated on Linux** (invariant A10). On an ARM Mac two `clean2d`
  references of `sgroup_brackets.py` differ in the fourth decimal.
- **The list of bracketed types is shared.** `isBracketed` also decides which groups the renderer gives a pair before
  drawing (`core/render2d/src/render_internal.cpp#_lacksBracketPair`) and which groups the CDX and CDXML export places
  brackets for on its copy. A type added to the list gets a pair there too, and its parents make room for it: the
  picture of the type changes, and the brackets of its parents change even where the type itself is not written.
- The order of the two brackets is the convention of the files Indigo writes; nothing in Indigo reads it, the
  renderer finds the closing bracket by position (A12). Zero-length brackets are placeholders (A14).
