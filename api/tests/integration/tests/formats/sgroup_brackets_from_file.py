import os
import sys

sys.path.append(
    os.path.normpath(
        os.path.join(os.path.abspath(__file__), "..", "..", "..", "common")
    )
)
from common.util import compare_diff
from env_indigo import Indigo, joinPathPy

indigo = Indigo()
indigo.setOption("molfile-saving-skip-date", True)
indigo.setOption("molfile-saving-mode", "3000")

molecules_path = joinPathPy("molecules/sgroup/", __file__)
ref_path = joinPathPy("ref/sgroup/", __file__)


def path(filename):
    return os.path.join(molecules_path, filename)


def compare_molecule(filename, reference):
    mol = indigo.loadMoleculeFromFile(path(filename))
    compare_diff(ref_path, reference, mol.molfile())


def compare_query(filename, reference):
    mol = indigo.loadQueryMoleculeFromFile(path(filename))
    compare_diff(ref_path, reference, mol.molfile())


print("*** Unfit brackets give the pair of a group without any ***")
# The multiple group and the superatom keep the brackets of the file
for filename in [
    "brackets-in-any-position-left-out-v3000.mol",
    "brackets-in-any-position-v2000.mol",
    "brackets-in-any-position-v3000.mol",
]:
    print(filename)
    compare_molecule(filename, "brackets-in-any-position.mol")
    compare_query(filename, "brackets-in-any-position.mol")

print("*** The same from CDXML, with and without bracket graphics ***")
for filename in [
    "brackets-in-any-position-left-out.cdxml",
    "brackets-in-any-position.cdxml",
]:
    print(filename)
    compare_molecule(filename, "brackets-in-any-position-cdxml.mol")

print("*** The same from CML ***")
for filename in [
    "brackets-in-any-position-left-out.cml",
    "brackets-in-any-position.cml",
]:
    print(filename)
    compare_molecule(filename, "brackets-in-any-position-cml.mol")
    compare_query(filename, "brackets-in-any-position-cml.mol")

print("*** Fitting brackets stay ***")
compare_molecule("brackets-that-fit-v3000.mol", "brackets-that-fit.mol")
compare_query("brackets-that-fit-v3000.mol", "brackets-that-fit.mol")
compare_molecule("brackets-that-fit.cml", "brackets-that-fit-cml.mol")
compare_query("brackets-that-fit.cml", "brackets-that-fit-cml.mol")

print("*** A bracket aside by up to 1 % of its height is vertical ***")
compare_molecule(
    "brackets-nearly-vertical-v3000.mol", "brackets-nearly-vertical.mol"
)

print("*** Brackets that do not fit their group are replaced ***")
for filename in [
    "brackets-above-and-below-the-atoms",
    "brackets-across-a-label",
    "brackets-inside-the-nested-ones",
]:
    compare_molecule(filename + "-v3000.mol", filename + ".mol")
# The new pair of the left unit reaches past the left bracket of the copolymer
compare_molecule("../3227-copolymer.mol", "3227-copolymer.mol")

print("*** An abbreviation counts as its label unless it is expanded ***")
compare_molecule(
    "brackets-around-abbreviations-v3000.mol",
    "brackets-around-abbreviations.mol",
)
compare_query(
    "brackets-around-abbreviations-v3000.mol",
    "brackets-around-abbreviations.mol",
)
compare_molecule(
    "brackets-around-an-abbreviation.cdxml",
    "brackets-around-an-abbreviation.mol",
)

print("*** Attachment points of CML are not among the atoms of a group ***")
compare_molecule(
    "attachment-points-in-groups.cml", "attachment-points-in-groups.mol"
)

print("*** The donor of a dative bond keeps its hydrogens ***")
for filename in [
    "dative-bond-left-out-v3000.mol",
    "dative-bond-v3000.mol",
    "dative-bond.cdxml",
]:
    mol = indigo.loadMoleculeFromFile(path(filename))
    print(filename)
    print(mol.grossFormula())
    print(mol.smiles())

print("*** The measured labels leave no valence in the atoms ***")
mol = indigo.loadMoleculeFromFile(path("atoms-without-stored-valence.cml"))
for index in [1, 3]:
    atom = mol.getAtom(index)
    atom.setCharge(1)
    print(atom.valence())
print(mol.smiles())
compare_diff(ref_path, "atoms-without-stored-valence.mol", mol.molfile())
