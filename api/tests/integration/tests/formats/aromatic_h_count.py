"""
Hydrogen counts of aromatic carbons that the degree does not tell: a count that
is unknown, as a neighbour in the ring was removed, and a zero in CDXML and CDX.
"""

import os
import sys

sys.path.append(
    os.path.normpath(
        os.path.join(os.path.abspath(__file__), "..", "..", "..", "common")
    )
)
from common.util import compare_diff  # noqa
from env_indigo import (  # noqa
    Indigo,
    IndigoException,
    getIndigoExceptionText,
    joinPathPy,
)

indigo = Indigo()
indigo.setOption("json-saving-pretty", True)
indigo.setOption("molfile-saving-skip-date", True)

molecules_path = joinPathPy("molecules/aromatic_h_count/", __file__)
ref_path = joinPathPy("ref/aromatic_h_count/", __file__)


def load(name):
    return indigo.loadMoleculeFromFile(os.path.join(molecules_path, name))


ring_without_atom = load("toluene.smi")
ring_without_atom.getAtom(2).remove()
part_of_ring = load("toluene.smi").createSubmolecule([1, 2, 3])

# KET, CDXML and CDX leave the unknown counts out; the other formats refuse such
# a structure.
for name, mol in (
    ("ring-without-atom", ring_without_atom),
    ("part-of-ring", part_of_ring),
):
    print("*** %s ***" % name)
    compare_diff(ref_path, name + ".ket", mol.json())
    compare_diff(ref_path, name + ".cdxml", mol.cdxml())
    print("  CDX atoms: %d" % indigo.loadMolecule(mol.b64cdx()).countAtoms())
    for fmt in ("smiles", "molfile", "cml"):
        try:
            getattr(mol, fmt)()
            print("  %s: saved" % fmt)
        except IndigoException as e:
            print("  %s: %s" % (fmt, getIndigoExceptionText(e)))

print("*** phenyl-without-hydrogen ***")
mol = load("phenyl-without-hydrogen.smi")
cdxml = mol.cdxml()
compare_diff(ref_path, "phenyl-without-hydrogen.cdxml", cdxml)
print("  loaded: %s" % mol.grossFormula())
print("  from CDXML: %s" % indigo.loadMolecule(cdxml).grossFormula())
print("  from CDX: %s" % indigo.loadMolecule(mol.b64cdx()).grossFormula())
