# Electron delocalisation

> **Read when:** a task is about pi systems, moving a charge or a radical between atoms and an attachment group,
> or the lone pairs and empty orbitals of an atom.
> **Skip when:** the work is about aromaticity of whole rings or about valence alone.

## Problem

Delocalisation moves the charge and the radical of a pi system onto the attachment group that holds it and
makes the bonds of the system aromatic; localisation puts them back on atoms and finds single, double and
triple bonds that suit them. Both work on pi systems, so the first step is to find them and to know, for each
atom, whether it can take part.

## Interface

`indigoDelocalize(object)` and `indigoLocalize(object)` (`api/c/indigo/indigo.h#indigoDelocalize`) take a
molecule, a reaction or a submolecule, whose atoms are the selection, and return the number of pi systems
processed, or -1 with the message in `indigoGetLastError`. A reaction is one structure: an error in one of its
molecules changes none of them. A query structure gives `Query structures cannot be delocalized` (or `localized`),
any other object `Only molecules and reactions can be delocalized` (or `localized`).

The wrappers call the same pair and return the same count: `delocalize()` and `localize()` on the structure object
of the C++ wrapper and on `IndigoObject` in Python, Java and .NET; an error raises with the Indigo message. The WASM
module has `delocalize(data, outputFormat, options, selected_atoms)` and `localize(...)`, shaped like `clean2d`: it
returns the whole structure in the output format. The REST service has `POST /v2/indigo/delocalize` and
`/v2/indigo/localize`, taking the request of `/clean` with `selected`; an Indigo error is a 400 with the message.

The selection of the WASM module, `clean2d` included, and of the two endpoints is the `selected` flags of the KET, as
in `calculate`. The list of atoms counts only for a structure without any flag, such as an RXN file, and numbers the
atoms of a reaction across its molecules in the order of `indigoIterateMolecules`. Ketcher sends both, and its list is
not in that order: it numbers atoms as they were drawn and writes the KET fragment by fragment.

Inside the core, `MoleculeDelocalizer::delocalizedSystems`
(`core/indigo-core/molecule/molecule_delocalizer.h#delocalizedSystems`) lists the systems localisation works on
when nothing is selected; the renderer draws them from it.

## Expected behaviour

Atoms of a pi system:

- WHEN an atom has a double, triple or aromatic bond to another atom with an element THEN it is in the core of a
  pi system.
- WHEN an atom outside the core is bonded to a core atom by a bond that shares an electron pair AND it has a
  radical, a lone pair or an empty orbital THEN it joins the pi system. Only direct neighbours of the core join.
- WHEN atoms are joined by dative, hydrogen or zero-order bonds only THEN they are not neighbours here.
- WHEN atoms of the core and their joined neighbours form several connected parts THEN each part is its own pi
  system.
- WHEN an atom has two or more double bonds THEN it interrupts a pi system: it belongs to the system on each of
  its double bonds, no system continues through it, and its other neighbours are not joined through it. An
  allene, a ketene and carbon dioxide are two systems that share the central atom; every double bond of a
  longer cumulene is a system of its two atoms; the vinyl groups of a divinyl sulfone are apart from each
  other and from the two sulfur-oxygen systems.
- WHEN such a shared atom has a charge or a radical THEN one of its systems counts them: the one whose first
  atom other than the shared one comes first on the canvas — the topmost, then the leftmost, and without
  coordinates the lowest index (`core/indigo-core/molecule/base_molecule.h#isAtomBeforeOnCanvas`). For the
  other systems the atom is foreign.
- WHEN an atom is a pseudoatom, an R-site or a template atom THEN it is never part of a pi system.

Electrons of an atom:

- Remaining electrons are the valence electrons of the neutral atom less the charge, the bond orders with the
  implicit hydrogens, the radical electrons and two per donor dative bond; a donor and an acceptor dative bond
  on the same atom cancel out. An aromatic bond counts with its Kekule order, found with the generic aromaticity
  model: the basic one finds none for a ring with an exocyclic double bond, as an aromatic 2-pyridone or caffeine.
- WHEN two or more electrons remain THEN the atom has a lone pair.
- WHEN a main-group atom has a valence orbital (four, one in group 1, two in group 2) not taken by its bonds, lone
  pairs, unpaired electrons and accepted dative bonds THEN it has an empty orbital. A pair the atom donates in a
  dative bond still takes one of its orbitals. A d- or f-block atom never has one.
- WHEN an aromatic atom belongs to a ring with no Kekule structure, such as a cyclopentadienyl whose charge has
  moved to its attachment group, THEN its electrons are not counted, while the other atoms of the molecule are.
  An aromatic atom of a ring that has one, whose hydrogens its degree does not tell (the nitrogen of pyridine, the
  sulfur of thiophene), takes them from that Kekule structure.

Each pi system reports its atoms and the bonds that connect them, its foreign atoms, the attachment group that holds
all of its atoms if one does, the sum of the charges of its atoms and the number of its atoms with a radical, both
without the foreign atoms, whether it has a triple bond, and whether it is already delocalised, that is, it has
bonds and every one of them is aromatic.

Delocalisation of a pi system, over a selection of atoms (an empty selection selects all of them):

- WHEN every atom of a pi system is selected AND one attachment group holds all of them AND that group holds no
  other pi system AND has no radical THEN the group takes the sum of the atom charges, added to the charge it
  already has, and the radical of the system with its type; the atoms lose both, keep their hydrogen counts,
  and every bond of the system becomes aromatic. A neutral system without a radical only gets aromatic bonds;
  a triple bond becomes aromatic too. An aromatic atom whose degree does not tell its hydrogens, as a charged
  carbon of a cyclopentadienide drawn with aromatic bonds, gets those of the Kekule structure of its ring.
- One group holds one pi system: of another system it may hold only an atom the two share. WHEN an allene, a
  ketene or carbon dioxide is held through one of its double bonds THEN that bond becomes aromatic and the
  other stays double. WHEN all three atoms are in the group THEN neither system is delocalised.
- WHEN an atom of the system is foreign to it — shared with a system that counts its charge and radical —
  THEN the atom keeps both, and the group takes neither. WHEN both systems of the atom are delocalised at once
  THEN its charge and radical move once, onto the group of the system that counts them.
- WHEN a pi system fails any of these conditions THEN it is left unchanged, and that is not an error.
- WHEN a pi system that meets them has two or more atoms with a radical THEN the operation fails with
  `Electron localisation is not possible for this structure.` and changes nothing, other pi systems
  included.
- WHEN a selected atom does not exist THEN the operation fails and changes nothing.
- WHEN a system has already been delocalised THEN delocalising it again changes nothing.

The result is the number of pi systems delocalised.

Localisation, over a selection of atoms in the same way:

- WHEN atoms joined by aromatic bonds are all selected AND one attachment group holds all of them AND no other
  such system THEN the charge and the radical of the group go back onto atoms, the group loses both, and the
  bonds between the atoms get single, double or triple orders under which every atom keeps its hydrogen count
  and has a valid valence. Atoms keep a charge or a radical of their own. An aromatic atom whose degree does not
  tell its hydrogens, as the nitrogen of a pyridine drawn with aromatic bonds, keeps those of the Kekule structure
  of its ring.
- WHEN an arrangement leaves every atom at the lowest valence of its element with its charge and radical THEN it
  is taken before any other, whatever the order of the atoms: a thiophene keeps a divalent sulfur, and a chlorine
  in the group stays neutral with one bond rather than take a negative charge with a double bond. Only when no
  such arrangement exists may an atom have a higher valence, as a sulfur that already has three bonds outside the
  system.
- WHEN the group has a negative charge or a radical THEN the most electronegative atom is tried first; a
  positive charge tries the least electronegative atom first. Between equal atoms the topmost one comes first,
  then the leftmost, and without coordinates the lowest index.
- WHEN the group has a positive charge THEN it goes first to atoms that have an octet with it — the remaining
  electrons of the atom and two for each of its bonds make eight — in the same order, and to the others only
  when no such arrangement exists. An iminium takes its charge on nitrogen, an oxocarbenium and an acylium on
  oxygen, an allyl cation on a carbon. A negative charge does not look for an octet.
- WHEN a candidate leaves no valid bond orders THEN the next one is tried, so an allyl anion drawn with its
  central carbon on top takes the charge on a terminal carbon. A propargyl anion keeps its triple bond or
  takes the allenyl form, depending on the atom chosen.
- WHEN the charge is two or more units THEN each unit goes to its own atom, trying the combinations in
  candidate order. WHEN the group has both a charge and a radical THEN the charge is placed first, and the
  radical goes to an atom that takes no charge unit.
- WHEN one of the selected systems cannot be localised — no bond orders fit, the hydrogen count of an atom is
  unknown, or the system has more than one radical — THEN the operation fails with
  `Electron localisation is not possible for this structure.` and changes nothing, the systems that could be
  localised included.
- WHEN the group has a radical and an atom of the system has one of its own, or two atoms have one, THEN the
  system has more than one radical. A singlet or a triplet on one atom or on the group is one radical. The
  radical of an atom that keeps a double bond outside the system is not counted: the other pi system of that
  atom counts it.
- WHEN there is no such system THEN the molecule is returned unchanged. A neutral aromatic ring in a group
  gets a Kekule structure.

The result is the number of pi systems localised.

A delocalised system elsewhere in Indigo:

- WHEN a delocalised system that has no Kekule structure without the charge or the radical of its group is
  dearomatised, saved as Kekule SMILES or given to InChI THEN it is treated as any aromatic system with none:
  `dearomatize` returns 0 and changes neither its bonds nor its group, the SMILES stays aromatic, and InChI fails
  with the message of the InChI library. Localising it first is what gives it a Kekule structure. A neutral system,
  as a delocalised benzene or butadiene, has one, and all three work.
- WHEN the structure check adds up the charge or looks for radicals THEN it counts the group of a delocalised
  system ([haptic-bonds.md](./haptic-bonds.md)).
- WHEN a delocalised system is saved THEN its atoms carry their hydrogen counts where their degree does not tell
  them ([valence-and-implicit-hydrogens.md](./valence-and-implicit-hydrogens.md)), so the system reads back with
  the same hydrogens from KET, MOL V2000 and V3000, CDX, CDXML and SMILES. KET, CDX and CDXML keep the group
  with its charge and radical, MOL V3000 keeps it only on a haptic bond, and V2000, SMILES, InChI and CML lose
  it.
- WHEN a delocalised system is a part of a ring, as in a cyclohexenyl or a cyclooctadiene, THEN SMILES writes `:`
  for its bonds: without a symbol a reader takes a bond as aromatic only in a ring whose atoms are all aromatic
  (`core/indigo-core/molecule/src/smiles_saver.cpp#SmilesSaver::_findBondsOutsideAromaticRings`).
- WHEN a delocalised system is a chain that bends one way at every atom, each bond angle under 165° THEN it is
  drawn with an arc: the second line of a double bond along the whole chain on its concave side, ending where a
  double bond's would, its corners rounded from the middle of one bond to the middle of the next, and its bonds
  as single lines (`core/render2d/src/render_internal_render.cpp#MoleculeRenderInternal::_delocalisedArc`). A
  chain that bends both ways or hardly bends keeps the second lines of its aromatic bonds, and a whole ring keeps
  its circle.
- WHEN one ring lies on the concave side of every bond of such a chain, and none of them is further from the
  centre of the ring than 1.3 times its nearest bond, THEN the chain gets instead the part of the circle the whole
  aromatic ring would get, over its own bonds
  (`core/render2d/src/render_internal_render.cpp#MoleculeRenderInternal::_drawRingBondArc`). The circle is drawn
  inside the nearest bond, so in a ring in perspective or a bridged one it would shrink away from the others: there,
  and when the chain is only partly in a ring, it is drawn as a chain
  (`core/render2d/src/render_internal.cpp#MoleculeRenderInternal::_ringWithCircleAlong`).
- The arc of a chain is highlighted when every bond of the chain is, the circle of a ring part bond by bond as a
  ring's, and the charge and the radical of the group stay clear of both.

## Guarantees

- Atoms and bonds of a system are in ascending index order, and systems are ordered by their atoms: by the
  lowest atom, then by the next one.
- The answer is a snapshot of the molecule: any edit invalidates it.
- Delocalisation and localisation keep the total charge of atoms and groups and the number of radical
  electrons. Localising a system that kept its charge on its group gives back a valid structure with the same
  hydrogen counts; a system whose charges cancelled may not localise (see Limitations).

## Limitations

- The empty-orbital rule is provisional: the requirement it implements is still being worded. The methyl
  carbons of a pentamethylcyclopentadienyl have none and stay outside its pi system.
- A neighbour with a lone pair joins whether or not it belongs to the attachment group, so a chlorine or a
  methoxy group on a cyclopentadienyl takes the system beyond its group.
- A singlet carbene is counted with no empty orbital; it still joins through its radical.
- A d- or f-block atom bonded to the core can join through its lone pairs.
- A pi system with an atom whose hydrogen count cannot be worked out (an invalid valence, or an aromatic atom of
  a ring with no Kekule structure whose count is not stored) is not delocalised, and fails a localisation.
- A shared atom is told by its two double bonds. Once one of its systems is delocalised, the atom has an aromatic
  bond and a double bond, so the other system joins the delocalised one and reaches beyond its group: two calls,
  one per system, leave the second system unchanged, where one call delocalises both. A cumulene delocalised in
  full is one system that no group holds, so delocalising it again counts nothing.
- A system whose charges cancelled when it was delocalised has no charge on its group, and fails a localisation
  when no neutral arrangement exists: a nitromethane with its nitrogen and both oxygens in one group.
- Localisation gives up, with the same error, after a million steps for one system — a placement of the charge
  or a bond its search tries. A large charge spread over many atoms reaches it, as thirteen units on a ring of 28
  carbons with no arrangement, where the number of placements to try grows exponentially with the ring.
- The octet of a positively charged atom is counted from its remaining electrons and two for each bond; the
  count is provisional. Only the atoms that take the charge are required to have one.
- An aromatic bond has no cis-trans configuration, so a double bond of the system loses its own when it is
  delocalised, and localisation does not put it back: the SMILES of a localised 1-methylallyl anion has none, even
  when the atoms have coordinates. A KET or a molfile with coordinates is read back with the configuration they show;
  before saving a SMILES, `standardize()` with `standardize-stereo-from-coordinates` restores it from them.
- Electronegativity is the Pauling scale; an element without a value comes last.
- A molecule with a delocalised system that has no Kekule structure without the charge or the radical of its group
  has no dative-bond model: the model needs a Kekule structure for the whole molecule
  (`core/indigo-core/molecule/src/dative_model_calc.cpp#A group that could not be dearomatized`),
  so the dative bonds of every atom are left to the ordinary valence calculation, and a dative valence error
  elsewhere in the molecule is not reported.
