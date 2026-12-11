# Electron delocalisation

> **Read when:** a task is about pi systems, moving a charge or a radical between atoms and an attachment group,
> or the lone pairs and empty orbitals of an atom.
> **Skip when:** the work is about aromaticity of whole rings or about valence alone.

<!-- STUB: covers how pi systems are found. Delocalisation onto an attachment group, localisation back onto the
     atoms, the API and the picture are not implemented yet. -->

## Problem

Delocalisation moves the charge and the radical of a pi system onto the attachment group that holds it and
makes the bonds of the system aromatic; localisation puts them back on atoms and finds single, double and
triple bonds that suit them. Both work on pi systems, so the first step is to find them and to know, for each
atom, whether it can take part.

## Interface

None outside the core yet: the pi systems are found for the operations above, which are not public.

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

## Guarantees

- Atoms and bonds of a system are in ascending index order, and systems are ordered by their atoms: by the
  lowest atom, then by the next one.
- The answer is a snapshot of the molecule: any edit invalidates it.

## Limitations

- The empty-orbital rule is provisional: the requirement it implements is still being worded. The methyl
  carbons of a pentamethylcyclopentadienyl have none and stay outside its pi system.
- A neighbour with a lone pair joins whether or not it belongs to the attachment group, so a chlorine or a
  methoxy group on a cyclopentadienyl takes the system beyond its group.
- A singlet carbene is counted with no empty orbital; it still joins through its radical.
- A d- or f-block atom bonded to the core can join through its lone pairs.
