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

molecules_path = joinPathPy("molecules/sgroups/", __file__)
ref_path = joinPathPy("ref/", __file__)


def load(filename):
    return indigo.loadMoleculeFromFile(os.path.join(molecules_path, filename))


def compare_molfile(name, mol):
    compare_diff(ref_path, "sgroups/" + name + ".mol", mol.molfile())


def compare_molfiles(name, mol):
    for mode in ("2000", "3000"):
        indigo.setOption("molfile-saving-mode", mode)
        compare_molfile(name + "-v" + mode, mol)
    indigo.setOption("molfile-saving-mode", "auto")


print(
    "*** Generic and polymer-type groups without brackets get them on load,"
    " layout() and clean2d() ***"
)
mol = load("polymer-types-without-brackets.mol")
compare_molfiles("polymer-types-without-brackets", mol)
# A second layout() gives the same brackets
mol.layout()
compare_molfile("polymer-types-without-brackets-layout", mol)
mol.layout()
compare_molfile("polymer-types-without-brackets-layout", mol)

mol = load("polymer-types-without-brackets.mol")
mol.clean2d()
compare_molfile("polymer-types-without-brackets-clean2d", mol)

print("*** Loaded brackets are placed anew ***")
mol = load("polymer-types-brackets-from-file.mol")
compare_molfile("polymer-types-brackets-from-file", mol)

print("*** The brackets of a parent enclose those of its child ***")
# A generic group inside a repeating unit and around one, a monomer inside a
# repeating unit, a modification around one; the inner group starts at the
# first atom of the outer one, so its brackets push the outer ones on the left
mol = load("polymer-types-nested.mol")
compare_molfile("polymer-types-nested", mol)
mol.layout()
compare_molfile("polymer-types-nested-layout", mol)

print("*** KET without brackets is written to MOL with brackets ***")
mol = load("generic-without-brackets.ket")
compare_molfiles("generic-without-brackets-from-ket", mol)
