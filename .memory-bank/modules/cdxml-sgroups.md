> **Read when:** you touch `core/indigo-core/molecule/cdxml_bracketed_group_*` or `cdxml_sgroup_usage.*`, or the way
> the CDXML loaders and the saver handle `bracketedgroup`, bracket graphics and crossing bonds.
> **Skip when:** you only need the promised behaviour: that is
> [../features/cdx-sgroups.md](../features/cdx-sgroups.md).

<!-- STUB: covers the three classes for the five bracketed types and the traps around them. The older path of the
loader for multiple groups, generic groups and superatoms is named here, not described. -->

# Bracketed groups of CDX and CDXML

Since Indigo 1.51.

## Responsibility

Reads and writes the S-groups of the five bracketed types (SRU, COP, COM, MIX, FOR) as `bracketedgroup` objects.
Multiple groups, generic groups and superatoms stay in the older code of the loader
(`core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#implemeted_brackets`), which reads neither crossing bonds
nor bracket graphics; every other usage gives no S-group.

## Public interface

- `CdxmlSGroupUsage` (`core/indigo-core/molecule/cdxml_sgroup_usage.h`): the one table between a `BracketUsage` and
  an S-group type with its subtype, in both directions. A type is read and written by these classes exactly when it has a row.
- `CdxmlBracketedGroupReader` (`core/indigo-core/molecule/cdxml_bracketed_group_reader.h`): `reads(group)` says
  whether the usage of the group, its own or that of its bracket graphics, is in the table; `read(group)` adds the
  S-group and returns its index, or nothing for a group that names no atom of the molecule. A node drawn as an
  abbreviation stands for the atoms of its fragment, which the loader maps after it adds the atoms
  (`core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#_mapAbbreviationsToAtoms`).
- `CdxmlBracketedGroupWriter` (`core/indigo-core/molecule/cdxml_bracketed_group_writer.h`): `write(page)` adds the
  bracket graphics and the groups of one molecule; `hasGroupWithoutBrackets(molecule)` tells the saver whether
  brackets have to be placed first.

None of the three knows the binary form. The loader gives the reader what it parsed from CDXML attributes, the usage
and the bracket type already as the numbers of `CDXConstants.h`, and the writer produces CDXML attributes. Binary
CDX goes through the same code: the binary reader turns the number of an enumerated property into its CDXML name
(`core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#parseCDXINT8`,
`core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#parseCDXINT16`), the binary writer turns the name back
(`core/indigo-core/molecule/src/molecule_cdxml_saver.cpp#writeBinaryValue`). A new enumerated property needs its two
tables in `core/indigo-core/molecule/CDXCommons.h` and a case in each of the two: without the case in the reader the
code gets the number as text instead of the name. The CDXML tests stay green either way; only the binary ones show
it.

## Dependencies / Dependents

| Caller | What it hands over |
| --- | --- |
| `MoleculeCdxmlLoader::_addBracket` | every group of a molecule: the reader first, the older code for what it does not read |
| `MoleculeCdxmlLoader::_parseCollections` | a group of the page that names an atom or an abbreviation of an R-group fragment and none of the molecule itself goes to the loader of that fragment, with the bracket graphics it refers to (`core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#_rgroupFragmentLoaderWithAtomOf`) |
| `ReactionCdxmlLoader::loadReaction` | each group of a tree on its own, to the reactant, product, intermediate or agent of the first atom or abbreviation it names itself or of the inner atom of one of its crossing bonds; a nested group in another molecule than its parent gets no parent (`core/indigo-core/reaction/src/reaction_cdxml_loader.cpp#_loadBracketedGroup`) |
| `MoleculeCdxmlSaver::saveMoleculeFragment` | the saver's copy of the molecule, after `SGroupLayout(*mol).update()` has given brackets to the groups without them; the layout is built only when such a group exists |

The reader calls `SGroupLayout::setBrackets` for a pair graphic, and the loaders replace the brackets that do not fit
their group with `SGroupLayout::replaceUnfitBrackets()` once the multiple groups are repeated
([layout-sgroup-brackets.md](./layout-sgroup-brackets.md)), since Indigo 1.52; the style, usage and repeat pattern of a
bracket graphic reach the S-group either way. The graphics of a generic group are not read, so it always gets a new
pair. The writer takes the closing bracket from `SGroupBrackets` and the label text from `SGroupBracketLabel`, both
shared with the renderer ([render-sgroups.md](./render-sgroups.md)).

## Constraints & traps

- **Ids belong to one molecule, bracket graphics to the file.** The reader resolves `BracketedObjectIDs`, `BondID`
  and `GraphicID` through maps the loader filled while it read one molecule. A reaction is read molecule by
  molecule with one loader, so the id maps are kept per molecule (`CdxmlMoleculeIds`) and swapped into the loader
  for each group, not copied (`core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#_swapIds`), while the bracket
  graphics are parsed once for the page and are not cleared between molecules
  (`core/indigo-core/molecule/molecule_cdxml_loader.h#_bracket_graphics`).
- **A multiple group is repeated after all the groups are read.** Repeating it removes its end bond and adds new
  ones, so a group read afterwards would look up the id of a bond that is gone; the loader collects the multiple
  groups and repeats them at the end (`core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#expandMultipleGroups`,
  which the reaction loader calls too). The copies join the groups of the five types that hold all the repeated atoms
  and more, or the same atoms when the multiple group is nested in them
  (`core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#_bracketedGroupsAround`). `removeBond` takes the
  removed bond out of the crossing bonds of every group; each such group gets back the new bond with one end among
  its atoms (`core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#_addFirstCrossingBond`), so the copies must
  have joined the groups around before. The copy that is merged on each repetition is cleared of the five types and
  of generic and multiple groups, or a component over the repeated atoms would be repeated with them; superatoms,
  the abbreviations of each copy, and data groups are still repeated.
- **Two coordinate frames in one file.** The loader of the page subtracts the `BoundingBox` of the document from
  every point it parses; the loader of an R-group fragment never sees that attribute. A group handed to the loader
  of a fragment takes the bracket graphics it refers to shifted back by the box
  (`core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#_lendBracketGraphics`); the loader of a fragment does
  not read the page.
- **Malformed ids are skipped only where the reader of the groups reads them.** `GraphicID`, `BondID`, the id of a
  bracket graphic, `ComponentOrder` and, where the reaction loader looks for the molecule of a group, its
  `BracketedObjectIDs` and `InnerAtomID` go through
  `core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#parseNumber`; ids of atoms and the `BracketedObjectIDs`
  the reader takes go through `AutoInt`, which throws the `std::invalid_argument` of `stoi`.
- **A bond to a superatom is written under a second id.** The saver numbers every bond, then writes a bond of a
  superatom to the outside, contracted or not, under a new id and records it
  (`core/indigo-core/molecule/src/molecule_cdxml_saver.cpp#_bonds_ids[nei_edge_idx] = _id`). A `crossingbond` must
  take its `BondID` from that map.
- **Groups go on the page, not where the fragment went.** The specification lets only a page or another
  `bracketedgroup` hold a `bracketedgroup`, and an `altgroup` hold only groups, fragments, text and object tags. The saver
  writes the fragments of an R-group inside the `altgroup` and leaves its current element there
  (`core/indigo-core/molecule/src/molecule_cdxml_saver.cpp#saveRGroup`), so the writer is given the page
  (`core/indigo-core/molecule/src/molecule_cdxml_saver.cpp#write(*_page)`).
- **Nesting on export follows the stored parents**, not containment by atoms: nesting by atoms adds a parent to
  the round trip of a file that has none, and `SGroupNesting` drops a stored parent that does not hold all the atoms
  of its child. The groups that form a loop of parents, counted through groups of any type, are all written on the
  page (`core/indigo-core/molecule/src/cdxml_bracketed_group_writer.cpp#_cutLoops`): any cut inside the loop would
  depend on the order of the groups, and would disagree either with `MoleculeSGroups::buildTree`, which the
  renderer uses, or with the brackets that `SGroupNesting` places.
- **The direction of an exported bracket is set by the writer.** ChemDraw writes a bracket with the inside of the
  group on its right, and the order a molfile stores need not be that one; the writer turns each bracket by the
  middle of all the brackets of the group, not by the atoms, which would cost a pass over all of them per group
  (`core/indigo-core/molecule/src/cdxml_bracketed_group_writer.cpp#_faceInside`).
- **Two crossing bonds and two brackets are paired, not matched one by one.** The brackets stand at the box of the
  group, not across the bonds, so on a vertical or slanted chain a bond often crosses no bracket and both bonds are
  nearest to the same one; matched one by one, one bracket got both and the other none. The writer takes the pairing
  with the smaller sum of distances (`core/indigo-core/molecule/src/cdxml_bracketed_group_writer.cpp#_crossingBonds`),
  a distance being 0 to a bracket the bond crosses, and keeps the stored order unless the other pairing is shorter by
  `DISTANCE_TOLERANCE`: on a vertical chain the two sums are equal and only rounding, which differs between platforms,
  would choose. When bonds of two atoms do cross one bracket, as in a unit attached by two bonds on one side, there
  is nothing to pair: that bracket gets both and the other none
  (`core/indigo-core/molecule/src/cdxml_bracketed_group_writer.cpp#both_cross_one_bracket`). A bond that passes beside
  the end of the bracket does not cross it, and the two are paired. Two bonds of one atom are paired always
  (`core/indigo-core/molecule/src/cdxml_bracketed_group_writer.cpp#from_one_atom`): the brackets of a one-atom unit
  stand so near the atom that, when both bonds lead to one side, the angle of the chain decides whether they go through
  the bracket or past its end. In ChemDraw's own
  `api/tests/integration/tests/formats/molecules/sgroup/chemdraw-nested-units.cdx` the slanted brackets of such a unit
  are crossed by one bond each; only the vertical pair that replaces them has both bonds on one side, and the export
  still gives each bracket one bond.
- **The saver works on a copy of the molecule**: invariant A20.
- **`CDXCommons.h` defines its tables in the header.** Every translation unit that includes it gets its own copy of
  some fifty maps, about 440 KB of object code on Linux x86-64, built when the library loads. Code that needs only
  the constants includes `base_c/defs.h` and then `molecule/CDXConstants.h`
  (`core/indigo-core/molecule/src/cdxml_sgroup_usage.cpp#CDXConstants.h`).
- **Strings of an object tag have no style runs in binary CDX.** `Name` and a string `Value` of an `objecttag` are
  written as bare bytes (`core/indigo-core/molecule/src/molecule_cdxml_saver.cpp#_writeUnformattedString`); every
  other string of the saver starts with a count of style runs.
- **What ChemDraw 25.5 writes differently** (measured on its file
  `api/tests/integration/tests/formats/molecules/sgroup/chemdraw-nested-units.cdx`): the `BracketUsage` of a
  `bracketedgroup` in two bytes and of a graphic in one, where Indigo writes one byte for both; the object tag of a
  bracket label with the tag type 0 and no `Value`, where Indigo writes the type `String` and the label as `Value`.
  Indigo reads the two-byte usage, and it does not read the tag at all: the label of a repeating unit comes from
  `SRULabel`.
- **The `.cdx` fixtures named like a `.cdxml` one are not written by Indigo**, or its writer would be testing
  itself: they hold the same content encoded property by property, and the test compares them with the reference
  of the CDXML file (`api/tests/integration/tests/formats/cdx_polymer_sgroups.py`). A changed `.cdxml` fixture
  needs its twin encoded again.
