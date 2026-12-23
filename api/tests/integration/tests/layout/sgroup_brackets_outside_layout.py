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
indigo.setOption("molfile-saving-mode", "2000")

molecules_path = joinPathPy("molecules/sgroups/", __file__)
ref_path = joinPathPy("ref/", __file__)
MOVED = "groups-moved-outside-layout"
NESTED = "unit-in-two-copolymers"
HYDROGEN_VALUE = "value-of-a-hydrogen"
EXPLICIT_HYDROGEN = "unit-with-an-explicit-hydrogen"
# None of its atoms carries a hydrogen: only the missing brackets give it a pair
WITHOUT_BRACKETS = "generic-group-from-cxsmiles"
MIRROR_AXIS = "groups-on-a-mirror-axis"
LONG_BONDS = "nested-units-long-bonds"
# The first three atoms turned by 90 degrees around the first one
TURNED = [0.0, 0.0, 0.0, -0.5, 0.866, 0.0, 0.0, 1.732, 0.0]
# The first three atoms shifted by 3 along x
SHIFTED = [3.0, 0.0, 0.0, 3.866, 0.5, 0.0, 4.732, 0.0, 0.0]
# The first three atoms mirrored across the axis y = 0
UPSIDE_DOWN = [0.0, 0.0, 0.0, 0.866, -0.5, 0.0, 1.732, 0.0, 0.0]
# The four atoms mirrored across the axis x = 0
MIRRORED = [0.0, 0.0, 0.0, 0.0, 1.0, 0.0, -0.866, 1.5, 0.0, -1.866, 1.5, 0.0]
# The first three atoms, 1.5 apart, turned by 90 degrees around the first one
TURNED_LONG = [0.15, 0.15, 0.0, -0.6, 1.449, 0.0, 0.15, 2.7481, 0.0]


def load(source, extension=".mol"):
    return indigo.loadMoleculeFromFile(
        os.path.join(molecules_path, source + extension)
    )


def compare_molfile(source, operation, mol):
    compare_diff(
        ref_path, "sgroups/%s-%s.mol" % (source, operation), mol.molfile()
    )


print(
    "*** Brackets and values follow the atoms that unfoldHydrogens(),"
    " foldHydrogens(), alignAtoms() and standardize() move, add or remove ***"
)
mol = load(MOVED)
mol.unfoldHydrogens()
compare_molfile(MOVED, "unfolded", mol)

mol.foldHydrogens()
compare_molfile(MOVED, "unfolded-folded", mol)

mol = load(MOVED)
mol.alignAtoms([0, 1, 2], TURNED)
compare_molfile(MOVED, "aligned", mol)

mol = load(MOVED)
mol.alignAtoms([0, 1, 2], SHIFTED)
compare_molfile(MOVED, "aligned-shifted", mol)

mol = load(MOVED)
mol.alignAtoms([0, 1, 2], UPSIDE_DOWN)
compare_molfile(MOVED, "aligned-upside-down", mol)

mol = load(MIRROR_AXIS)
mol.alignAtoms([0, 1, 2, 3], MIRRORED)
compare_molfile(MIRROR_AXIS, "mirrored", mol)

mol = load(MOVED)
indigo.setOption("standardize-center-molecule", True)
mol.standardize()
indigo.setOption("standardize-center-molecule", False)
compare_molfile(MOVED, "centered", mol)

print(
    "*** After unfoldHydrogens() a group is nested in the smallest group"
    " that holds its atoms with their hydrogens ***"
)
mol = load(NESTED)
mol.unfoldHydrogens()
compare_molfile(NESTED, "unfolded", mol)

print(
    "*** foldHydrogens() and normalize() place anew the brackets of a group"
    " that loses hydrogens, normalize() around the atoms it neutralizes ***"
)
mol = load(EXPLICIT_HYDROGEN)
mol.foldHydrogens()
compare_molfile(EXPLICIT_HYDROGEN, "folded", mol)

mol = load(EXPLICIT_HYDROGEN)
mol.normalize("")
compare_molfile(EXPLICIT_HYDROGEN, "normalized", mol)

print("*** foldHydrogens() removes a value with the hydrogen it is on ***")
mol = load(HYDROGEN_VALUE)
mol.foldHydrogens()
compare_molfile(HYDROGEN_VALUE, "folded", mol)

print(
    "*** A group loaded without brackets gets them from unfoldHydrogens(),"
    " foldHydrogens(), normalize() and alignAtoms() ***"
)
mol = load(WITHOUT_BRACKETS, ".smi")
mol.unfoldHydrogens()
compare_molfile(WITHOUT_BRACKETS, "unfolded", mol)

mol = load(WITHOUT_BRACKETS, ".smi")
mol.foldHydrogens()
compare_molfile(WITHOUT_BRACKETS, "folded", mol)

mol = load(WITHOUT_BRACKETS, ".smi")
mol.normalize("")
compare_molfile(WITHOUT_BRACKETS, "normalized", mol)

mol = load(WITHOUT_BRACKETS, ".smi")
mol.alignAtoms([0, 1, 2], TURNED)
compare_molfile(WITHOUT_BRACKETS, "aligned", mol)

print("*** Brackets are measured by the bond length of the structure ***")
mol = load(LONG_BONDS)
mol.unfoldHydrogens()
compare_molfile(LONG_BONDS, "unfolded", mol)

mol.normalize("")
compare_molfile(LONG_BONDS, "unfolded-normalized", mol)

mol = load(LONG_BONDS)
mol.unfoldHydrogens()
mol.foldHydrogens()
compare_molfile(LONG_BONDS, "unfolded-folded", mol)

mol = load(LONG_BONDS)
mol.alignAtoms([0, 1, 2], TURNED_LONG)
compare_molfile(LONG_BONDS, "aligned", mol)

# A group made through the API has no brackets: cdxml() places them
mol = load(LONG_BONDS)
for sgroup in mol.iterateSGroups():
    sgroup.remove()
unit = indigo.loadSmarts("CO")
match = indigo.substructureMatcher(mol).match(unit)
mol.createSGroup("SRU", match, "n")
compare_diff(
    ref_path, "sgroups/%s-created-unit.cdxml" % LONG_BONDS, mol.cdxml()
)
