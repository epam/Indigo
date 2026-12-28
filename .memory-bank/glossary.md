# Glossary

> **Read when:** a term in a ticket, a test name, or a class name is opaque.
> **Skip when:** you are not blocked on vocabulary — this file is a lookup table, not a briefing.

| Term | Meaning | Where it shows up |
| --- | --- | --- |
| AAM | Atom-to-atom mapping between reactants and products | `reaction/`, `indigoAutomap` |
| Aromatize / Dearomatize | Convert between aromatic bond typing and alternating single/double bonds | `molecule/molecule_arom*.h` |
| Bingo | The chemistry cartridge: molecular indexing and search inside a database | `bingo/` |
| Bracketed S-group | In the layout (`SGroupNesting::isBracketed`): an SRU, COP, COM, MIX, FOR, GEN, MON, MER, CRO, MOD, GRA or ANY group, which gets a pair of brackets around its atoms. The renderer places the layout's pair on its copy for any of the twelve that lacks one; the first five are written to CDX and CDXML as `bracketedgroup`; a generic group has a drawer of its own, the other eleven are drawn by subclasses of `BracketedGroupRenderer` | `layout/sgroup_nesting.cpp`, render2d |
| BILN | Line notation for biopolymers | `molecule/idt_alias.h`, KET aliases |
| CIP | Cahn–Ingold–Prelog stereo descriptors (R/S, E/Z) | `molecule/molecule_cip_calculator.h` |
| Crossing bond | A bond with one atom inside an S-group and the other outside; a bracket may cross it | `molecule/molecule_sgroups.h` (`xbonds`), S-group loaders |
| CMF | Indigo's compact binary molecule format, used as the stored form in Bingo | `molecule/cmf_*.h` |
| CTfile | The BIOVIA family of formats: MOL, SDF, RXN, RDF | loaders/savers, `documentation/` |
| Deconvolution | Splitting a set of structures into a scaffold plus R-group substituents | `indigo-deco`, R-group code |
| Extended SMILES (CXSMILES) | A SMILES string followed by ChemAxon's block between two bars, which holds what SMILES cannot say: S-groups, radicals, stereo groups, R-groups | `molecule/src/smiles_saver.cpp`, `molecule/src/smiles_loader_parsers.cpp` |
| Fingerprint | Bit vector summarising substructures, used as a search pre-filter | `molecule/molecule_fingerprint.h` |
| HELM | Notation for macromolecules (peptides, nucleotides) | KET / monomer code |
| InChI | IUPAC canonical identifier, produced by the bundled third-party library | `molecule/inchi_*.h` |
| KET | Ketcher's JSON document format; the interchange format between Indigo and Ketcher | `molecule/ket_*.h` |
| Markush structure | A generic structure with R-group substitution sites | R-group code |
| Monomer | A macromolecule building block (amino acid, nucleotide, CHEM) | KET / monomer library |
| Query molecule | A structure whose atoms/bonds carry predicates instead of concrete values | `QueryMolecule` |
| RGroup / SGroup | Substitution site set / labelled atom set (superatom, SRU, data group) | `BaseMolecule` |
| SMARTS | Substructure query language | `molecule/smiles_loader.h` (query mode) |
| SMILES | Line notation for structures; "canonical SMILES" is the identity form | `molecule/*smiles*` |
| Stacked hydrogens | Implicit hydrogens drawn above or below the atom symbol, `H` on a line of its own with the count to its right, instead of beside the symbol | `molecule/implicit_hydrogen_side.h` (`Side::TOP`, `Side::BOTTOM`), render2d |
| Standardize | Apply a configured set of normalisations to a structure | `molecule/molecule_standardize.h` |
| Superatom | An S-group rendered as an abbreviation (e.g. `Ph`, `Boc`) | S-group code, render2d |
| Tautomer search | Search treating tautomeric forms as equivalent | Bingo search modes |
| Terminal atom, internal atom | For the side of implicit hydrogens: an atom with exactly one bond, and an atom with two or more. An atom without bonds is neither | `molecule/implicit_hydrogen_side.h` |
| Valence model | The rule set mapping element + charge + bonds to allowed valence and implicit H | valence code, loader options |
