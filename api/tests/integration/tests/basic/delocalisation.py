"""
Delocalisation of a pi system onto its attachment group and localisation back
onto its atoms, through the API: a ferrocene whose cyclopentadienide rings are
each held by an attachment group, a selection of one ring, the error a
structure without a Lewis structure gives, and a reaction as one structure.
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
from env_indigo import (  # noqa
    Indigo,
    IndigoException,
    getIndigoExceptionText,
    joinPathPy,
)

indigo = Indigo()
indigo.setOption("json-saving-pretty", True)
indigo.setOption("json-use-native-precision", True)
indigo.setOption("json-set-native-precision", 3)

molecules_path = joinPathPy("molecules/delocalisation/", __file__)
ref_path = joinPathPy("ref/delocalisation/", __file__)

FERROCENE = "ferrocene"
FIRST_RING = [1, 2, 3, 4, 5]


def group_charges(mol):
    return [group.charge() for group in mol.iterateAttachmentGroups()]


def load_ferrocene():
    return indigo.loadMoleculeFromFile(
        os.path.join(molecules_path, FERROCENE + ".ket")
    )


def load_benzene_without_lewis_structure():
    benzene = indigo.loadMolecule("c1ccccc1")
    benzene.addAttachmentGroup([0, 1, 2, 3, 4, 5]).setCharge(-1)
    return benzene


print("*** Ferrocene, delocalised and localised back ***")
mol = load_ferrocene()
print("delocalised:", mol.delocalize(), "group charges:", group_charges(mol))
compare_diff(ref_path, FERROCENE + "-delocalised.ket", mol.json())
print("localised:", mol.localize(), "group charges:", group_charges(mol))
compare_diff(ref_path, FERROCENE + "-localised.ket", mol.json())

print("*** Delocalised KET loaded back and localised, as an editor does ***")
mol = indigo.loadMoleculeFromFile(
    os.path.join(ref_path, FERROCENE + "-delocalised.ket")
)
print("localised:", mol.localize(), "group charges:", group_charges(mol))
compare_diff(ref_path, FERROCENE + "-localised.ket", mol.json())

print("*** One ring selected ***")
mol = load_ferrocene()
ring = mol.getSubmolecule(FIRST_RING)
print("delocalised:", ring.delocalize(), "group charges:", group_charges(mol))
compare_diff(ref_path, FERROCENE + "-first-ring-delocalised.ket", mol.json())
print("localised:", ring.localize(), "group charges:", group_charges(mol))

print("*** One of two delocalised rings selected ***")
mol = load_ferrocene()
mol.delocalize()
ring = mol.getSubmolecule(FIRST_RING)
print("localised:", ring.localize(), "group charges:", group_charges(mol))

print("*** Nothing to do ***")
mol = indigo.loadMolecule("c1ccccc1")
print("delocalised:", mol.delocalize(), "localised:", mol.localize())

print("*** No Lewis structure ***")
mol = load_benzene_without_lewis_structure()
try:
    mol.localize()
except IndigoException as e:
    print("localize:", getIndigoExceptionText(e))
print("group charges:", group_charges(mol))

print("*** A reaction is one structure ***")
ferrocene = load_ferrocene()
ferrocene.delocalize()
rxn = indigo.createReaction()
rxn.addReactant(ferrocene)
rxn.addProduct(load_benzene_without_lewis_structure())
try:
    rxn.localize()
except IndigoException as e:
    print("localize:", getIndigoExceptionText(e))
print("group charges:", [group_charges(m) for m in rxn.iterateMolecules()])
