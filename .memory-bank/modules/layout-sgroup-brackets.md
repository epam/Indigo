# S-group brackets in the layout

> **Read when:** a ticket is about where the brackets of a polymer S-group stand, or you touch
> `core/indigo-core/layout/sgroup_*` or anything that moves atoms.
> **Skip when:** you only need the promised behaviour: that is
> [../features/sgroup-brackets.md](../features/sgroup-brackets.md).

## Responsibility

Computes the two brackets of every **bracketed** S-group: SRU, COP, COM, MIX, FOR, the generic group GEN and the
polymer types MON, MER, CRO, MOD, GRA and ANY (`core/indigo-core/layout/src/sgroup_nesting.cpp#isBracketed`), from
the coordinates of the atoms, and decides when a group gets new brackets. It does not draw them (render2d), does
not place the brackets of a multiple group
(`core/indigo-core/layout/src/molecule_layout.cpp#_placeSGroupBracketsHorizontal`) or of a superatom (the
renderer's own rules), and looks at nothing outside the group: not at neighbouring atoms, not at the labels of
nested groups.

## Public interface

One class with three calls and a static helper, shared with the values of data S-groups
([layout-sgroup-data.md](./layout-sgroup-data.md)). `SGroupLayout layout(molecule, font_size, label_mode, bond_length)`
remembers where the atoms stand; `layout.update()` places brackets for the groups that have none
(`SGroup::hasBrackets()` is false) and for those whose own atoms moved since construction, for those that gained atoms,
an atom whose index held none at construction, and for those that hold fewer atoms than at construction
(`core/indigo-core/layout/sgroup_layout.h#void update()`); `layout.placeBracketsAnew()` places a pair for every
bracketed group with atoms, whatever brackets it has, and moves no value
(`core/indigo-core/layout/sgroup_layout.h#placeBracketsAnew`); `layout.replaceUnfitBrackets()`, for a structure just
loaded, does the same but keeps the brackets that fit their group
(`core/indigo-core/layout/sgroup_layout.h#replaceUnfitBrackets`, the test is below). All three place nothing in a
structure of two or more atoms that all stand at one point. The font size and the bond length are in the coordinates of
the molecule.

`SGroupLayout layout(molecule)` is given no scale and measures one when it places brackets, not when it is constructed:
the bond length is the mean over the bonds of the structure, the font is 0.4 of it, the renderer's default
(`core/indigo-core/layout/sgroup_layout.h#DEFAULT_FONT_SIZE`), the label mode terminal-hetero. In the table this is
"measured".

Callers:

| Caller | Constructed | `update()` called | Font and bond length |
| --- | --- | --- | --- |
| `MoleculeLayout::_make`: `layout()`, reaction, pathway and R-group layout | before the layout graph runs | after the atoms and the multiple-group brackets are written back | `render-font-size`, `render-label-mode` of the session through `core/indigo-core/layout/molecule_layout.h#setLabelOptions`, called by `api/c/indigo/src/indigo_layout.cpp#setLabelOptions`, `ReactionLayout` and `PathwayLayout`; the default bond length |
| `MoleculeLayout::updateSGroups`: the KET loader | at once | at once: every group there has placeholders | measured |
| `MoleculeCleaner2d::do_clean`: `clean2d()`, both passes | after the trivial-structure returns | after the coordinates are written back | measured |
| `MolfileLoader::_postLoad` | at once | `replaceUnfitBrackets()` at once: the `SDI` / `BRKXYZ` of a bracketed group stay when they fit it | measured |
| `MoleculeCdxmlLoader::_parseCollections`: the molecule and each R-group fragment; `ReactionCdxmlLoader::loadReaction`: each molecule | at once, after the multiple groups are repeated | `replaceUnfitBrackets()` at once | measured |
| `CmlLoader::_loadMoleculeElement` | at once, after the S-groups are read | `replaceUnfitBrackets()` at once | measured |
| `ReactionLayout::make`, `PathwayLayout::make`: the metalayout's move and scale of whole molecules | before `Metalayout::process()` / `buildLayoutTree()` | after `process()` / `applyLayout()` | the same options |
| `MoleculeRenderInternal::_placeMissingBrackets`: a drawing of a bracketed group without a pair of brackets | at once, on the renderer's copy of the molecule | at once | the font and the bond length of the drawing, its `render-label-mode` |
| `MoleculeCdxmlSaver::saveMoleculeFragment`: the export to CDX and CDXML | at once, on the saver's copy of the molecule | at once: only groups without brackets change | measured |
| `UnfoldAndLayoutHydrogens`: `unfoldHydrogens()` and `foldUnfoldHydrogens()` of a molecule, a reaction or a pathway | before the hydrogens are added | after they are laid out | measured, the new bonds included |
| `_foldHydrogens` (`api/c/indigo/src/indigo_misc.cpp#_foldHydrogens`): `foldHydrogens()` and `foldUnfoldHydrogens()` of a molecule, a reaction or a pathway | before the hydrogens are removed | after | measured |
| `indigoNormalize`: `normalize()` | before the hydrogens are removed | after the charges are neutralized | measured |
| `indigoAlignAtoms` | after the atoms and, through `transformPositions`, the brackets and values have moved | at once after a shift; after a turn, a mirror or a scale `placeBracketsAnew()` instead, for every bracketed group with atoms | measured |

`SGroupLayout::setBrackets(sgroup, box)` (`core/indigo-core/layout/sgroup_layout.h#setBrackets`) replaces the
brackets of a group with the pair on the left and right sides of a box, in the order of invariant A12. The three calls
place every pair through it, and the CDXML reader calls it for a pair bracket graphic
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

That is the whole rule. A bond length here is the one the caller gives or the measured one. The ticket's two pictures
are the fixtures `api/tests/integration/tests/layout/molecules/sgroups/ticket-single-sru.mol` and
`api/tests/integration/tests/layout/molecules/sgroups/ticket-nested-copolymer.mol`, pinned as loaded and after
`layout()` by `api/tests/integration/tests/layout/sgroup_brackets.py`, next to the fourteen earlier mock-ups.

## When loaded brackets fit

`replaceUnfitBrackets()` keeps the brackets of a group
(`core/indigo-core/layout/src/sgroup_layout.cpp#_hasFittingBrackets`) when all of this holds:

- there are exactly two, neither of zero length, both vertical;
- each has a part of its length at the height of the atoms, between the lowest and the highest centre;
- all atom centres of the group are strictly between them, and so are the brackets of the groups nested in it;
- neither touches the box of a label of its atoms.

A contracted superatom counts as one point, where the renderer puts its label, when the group holds all its atoms: a
pair drawn around `Ph` leaves the hidden ring outside. A group inside a superatom is tested by its own atoms.

The margins are not asked for, nor that a bracket covers the whole height: in files a side chain can hang below the pair
of its unit. The order of the two brackets does not matter and stays. The groups are taken deepest first, so a parent is
tested against what its children have by then, new pairs included. The label boxes are measured at the mean bond length,
so whether a pair fits does not depend on the scale of the file, except in a structure without bonds, which is measured
by 1.0.

## Nesting

`SGroupNesting` takes the parent the structure names — through `MoleculeSGroups::resolveParents`, as everything
else that needs a parent (invariant A15) — when it is a bracketed group containing the child's atoms, otherwise
the smallest bracketed group strictly containing them
(`core/indigo-core/layout/src/sgroup_nesting.cpp#_findParent`). Two groups with the same atoms and no parent
link are **not** nested, and their brackets coincide. A parent loop from the file is cut. A multiple group can
be a child, never a parent.

The nesting is built only when a group may need brackets, from the groups as they are then: after
`unfoldHydrogens()` a group is nested by its atoms with their hydrogens, which can change its parent. The atoms of
each group are sorted once, an atom listed twice counted once, and the parent of a group is looked for only among the
bracketed groups that hold its smallest atom (`core/indigo-core/layout/src/sgroup_nesting.cpp#_findParent`), so
groups side by side cost time linear in their atoms; the depth of a group is a walk up its parents.

## Constraints & traps

- **The unit depends on the constructor**
  ([../adr/bracket-margins-by-mean-bond-length.md](../adr/bracket-margins-by-mean-bond-length.md)). With a font it is
  the `bond_length` given, `LayoutOptions::DEFAULT_BOND_LENGTH` unless given: the layouts, which draw at that length,
  and the renderer, which passes the unit of its drawing ([render-sgroups.md](./render-sgroups.md)). Without a font it
  is the mean bond length. A caller that has a scale of its own and takes the short constructor gets brackets out of
  proportion with its labels, and only a picture at another bond length shows it.
- **The mean is taken when the brackets are placed** (`core/indigo-core/layout/src/sgroup_layout.cpp#_meanBondLength`),
  over all bonds, those to hydrogens included, as the renderer scales a molecule. `unfoldHydrogens()` adds bonds mostly
  1.0 long whatever the scale, so a mean taken at construction is off by then. The copies of the atoms of a multiple
  group are left out (`core/indigo-core/layout/src/sgroup_layout.cpp#_copiesInMultipleGroups`), unless the group does
  not say which atoms it repeats, as some MOL files. A structure without other bonds is measured by 1.0, while the
  renderer then takes the mean distance to the closest atom. `BaseMolecule::getBondsMeanLength` is not used: it calls
  `hypot` on floats (A10).
- **Nothing outside the group is looked at.** A bracket runs through a neighbouring atom, the `*` at a chain
  end or a label when it stands within the margin; the texts of a child (`n`, the repeat pattern) are not
  part of the child's bracket box, so a parent bracket 0.4 away can still touch a long one. There is no least length: a
  one-atom group without a label gets brackets 0.6 long.
- **The font comes from the layout options only in `layout()`.** The option is a size relative to the bond length
  (`core/indigo-core/layout/metalayout.h#getFontSizeInAngstroms`); 40 pt at the default 100 px bond is the default 0.4.
  Loaders and `clean2d()` have no options and measure at the default, so the brackets a structure gets on load can
  differ from those `layout()` with a font option gave it. Brackets that such a layout moved out come back from a file,
  since they fit; those placed for smaller labels are replaced when a label of the default size touches one.
- **The place of a superatom's label is worked out twice.** The test of loaded brackets
  (`core/indigo-core/layout/src/sgroup_layout.cpp#_labelPosition`) repeats the rule by which the renderer collapses a
  superatom (`core/render2d/src/render_internal.cpp#_prepareSGroups`): the stored position, or the middle of the atoms
  bonded outside, or that of all atoms. Changed in one place only, brackets are judged by a point the picture does not
  show. The box a new pair is placed around still takes every atom where it is stored.
- **Label sizes are estimates**: 0.7 of the font size per character, with the hydrogens on the side the renderer draws
  them, beside the symbol or above or below it ([atom-labels.md](./atom-labels.md)). The font type is not consulted.
- **A loader replaces the brackets that do not fit, `update()` keeps what it finds.** Since Indigo 1.52 the loaders of
  MOL, CDX, CDXML and CML call `replaceUnfitBrackets()` as their last step on the S-groups
  ([../adr/loaded-brackets-that-fit-are-kept.md](../adr/loaded-brackets-that-fit-are-kept.md)). A group without atoms
  and a structure whose atoms all stand at one point keep what they have. A new loader needs the same call, after
  everything that adds atoms to a group: without it slanted or misplaced brackets of its files stay, and no error shows
  it. The CMF loader does not call it, since it gives back the coordinates it stored, and the CXSMILES loader does not
  either: it leaves placeholders (A14), also when the string has atom coordinates, and the renderer and the CDX and
  CDXML export place the pair on their copies.
- **A fixture brings only fitting brackets of a bracketed group to the code under test**: the loader has replaced the
  others, and the test stays green without checking what it was written for. A test that needs them sets them with
  `setSGroupBrackets` after the load, as `api/tests/integration/tests/formats/cdx_polymer_sgroups.py#load_to_export`
  does, which works for a repeating unit and a generic group.
- **Brackets are kept by `update()` while the group's atoms stay**, even when a child gets new brackets underneath them;
  on load a parent is tested against them, but not for the space of 0.4, so the two pairs can stand close. A layout of a
  selection therefore re-places only the groups it moved, including the unselected fragments the layout packs anew. A
  turn, a mirror or a scale by `alignAtoms()` re-places every bracketed group with atoms, those whose atoms stay
  included.
- **References with layout coordinates are generated on Linux** (invariant A10). On an ARM Mac two `clean2d`
  references of `sgroup_brackets.py` differ in the fourth decimal.
- **The list of bracketed types is shared.** `isBracketed` also decides which groups the renderer gives a pair before
  drawing (`core/render2d/src/render_internal.cpp#_lacksBracketPair`) and which groups the CDX and CDXML export places
  brackets for on its copy. A type added to the list gets a pair there too, and its parents make room for it: the
  picture of the type changes, and the brackets of its parents change even where the type itself is not written.
- The order of the two brackets is the convention of the files Indigo writes; nothing in Indigo reads it, the
  renderer finds the closing bracket by position (A12). Zero-length brackets are placeholders (A14).
