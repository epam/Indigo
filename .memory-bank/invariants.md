# Invariants

> **Read when:** before changing C++ core data structures, the C API surface, or anything in `bingo/`.
> **Skip when:** the change is confined to docs, CI YAML, or a single Python/Java wrapper method.

Rules that must stay true. Each one is here because breaking it fails **silently** — no compiler
error, and often no failing test on the machine where the change was made.

---

## API & FFI

**A1 — No C++ exception may cross the C boundary.**
Every exported function in `api/c/` is wrapped in `INDIGO_BEGIN` / `INDIGO_END`
(`api/c/indigo/src/indigo_internal.h#define INDIGO_BEGIN`), returns `-1` on failure, and leaves
the message retrievable through `indigoGetLastError`. An unwrapped export terminates the host process instead of
returning an error to Python/Java/.NET.

**A2 — Exception message text is part of the public contract.**
Integration tests (`api/tests/integration/`) assert on error strings, and the wrappers surface them
verbatim to users. Rewording an existing `throw Error(...)` is an API change: it needs the same
scrutiny as a signature change, and the reference outputs must be regenerated deliberately, never
"to make the suite green".

**A3 — Loading a structure is not the same as validating it.**
The loaders accept structures the checkers reject, on purpose. Do not "fix" a checker complaint by
tightening a loader, and do not assume that a structure which loaded is chemically valid.

## Molecule model

**A4 — New per-atom or per-bond data must be wired into the whole lifecycle.**
The touch points are `clear()`, `_mergeWithSubmolecule_Sub()`, the `SKIP_*` copy flags
(`core/indigo-core/molecule/base_molecule.h#SKIP_CIS_TRANS`), `removeAtoms()` / `removeBonds()`
(`core/indigo-core/molecule/base_molecule.h#void removeAtoms(`), and both load and save paths.
Missing any one of them produces data that is correct on a freshly parsed molecule and wrong after
a copy, a merge, or an edit.

**A5 — A side table keyed by atom or bond index must be cleared in `removeAtoms` / `removeBonds`.**
The index pools reuse freed indices. A side table that is not cleared silently re-attaches its stale
entry to whatever object takes the recycled index next. This class of bug never crashes; it produces
a wrong molecule several operations later.

**A6 — New molecular functionality goes into a companion class, not into `BaseMolecule`.**
Follow the existing `MoleculeCisTrans` / `MoleculeStereocenters` shape. `BaseMolecule` is already a
god object; every field added to it is added to every molecule ever allocated.

**A7 — A collective endpoint is dropped whole or not at all.**
When atoms are removed, `AttachmentGroup::remapAtoms` returns `false` if any member is gone, and the
caller must then drop the entire group — never a truncated one
(`core/indigo-core/molecule/molecule_attachment_groups.h#remapAtoms`). Half a ligand is a different
chemical claim, not a smaller one, and a haptic bond pointing at a partial group is wrong in a way
nothing downstream can detect. The group's anchor atom is deliberately outside this rule: it is
remapped separately and simply becomes `-1`.

**A7a — A component number belongs to the decomposition that produced it.**
A molecule has three. `Graph::countComponents()` follows edges only;
`BaseMolecule::moleculeComponents()` also follows haptic bonds
(`core/indigo-core/molecule/base_molecule.h#moleculeComponents`);
`Graph::countComponents(external_neighbors)` follows whatever sets it is given. Graph algorithms use
the first; the public component API, `fragmentedSdf`, `standardize` and the salt helpers the second;
the KET saver and the reaction loaders the third. A number taken from one and used with another
picks the wrong atoms — on a haptic structure always, on an ordinary molecule never, so tests on
ordinary molecules miss it. See
[adr/public-components-follow-haptic-bonds.md](adr/public-components-follow-haptic-bonds.md).

**A7b — A change of connectivity has to reach `BaseMolecule::changed()`.**
`moleculeComponents()` is computed once and kept until `changed()` drops it
(`core/indigo-core/molecule/src/base_molecule.cpp#BaseMolecule::changed`), and a reference to it is
good for as long. `Graph` calls `changed()` from `addVertex`, `addEdge`, `removeEdge`,
`removeAllEdges`, `removeVertex` and `clear`. Whatever changes connectivity another way calls it
itself: the haptic edits through `_hapticConnectivityChanged()`, and `flipBondWithDirection`, which
rewires an edge in place. Two paths report nothing of their own and lean on a vertex added earlier in
the same call: `Graph::_cloneGraph_KeepIndices`, which installs the edges directly, and
`_mergeWithSubmolecule_Sub`, which copies the haptic bonds after the atoms. A path that skips the
call leaves the previous answer standing, and nothing fails.

**A15 — An S-group's parent is resolved by one rule, and the slot of a removed group is nobody's parent.**
A group names its parent three ways: `parent_idx`, a pool position (the molfile readers resolve it, the KET reader
sets it); `parent_group` holding the parent's `index` (V2000, V3000, the C API); `parent_group` holding a one-based
pool position when no group is numbered (the CML reader).
`core/indigo-core/molecule/src/molecule_sgroups.cpp#MoleculeSGroups::resolveParents` applies them in that order, and
the savers (`getOrderedSGroups`), the copy of S-groups (`mergeSGroupsWithSubmolecule`), the tree the renderer
draws (`buildTree`) and the nesting of brackets (`SGroupNesting`) take the parent from it.
A second resolver disagrees with it on some input, and nothing fails: a copy of nested groups into a molecule that
already had S-groups kept the source's pool positions, a group became its own parent, and the next copy recursed
until the stack overflowed. The pool hands a freed slot to the next group of its class, so
`core/indigo-core/molecule/src/molecule_sgroups.cpp#void MoleculeSGroups::remove(int idx)` clears both links of the
groups whose resolved parent is the removed one — the rule A5 states for atoms; a link by position left behind
would name the next group in that slot. Wherever a parent changes, a link by number changes with it: a copy names
the copy of its parent, a group moved to its grandparent names the grandparent, both through
`core/indigo-core/molecule/src/molecule_sgroups.cpp#MoleculeSGroups::setParent`, so a reader of the number
alone — the C API, a format that stores numbers — sees the same parent. A copy whose parent is left behind gets no
parent at all, `parent_idx` and `parent_group` both, and a group with atoms of its own is copied with its atoms,
never with its parent. An `index` of 0 numbers no group: a group without one is never found by its `index`. See
[adr/sgroup-parent-links.md](adr/sgroup-parent-links.md).

**A8 — Bond orders and query flags are named constants, tests included.**
`BOND_SINGLE`, `BOND_ZERO`, `_BOND_COORDINATION` and friends — never the underlying integers.

**A20 — A field of an S-group reaches a copy of the molecule only if the merge copies it.**
`clone()`, adding a molecule to a reaction and `merge` build the S-groups of the copy field by field
(`core/indigo-core/molecule/src/base_molecule.cpp#mergeSGroupsWithSubmolecule`,
`core/indigo-core/molecule/src/base_molecule_templates.cpp#_mergeSGroupWithSubmolecule`). A field left out is lost
without an error, and a file saved from the molecule it was loaded into still shows it, so no loader or saver test
fails: only a path that works on a copy does. The bracket style (`brk_style`) was lost that way until 1.51: in
`clone()`, in a reaction the molecule was added to, and in the CDXML export, which saves a copy
(`core/indigo-core/molecule/src/molecule_cdxml_saver.cpp#mol->clone(bmol)`); no test saved a bracket style through
any of them.

## Formats

**A11 — A V2000 S-group property line is read whole before it is parsed.**
`M  SDT`, `SDD`, `SED`/`SCD`, `SMT` and `SCL` take their line with
`core/indigo-core/molecule/src/molfile_loader_v2000.cpp#_readSGroupLine`, which also reads the S-group
index from that buffer and rejects one beyond the S-groups declared by `M  STY`, then parse the rest.
A fixed `skip` or `readIntFix` on the whole-file scanner, the index included, runs into the next
record when a line ends early: the next line is silently consumed and the next S-group loses its atoms
or its data, while files Indigo writes itself never trigger it (#3959). `M  SCN` and `M  SNC`, which list
several S-groups with a value each, take their line with
`core/indigo-core/molecule/src/molfile_loader_v2000.cpp#_readSGroupEntryLine`, which checks every index the
same way (#3953). `SBV`, `SDS`, `SPA` and `SAP` still parse positionally — a new handler, or a change to one
of these, should read the line first.

## S-group brackets

**A12 — The two brackets of a bracketed S-group are written in one order and direction: the opening one first,
running bottom to top, the closing one second, running top to bottom.**
Since Indigo 1.51 nothing in Indigo reads that order: the renderer and the CDXML export take the closing bracket by
position, the rightmost one, and the renderer turns the hooks of every bracket towards the atoms of the group
(`core/indigo-core/molecule/src/sgroup_brackets.cpp#SGroupBrackets::closing`), so a pair written the other way round
draws the same and gets its label on the same bracket in CDXML. The order is the convention of the pairs Indigo
places, for the readers of its files; the one place that places a pair is
`core/indigo-core/layout/src/sgroup_layout.cpp#setBrackets`. Brackets read from a file stay as they are there, from
MOL as from the single bracket graphics of CDX and CDXML
(`core/indigo-core/molecule/src/cdxml_bracketed_group_reader.cpp#_addBrackets`), and every saver writes them in the
stored order: a file that had its closing bracket first keeps it first. The CDXML writer also turns each bracket on
its own so that the inside of the group lies on its right, as ChemDraw writes them
(`core/indigo-core/molecule/src/cdxml_bracketed_group_writer.cpp#_faceInside`).

**A13 — Whatever moves the atoms of a molecule moves its S-group brackets and data values with them.**
Brackets and the stored position of a data value are coordinates on the group; nothing ties them to the atoms.
A rigid move or a scale goes through `BaseMolecule::offsetCoordinates`, `BaseMolecule::scale` or
`Metalayout::adjustMol`, which carry both along (`core/indigo-core/molecule/molecule_sgroups.h#transformPositions`):
an absolute value as a point, a relative one as an offset that scales but does not shift. A layout that moves
atoms one by one constructs `SGroupLayout` before the move and calls `update()` after it
(`core/indigo-core/layout/sgroup_layout.h#void update()`): it places the brackets of the groups whose atoms moved
anew and moves each value the way its atoms moved. The reaction and pathway layouts do both, since their scale changes
the margins; `update()` leaves a value that a whole-molecule move has already carried, because the fit of a single
atom has no scale to give it. A mover that does neither leaves brackets and values where the atoms were, and only a
drawing shows it. Known gaps: `update()` places only the bracketed types (SRU, COP,
COM, MIX, FOR), so `layout()` and `clean2d()` leave the brackets of a generic group or a superatom where its atoms
were; and `indigoAlignAtoms`, the centering of the standardizer and the unfolding of hydrogens move atoms without
either call.

**A14 — A zero-length bracket is a placeholder, not a bracket.**
The KET loader writes a `(0,0)-(0,0)` pair for every group, because the format carries no bracket coordinates,
and the CXSMILES loader leaves such pairs too, as the CDXML loader does for a group without bracket graphics.
`SGroup::hasBrackets()` is the test for a group
(`core/indigo-core/molecule/molecule_sgroups.h#hasBrackets`): one zero-length bracket means the group has none,
and the layout replaces them. The MOL savers skip each zero-length bracket and keep the real ones next to it
(`core/indigo-core/molecule/src/molfile_saver.cpp#isZeroLengthBracket`); `transformPositions` moves the real
brackets of a group and leaves its placeholders; the renderer draws the real brackets of a generic or multiple
group when it has at least two and a pair of its own otherwise
(`core/render2d/src/render_sgroups.cpp#_storedOrPairAroundAtoms`), and gives a bracketed group without brackets
a pair by the layout's rules on its own copy of the molecule before drawing
(`core/render2d/src/render_internal.cpp#_placeMissingBrackets`). Code that tests `brackets.size() > 0` instead
takes a bracket at the origin for a real one: the CML saver writes placeholders out that way.

## S-group data fields

**A16 — A text of a data S-group is read through `textOf` or `hasText`, never through `ptr()` of its `Array`.**
`Array<char>::clear()` keeps the buffer, so `ptr()` of a cleared text still shows the old characters at size 0, and
`ptr()` of a text never filled is null (`core/indigo-core/molecule/molecule_sgroups.h#textOf`). A writer that reads
`ptr()` prints stale text into the file or hands null to a C string function; nothing fails where the file was
written.

**A17 — The molfile writer refuses what the molfile reader rejects, through the same predicates.**
`DataSGroup::isValid*` and `lineNotANumber` are the one home of each rule of a data field. The reader applies them at
`M  SDT`, `M  SDD`, `M  SED` and the V3000 keys (`core/indigo-core/molecule/molfile_loader.h#_checkDataField`); the
writer applies them before V2000 and V3000 alike (`core/indigo-core/molecule/src/molfile_saver.cpp#_checkDataSGroup`).
A check added on one side only yields a file Indigo itself cannot load back, found when someone reloads it. KET,
CXSMILES and the API keep the value; the molfile boundary is the only gate.

**A18 — The keys of a V3000 S-group line come in any order; a check that needs two of them runs once the line is
read.**
`FIELDINFO`, which carries the field type, may follow `FIELDDATA`, which carries the value: the NUMERIC check runs
at the end of `core/indigo-core/molecule/src/molfile_loader_v3000.cpp#_readSGroup3000`, not at the key. A check at
the key sees the type unset and passes.

## Atom labels

**A19 — The side of an atom's implicit hydrogens is decided by one class.**
`core/indigo-core/molecule/implicit_hydrogen_side.h#ImplicitHydrogenSide` is asked by the drawing
(`core/render2d/src/render_internal_render.cpp#ImplicitHydrogenSide(bm, aid)`) and by the estimate of a label
box that places S-group brackets
(`core/indigo-core/molecule/src/base_molecule_properties.cpp#ImplicitHydrogenSide(*this, atom_idx)`). A
second rule in either place puts brackets around hydrogens that are drawn elsewhere, and only a picture shows it:
that was the state before Indigo 1.51. What follows from the side is still written twice: where a charge starts
next to hydrogens above the symbol is in `core/render2d/src/render_internal_render.cpp#rightMargin` and again in
the estimate, and nothing compares the two. The rule is the text of its ticket with four stated departures,
pinned by the tables of
`core/indigo-core/tests/tests/implicit_hydrogen_side.cpp#IndigoCoreImplicitHydrogenSideTest`. The PNG comparison
of `rendering/` does not see a label turn from `CH3` to `H3C`: when the rule changed, 13 pictures changed and
every PNG test stayed green on the old references. See
[adr/implicit-hydrogen-side-one-rule-in-the-core.md](adr/implicit-hydrogen-side-one-rule-in-the-core.md).

## Language & platform

**A19 — Expanded monomer transforms belong to occurrences, not shared templates.**
Use `indigoExpandMonomers` to expand monomers via the KET document expansion path.
`core/indigo-core/molecule/src/mm_expand.cpp#indigoExpand` prefers rightward R2-to-R1 and downward
R3-to-R1 connections, measured between displayed attachment atoms. Resolve KET references instead
of parsing numeric suffixes. Fit reflection before rotation, as in `BaseMolecule::applyTransformation`;
an identity transform does not center the source template. Fixed occurrences are not rewritten, cyclic
placement can take precedence over individual directions, and the cached molecule must be invalidated
after writing the occurrence layout.
Non-ring backbone orientations also favor R1 and its leaving group on the left, R2 and its
leaving group on the right, and R3 below the backbone, even when those ports are unoccupied.
An R2–R1 connection uses the same rightward template frame at both ends: align the R1-to-R2
attachment axis (or the leaving-group axis for shared anchors), then place the downstream
occurrence from the two transformed attachment atoms. Port occupancy must not change the frame.
For fully movable R2–R1 backbone rings, walk from R2 to the next R1 clockwise. Fit a common circle
to the attachment atoms using rigid template spans and preferred connection lengths as chords;
mixed-port or fixed rings retain the general layout path.
For single-monomer R3–R1 branches on a movable backbone ring, try alternating radial sides in ring
order. Only accept an inward placement if its visible atoms fit inside and clear the backbone,
connections, and earlier branches. A parent can reflect across its R1–R2 chord without moving
either backbone attachment. Try the opposite side and, if needed, retry with more ring spacing.
Hydrogen links between terminal R1 branches of two movable acyclic strands do not enter the
covalent graph used for ring detection. Turn the lower strand as a rigid unit to face the upper
strand, align the paired R1 atoms, and pack the strands together without changing covalent geometry.
Choose the upper strand from the paired branches' input positions, not their positions after the
covalent walk, which depend on its seed vertices. Break ties by document order.
For branches attached through R1 to another monomer's R3, prefer R1 at the top of the branch.
`core/indigo-core/molecule/src/base_molecule_properties.cpp#BaseMolecule::getAtomBoundingBox` measures
the displayed geometry of a resolved expanded monomer, not the bounds of its collapsed alias.
`core/indigo-core/molecule/src/base_molecule.cpp#BaseMolecule::clone` returns the source-to-copy mapping through its third argument, not its second;
interchanging them fails on sparse vertex indices. `core/indigo-core/molecule/src/ket_document.cpp#KetDocument::updateLayout` writes cached layout
coordinates back to KET objects. Both KET savers fold legacy shifts into `position`, preserving `rotate` and `flip`.

**A9 — C++17, no C++20.**
`cmake/setup.cmake#CMAKE_CXX_STANDARD 17` sets the standard, and the Emscripten and
oldest-supported-GCC build legs reject C++20 constructs. The code must compile under GCC, Clang and MSVC.

**A10 — Layout calls the elementary functions on double, and that is what keeps it portable.**
The layout chooses between equal alternatives with float comparisons, so the last bit of a
coordinate decides the drawing. For a float argument MSVC calls `cosf`, `sinf`, `atan2f`, `hypotf`
and GCC the double functions; with float calls Windows and Linux disagreed on 11 % of a corpus of
18 237 molecules. Every such call in the layout, in `Vec2f` and in the turn `Transform3f::bestFit` builds for a line
(`core/indigo-core/common/math/transform3f.cpp#rotationVecVec`) goes through one of the macros
`HYPOT`, `COS`, `SIN`, `TAN`, `ACOS`, `ASIN`, `ATAN2` of `common/math/algebra.h`, which evaluate in
double and round once, and the two platforms now agree bit for bit on all of them. Write the
promotion out by hand and the rule has no single home; write the call on a float and the divergence
comes back. What catches it are the layout reference tests in `api/tests/integration/tests/layout/`,
which run on the Windows and Linux legs of CI: a different last bit changes a drawing, while no
tolerance of a unit test can see it. `tests/tests/layout_math.cpp` checks the macros and the rotations
and tilt angles of `Vec2f` against mathematical constants with a tolerance, not against a second copy
of their formulas compiled into the test. The square root is left alone: IEEE 754 rounds it
exactly. Widening the layout energy to double does not help and was measured not to. The guarantee covers x86-64 only: a compiler that fuses `a * b + c`
into one FMA instruction — the default on ARM, including macOS — still produces other bits, so a
macOS reference may still be needed.

**A21 — A `std::string` the core returns to `indigo-renderer` must not be empty on Linux.**
`libindigo-renderer` links its own copy of the core, and the Python wrapper loads both libraries with `RTLD_GLOBAL`,
so the renderer may call the core of `libindigo.so`. The Linux libraries are built in the CentOS devtoolset image with
the old copy-on-write `std::string`: an empty string points at a static representation in the library that made it,
and when the other library destroys it, that static memory is freed and the process aborts with
`free(): invalid size`. A non-empty string lives on the heap and crosses safely, and so does a `const char*`
(`DataSGroup::textOf`). The Mac build shows nothing; the rendering tests on Linux abort. Hence
`core/render2d/render_sgroups.h#BracketedGroupRenderer`.

## Bingo

**B1 — Adding an Oracle config tunable takes two edits, not one.**
Insert the row into `bingo/oracle/sql/bingo/bingo_config.sql` **and** add a `configGetIntDef` line in
`BingoOracleContext::_loadConfigParameters` (`bingo/oracle/src/oracle/bingo_oracle_context.cpp#configGetIntDef`).
Postgres iterates the table; the Oracle loader is hand-coded, so a row on its own is ignored without
any error.

**B2 — `mango_*` (molecule) and `ringo_*` (reaction) are parallel code paths.**
A bug or a fix in `bingo/oracle/src/oracle/` almost always applies to both. Check the twin before
declaring a fix complete — see [modules/bingo-oracle.md](./modules/bingo-oracle.md).

**B3 — Bingo test adapters return exceptions, they do not raise them.**
Methods in `bingo/tests/dbc/*.py` return the `Exception` object so that the same test body can assert
parity across engines with radically different error reporting. Raising instead of returning breaks
every cross-DB comparison — see [testing.md](./testing.md).

**B4 — Run `pytest` from `bingo/tests/`, not from the repository root.**
`base.SQLAdapter` resolves `db_config.ini` relative to the working directory.

**B5 — A core header the Postgres cartridge reaches must not include `<functional>`.**
The cartridge includes `postgres.h` before the Indigo headers, and on Windows `postgres.h` defines `bind` as a
function-like macro, which breaks the declaration of `std::bind` in MSVC's `<functional>`
(`bingo/postgres/src/pg_common/bingo_pg_fix_pre.h#Thus <functional> must not be included here`). Only the Windows
build of the cartridge fails, in CI; macOS and Linux compile it. `base_molecule.h` and everything it includes are on
that path, so a callback stored in such a header is a template parameter, not a `std::function`
(`core/indigo-core/molecule/molecule_sgroups.h#transformPositions`).
