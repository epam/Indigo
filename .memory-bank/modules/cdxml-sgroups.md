> **Read when:** you touch `core/indigo-core/molecule/cdxml_bracketed_group_*` or `cdxml_sgroup_usage.*`, or the way
> the CDXML loaders and the saver handle `bracketedgroup`, bracket graphics and crossing bonds.
> **Skip when:** you only need the promised behaviour: that is
> [../features/cdx-sgroups.md](../features/cdx-sgroups.md).

<!-- STUB: covers the three classes for the five bracketed types and the traps around them. The older path of the
loader for multiple groups, generic groups and superatoms is named here, not described. -->

# Bracketed groups of CDX and CDXML

Verified on 2026-11-27 at `66361479e`. Since Indigo 1.51.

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
  S-group and returns its index, or nothing for a group that names no atom of the molecule.
- `CdxmlBracketedGroupWriter` (`core/indigo-core/molecule/cdxml_bracketed_group_writer.h`): `write(page)` adds the
  bracket graphics and the groups of one molecule.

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
| `MoleculeCdxmlLoader::_parseCollections` | a group of the page that names an atom of an R-group fragment and none of the molecule itself goes to the loader of that fragment (`core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#_rgroupFragmentLoaderWithAtomOf`) |
| `ReactionCdxmlLoader::loadReaction` | each group once, to the reactant, product or intermediate (an agent takes no group) that has an atom it names or, failing that, the inner atom of one of its crossing bonds or an atom a group nested in it names (`core/indigo-core/reaction/src/reaction_cdxml_loader.cpp#_objectIdsOf`) |
| `MoleculeCdxmlSaver::saveMoleculeFragment` | the saver's copy of the molecule, after `SGroupLayout(*mol).update()` has given brackets to the groups without them |

The reader calls `SGroupLayout::setBrackets` for a pair graphic; the writer takes the closing bracket from
`SGroupBrackets` and the label text from `SGroupBracketLabel`, both shared with the renderer
([render-sgroups.md](./render-sgroups.md)).

## Constraints & traps

- **Ids belong to one molecule, bracket graphics to the file.** The reader resolves `BracketedObjectIDs`, `BondID`
  and `GraphicID` through maps the loader filled while it read one molecule. A reaction is read molecule by
  molecule with one loader, so the id maps are kept per molecule (`CdxmlMoleculeIds`) and handed back with
  `loadBracket`, while the bracket graphics are parsed once for the page and are not cleared between molecules
  (`core/indigo-core/molecule/molecule_cdxml_loader.h#_bracket_graphics`).
- **A multiple group replaces its end bond.** Multiplying the group removes that bond and adds new ones; the CDX id
  of the removed bond is forgotten (`core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#_forgetEdge`) so that
  a later group cannot take a reused edge index for it. A crossing bond that names it is dropped: the known gap of
  a repeating unit next to a multiple group.
- **Two coordinate frames in one file.** The loader of the page subtracts the `BoundingBox` of the document from
  every point it parses; the loader of an R-group fragment never sees that attribute. A bracket graphic parsed by
  one must not be given to the other: the loader of a fragment parses the bracket graphics of the page itself
  (`core/indigo-core/molecule/src/molecule_cdxml_loader.cpp#_page_being_parsed`).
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
  the round trip of a file that has none.
- **The saver works on a copy of the molecule**: invariant A20.
- **`CDXCommons.h` defines its tables in the header.** Every translation unit that includes it gets its own copy of
  some fifty maps, about 440 KB of object code on Linux x86-64, built when the library loads. Code that needs only
  the constants includes `base_c/defs.h` and then `molecule/CDXConstants.h`
  (`core/indigo-core/molecule/src/cdxml_sgroup_usage.cpp#CDXConstants.h`).
- **Strings of an object tag have no style runs in binary CDX.** `Name` and a string `Value` of an `objecttag` are
  written as bare bytes (`core/indigo-core/molecule/src/molecule_cdxml_saver.cpp#_writeUnformattedString`); every
  other string of the saver starts with a count of style runs.
- **What ChemDraw 25.5 writes differently** (measured on the file of #3445): the `BracketUsage` of a
  `bracketedgroup` in two bytes and of a graphic in one, where Indigo writes one byte for both; the object tag of a
  bracket label with the tag type 0 and no `Value`, where Indigo writes the type `String` and the label as `Value`.
  Indigo reads the two-byte usage, and it does not read the tag at all: the label of a repeating unit comes from
  `SRULabel`.
- **The `.cdx` fixtures named like a `.cdxml` one are not written by Indigo**, or its writer would be testing
  itself: they hold the same content encoded property by property, and the test compares them with the reference
  of the CDXML file (`api/tests/integration/tests/formats/cdx_polymer_sgroups.py`). A changed `.cdxml` fixture
  needs its twin encoded again.
