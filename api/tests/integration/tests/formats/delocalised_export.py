"""
Export of delocalised pi systems, whose charge and radical sit on their
attachment groups and whose bonds are aromatic: what each format keeps of the
groups, and the hydrogen counts read back from it.
"""

# The Java job runs this suite under Jython 2.7, where a bare print() would print
# an empty tuple instead of an empty line.
from __future__ import print_function

import os
import sys

sys.path.append(
    os.path.normpath(
        os.path.join(os.path.abspath(__file__), "..", "..", "..", "common")
    )
)
from common.util import compare_diff  # noqa
from env_indigo import Indigo, joinPathPy  # noqa

indigo = Indigo()
indigo.setOption("json-saving-pretty", True)
indigo.setOption("json-use-native-precision", True)
indigo.setOption("json-set-native-precision", 3)
indigo.setOption("molfile-saving-mode", "3000")
indigo.setOption("molfile-saving-skip-date", True)

molecules_path = joinPathPy("molecules/delocalised/", __file__)
ref_path = joinPathPy("ref/delocalised/", __file__)

# Saved after delocalize(): the allyl and propargyl systems have no haptic
# bond, the cyclopentadienide rings of the ferrocene do.
STRUCTURES = ["allyl-anion", "allyl-radical", "ferrocene", "propargyl-anion"]


def groups(mol):
    return [
        (group.charge(), group.radical())
        for group in mol.iterateAttachmentGroups()
    ]


def hydrogens(mol):
    return [atom.countImplicitHydrogens() for atom in mol.iterateAtoms()]


def describe(label, mol):
    print(
        "  %s: groups %s, hydrogens %s" % (label, groups(mol), hydrogens(mol))
    )


for name in STRUCTURES:
    print("*** %s ***" % name)
    mol = indigo.loadMoleculeFromFile(
        os.path.join(molecules_path, name + ".ket")
    )
    describe("loaded", mol)

    smiles = mol.smiles()
    print("  SMILES: %s" % smiles)
    describe("from SMILES", indigo.loadMolecule(smiles))

    molfile = mol.molfile()
    compare_diff(ref_path, name + ".mol", molfile)
    describe("from MOL V3000", indigo.loadMolecule(molfile))

    indigo.setOption("molfile-saving-mode", "2000")
    describe("from MOL V2000", indigo.loadMolecule(mol.molfile()))
    indigo.setOption("molfile-saving-mode", "3000")

    ket = mol.json()
    compare_diff(ref_path, name + ".ket", ket)
    describe("from KET", indigo.loadMolecule(ket))

    cdxml = mol.cdxml()
    compare_diff(ref_path, name + ".cdxml", cdxml)
    describe("from CDXML", indigo.loadMolecule(cdxml))

    describe("from CDX", indigo.loadMolecule(mol.b64cdx()))
