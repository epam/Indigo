import os
import sys

sys.path.append(
    os.path.normpath(
        os.path.join(os.path.abspath(__file__), "..", "..", "..", "common")
    )
)
from common.util import compare_diff
from env_indigo import *  # noqa

SUBFOLDER = "sgroup"
SAVING_MODE = "molfile-saving-mode"
BOTH_VERSIONS = ("2000", "3000")

indigo = Indigo()
indigo.setOption("molfile-saving-skip-date", True)
indigo.setOption("json-saving-pretty", True)
indigo.setOption("json-use-native-precision", True)
indigo.setOption("json-set-native-precision", 3)

root = joinPathPy("molecules/" + SUBFOLDER, __file__)
ref_path = joinPathPy("ref/" + SUBFOLDER, __file__)


def path(name):
    return os.path.join(root, name)


def compare_molfiles(mol, ref_name):
    for mode in BOTH_VERSIONS:
        indigo.setOption(SAVING_MODE, mode)
        compare_diff(ref_path, "%s-%s.mol" % (ref_name, mode), mol.molfile())


def check(filename, compare):
    try:
        compare(filename)
    except IndigoException as e:
        print("%s: %s" % (filename, getIndigoExceptionText(e)))


def mol_to_ket_to_mol(filename, ref_name):
    ket = indigo.loadMoleculeFromFile(path(filename + ".mol")).json()
    compare_diff(ref_path, ref_name + ".ket", ket)
    compare_molfiles(indigo.loadMolecule(ket), ref_name + "-ket")


def ket_to_ket_and_mol(filename):
    mol = indigo.loadMoleculeFromFile(path(filename + ".ket"))
    compare_diff(ref_path, filename + ".ket", mol.json())
    compare_molfiles(mol, filename)


print("*** MOL -> KET -> MOL ***")
for v2000_file, v3000_file in [
    # every bracketed type with a repeat pattern, round brackets and a label
    ("polymer-types-all-fields-v2000", "polymer-types-all-fields-v3000"),
    # the new types and a generic S-group with HT, EU and no repeat pattern
    (
        "polymer-types-repeat-patterns-v2000",
        "polymer-types-repeat-patterns-v3000",
    ),
]:
    # both files hold the same groups, so both are compared with the
    # references of the V2000 one
    for filename in (v2000_file, v3000_file):
        print("read from %s" % filename)
        check(filename, lambda name: mol_to_ket_to_mol(name, v2000_file))

# data S-groups with round brackets: KET keeps no brackets for them
filename = "data-sgroups-round-brackets-v2000"
check(filename, lambda name: mol_to_ket_to_mol(name, name))

print("*** KET -> KET and KET -> MOL ***")
for filename in [
    # curly brackets on every bracketed type: KET keeps them, MOL writes
    # them square
    "polymer-types-curly-brackets",
    "polymer-types-without-connectivity",
    # square brackets written out, round brackets, brackets without a
    # type, an opening and a closing bracket of different types, an opening
    # bracket alone, and round brackets with a branch bracket and positions
    "bracket-type-forms",
    # the subtype Ketcher writes for these types, which only a copolymer
    # takes
    "subtype-on-polymer-types",
    # brackets with a type outside the list, and brackets that are not an
    # object, on data S-groups
    "brackets-on-data-sgroup",
]:
    check(filename, ket_to_ket_and_mol)

print("*** A query component takes no bracket type ***")
filename = "brackets-on-query-component"
check(
    filename,
    lambda name: compare_diff(
        ref_path,
        name + ".ket",
        indigo.loadQueryMoleculeFromFile(path(name + ".ket")).json(),
    ),
)

print("*** Curly brackets to CDXML and CML, which write them square ***")
filename = "polymer-types-curly-brackets"
mol = indigo.loadMoleculeFromFile(path(filename + ".ket"))
check(
    filename,
    lambda name: compare_diff(ref_path, name + ".cdxml", mol.cdxml()),
)
check(filename, lambda name: compare_diff(ref_path, name + ".cml", mol.cml()))

print("*** A bracket style KET has no name for ***")
filename = "bracket-styles-v3000"
mol = indigo.loadMoleculeFromFile(path(filename + ".mol"))
mol.getRepeatingUnit(0).setSGroupBrackets(
    5, 0.433, -0.5, 0.433, 1.0, 2.165, 1.0, 2.165, -0.5
)
check(
    filename,
    lambda name: compare_diff(ref_path, name + "-style-5.ket", mol.json()),
)

print("*** Input that is rejected ***")
for filename in [
    "rejected-type-unknown",
    "rejected-bracket-type-unknown",
    "rejected-closing-type-unknown",
    "rejected-branch-type-unknown",
    "rejected-bracket-type-not-string",
    "rejected-brackets-not-object",
    "rejected-bracket-not-object",
    "rejected-connectivity-unknown-graft",
    "rejected-connectivity-lowercase",
    "rejected-subtype-lowercase",
    "rejected-bracket-type-capitalized",
]:
    try:
        indigo.loadMoleculeFromFile(path(filename + ".ket"))
        print("%s: loaded" % filename)
    except IndigoException as e:
        print("%s: %s" % (filename, getIndigoExceptionText(e)))
