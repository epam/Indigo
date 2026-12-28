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

indigo = Indigo()
indigo.setOption("molfile-saving-mode", "3000")
indigo.setOption("molfile-saving-skip-date", True)

root = joinPathPy("molecules/" + SUBFOLDER, __file__)
ref_path = joinPathPy("ref/" + SUBFOLDER, __file__)


def load(filename):
    return indigo.loadMoleculeFromFile(os.path.join(root, filename))


def compare_smiles(filenames):
    for filename in filenames:
        name = os.path.splitext(filename)[0]
        compare_diff(ref_path, name + ".smi", load(filename).smiles())


def compare_loaded(names):
    for name in names:
        molecule = load(name + ".smi")
        compare_diff(ref_path, name + ".smi", molecule.smiles())
        compare_diff(ref_path, name + "-cxsmiles.mol", molecule.molfile())


def print_load_errors(filenames):
    for filename in filenames:
        try:
            load(filename)
            print("%s: loaded" % filename)
        except IndigoException as e:
            print("%s: %s" % (filename, getIndigoExceptionText(e)))


print("*** Atoms are numbered in the order of the saved string ***")
compare_smiles(
    [
        # a data group on the nitrogen of aniline, which is the last atom of
        # the file and the third one of the string
        "data-on-nitrogen.smi",
        # three repeating units on a chain whose first atom in the file is the
        # third one of the chain
        "units-on-chain-numbered-from-third-atom.ket",
    ]
)

print("*** Every polymer type is saved: keyword, label, repeat pattern ***")
compare_smiles(
    [
        # a monomer without a label and a repeat pattern
        "monomer-on-ethylene-v3000.mol",
        # every type with a label, and HH where the type takes a pattern; the
        # multiple group and the superatom have no keyword
        "polymer-types-all-fields-v3000.mol",
        # monomer, modification and generic HT; mer and graft EU; crosslink
        # and any polymer without a pattern
        "polymer-types-repeat-patterns-v3000.mol",
        # a copolymer without a subtype, an alternating, a random and a block
        # one
        "bracket-usages.cdxml",
        # a subtype on types other than a copolymer, which is not written
        "subtype-on-polymer-types.ket",
        "subtype-on-unit-not-on-copolymer-v3000.mol",
    ]
)

print("*** Every keyword is loaded ***")
compare_loaded(
    [
        # the 15 keywords with a label, and a repeat pattern where the type
        # takes one
        "polymer-keywords",
        "monomer-without-fields",
        "graft-head-to-tail",
        # the coordinates of the brackets, which are skipped
        "monomer-with-brackets",
        # a pattern on a component and a mixture, which take none
        "component-with-repeat-pattern",
        "unit-with-unknown-repeat-pattern",
    ]
)

print("*** Nested groups are saved with their parents ***")
compare_smiles(
    [
        # two repeating units in a copolymer, a unit in a unit, components in
        # a mixture and in a formulation
        "nested-groups.cdxml",
        # four levels: a formulation, its components, a copolymer in one of
        # them, its repeating units
        "formulation-words-v3000.mol",
        # a data group and a generic one in a repeating unit, and a generic one
        # with the atoms of the unit, which has no parent; a data group without
        # atoms is not written
        "data-and-generic-in-unit.ket",
        # a repeating unit in a repeating unit in a multiple group, which has
        # no keyword
        "units-nested-in-multiple-group-v2000.mol",
        # a multiple group between two generic ones: the inner one is written
        # with the outer one as its parent
        "generic-in-multiple-in-generic-v3000.mol",
        # groups that are parents of each other, and one under them: saved
        # without parents
        "parent-loop-v3000.mol",
        "parent-loop-through-generic-v3000.mol",
        "generic-under-cycle-of-parents-v3000.mol",
        # a data group without a name
        "data-without-name-in-unit-v3000.mol",
    ]
)
# the parents are the last field, after the substitution count of the query
compare_diff(
    ref_path,
    "query-with-nested-groups.smi",
    indigo.loadQueryMoleculeFromFile(
        os.path.join(root, "query-with-nested-groups.smi")
    ).smiles(),
)

print("*** Parents are loaded ***")
compare_loaded(
    [
        "generic-in-monomer",
        "data-in-monomer",
        # a data group in a generic one in a generic one, two groups in a
        # data group
        "data-and-generic-on-three-levels",
        "parents-before-another-field",
        # the parent named last counts
        "unit-with-two-parents",
    ]
)

print("*** Groups after the fragments of R-groups are loaded ***")
compare_loaded(
    [
        # nested groups in a fragment and in the molecule, with the logic of
        # the R-group between them
        "groups-after-rgroups",
        "groups-after-rgroups-without-logic",
        # the order of the ligands, which is skipped, before the group
        "groups-after-ligand-order",
        "rgroups-separated-by-blanks",
        "rgroup-logic-without-occurrence",
        "rgroup-logic-between-rgroups",
    ]
)

print("*** A group with an atom the molecule does not have is skipped ***")
compare_loaded(
    [
        # what Indigo before 1.52 wrote for a structure some of whose atoms
        # were removed
        "group-with-missing-atom",
        # a monomer in a skipped unit in a copolymer: a child of the copolymer
        "nested-group-with-missing-atom",
    ]
)

print("*** A group with an atom the molecule does not have is not saved ***")
compare_smiles(
    [
        # a data group on atoms 2 and 99 in a generic one, with a data group in
        # it, which goes to the generic one; a data group on atom 0
        "groups-with-missing-atoms-v2000.mol",
    ]
)

print("*** Rejected strings ***")
print_load_errors(
    [
        "rejected-type-unknown.smi",
        "rejected-type-uppercase.smi",
        "rejected-type-without-colon.smi",
        "rejected-type-with-percent-sign.smi",
        "rejected-type-in-latin-1.smi",
        "rejected-parent-unknown.smi",
        "rejected-child-unknown.smi",
        "rejected-parents-before-groups.smi",
        "rejected-parent-cycle.smi",
        "rejected-parent-of-itself.smi",
        "rejected-parents-without-colon.smi",
        "rejected-parents-without-number.smi",
        "rejected-parent-without-children.smi",
        "rejected-child-without-number.smi",
        "rejected-parent-above-int.smi",
    ]
)
