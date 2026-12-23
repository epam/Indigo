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
V2000 = "2000"
V3000 = "3000"
BOTH_VERSIONS = (V2000, V3000)
BRACKET_STYLE = "SG_BRACKET_STYLE"
SQUARE = "0"
ROUND = "1"
CURLY = "2"

indigo = Indigo()
indigo.setOption("molfile-saving-skip-date", True)

root = joinPathPy("molecules/" + SUBFOLDER, __file__)
ref_path = joinPathPy("ref/" + SUBFOLDER, __file__)


def load(filename):
    return indigo.loadMoleculeFromFile(os.path.join(root, filename + ".mol"))


def saved(mol, mode):
    indigo.setOption(SAVING_MODE, mode)
    return mol.molfile()


def compare(mol, ref_name, mode):
    compare_diff(ref_path, "%s-%s.mol" % (ref_name, mode), saved(mol, mode))


def compare_pair(v2000_file, v3000_file):
    # both files hold the same groups, so both are compared with the
    # references of the V2000 one
    for filename in (v2000_file, v3000_file):
        print("read from %s" % filename)
        mol = load(filename)
        for mode in BOTH_VERSIONS:
            compare(mol, v2000_file, mode)


def sgroups_with_style(mol, style):
    found = mol.findSGroups(BRACKET_STYLE, style)
    return ", ".join(str(sgroup.getSGroupIndex()) for sgroup in found)


ALL_FIELDS_V2000 = "polymer-types-all-fields-v2000"
ALL_FIELDS_V3000 = "polymer-types-all-fields-v3000"

print("*** Repeat pattern, round brackets and label of every type ***")
# one fragment per type: head-to-head where the type has a repeat pattern,
# round brackets without coordinates, the label abc (a b on the monomer);
# the multiple group holds its multiplier in M  SMT of V2000, so only the
# V3000 file gives it a label
for filename in (ALL_FIELDS_V2000, ALL_FIELDS_V3000):
    print("read from %s" % filename)
    mol = load(filename)
    compare(mol, ALL_FIELDS_V2000, V2000)
    compare(mol, filename, V3000)

print("*** Clone and merge ***")
for filename in (ALL_FIELDS_V2000, ALL_FIELDS_V3000):
    mol = load(filename)
    print("the same after clone()")
    compare(mol.clone(), filename, V3000)
    print("the same after merge into an empty molecule")
    merged = indigo.createMolecule()
    merged.merge(mol)
    compare(merged, filename, V3000)

print("*** Each component on its own ***")
mol = load(ALL_FIELDS_V3000)
indigo.setOption(SAVING_MODE, V3000)
components = "".join(
    component.clone().molfile() + "$$$$\n"
    for component in mol.iterateComponents()
)
compare_diff(ref_path, ALL_FIELDS_V3000 + "-components.sdf", components)

print("*** Read back ***")
through_v3000 = indigo.loadMolecule(saved(load(ALL_FIELDS_V2000), V3000))
compare(through_v3000, ALL_FIELDS_V2000, V2000)
# V2000 leaves the multiple group without its label and rounds the brackets
# computed on load to four decimals
through_v2000 = indigo.loadMolecule(saved(load(ALL_FIELDS_V3000), V2000))
compare(through_v2000, ALL_FIELDS_V3000 + "-through-v2000", V3000)

print("*** Repeat pattern values of the polymer types ***")
# monomer, modification and generic head-to-tail; mer and graft
# either/unknown; crosslink and any polymer without one
compare_pair(
    "polymer-types-repeat-patterns-v2000",
    "polymer-types-repeat-patterns-v3000",
)

print("*** Round brackets with coordinates on every type ***")
filename = "round-brackets-with-coordinates-v3000"
mol = load(filename)
for mode in BOTH_VERSIONS:
    compare(mol, filename, mode)

print("*** Bracket style values ***")
# M  SBT 0 and 1, BRKTYP BRACKET and PAREN: square and round
for filename in ("bracket-style-values-v2000", "bracket-style-values-v3000"):
    mol = load(filename)
    print(
        "%s: square S-groups %s; round S-groups %s"
        % (
            filename,
            sgroups_with_style(mol, SQUARE),
            sgroups_with_style(mol, ROUND),
        )
    )
compare_pair("bracket-style-values-v2000", "bracket-style-values-v3000")

print("*** Curly brackets ***")
# a molfile has none: the first unit, made curly, is written square as
# the file has it; a copy keeps it curly
filename = "bracket-style-values-v2000"
mol = load(filename)
mol.getRepeatingUnit(0).setSGroupBrackets(
    int(CURLY), 0.75, -0.5, 0.75, 0.5, 2.25, 0.5, 2.25, -0.5
)
for mode in BOTH_VERSIONS:
    compare(mol, filename, mode)
merged = indigo.createMolecule()
merged.merge(mol)
for what, copy in [
    ("clone()", mol.clone()),
    ("merge into an empty molecule", merged),
    ("the first component", mol.component(0).clone()),
]:
    print(
        "curly S-groups after %s: %s" % (what, sgroups_with_style(copy, CURLY))
    )

print("*** Round brackets of a data S-group ***")
# M  SBT 1 on three data S-groups: with brackets, with a bracket of zero
# length and without brackets; only the first one has brackets to keep
# the style for
filename = "data-sgroups-round-brackets-v2000"
mol = load(filename)
for mode in BOTH_VERSIONS:
    compare(mol, filename, mode)

print("*** Labels that V3000 writes in double quotes ***")
# a blank and double quotes; a tab, and a hyphen at the end, where it would
# continue the line
for filename in ("label-with-quotes-v2000", "label-with-hyphen-and-tab-v2000"):
    mol = load(filename)
    for mode in BOTH_VERSIONS:
        compare(mol, filename, mode)
        print("the same read back")
        compare(indigo.loadMolecule(saved(mol, mode)), filename, mode)

print("*** A line that ends early keeps the next one ***")
# the style of M  SBT takes two columns instead of three
filename = "bracket-style-short-line-v2000"
mol = load(filename)
for mode in BOTH_VERSIONS:
    compare(mol, filename, mode)

print("*** Values that are skipped ***")
# M  SBT names a number M  STY skips: S-group 2 stays square
filename = "bracket-style-sgroup-without-sty-v2000"
mol = load(filename)
for mode in BOTH_VERSIONS:
    compare(mol, filename, mode)

print("*** A label given twice keeps the first ***")
filename = "label-twice-v3000"
mol = load(filename)
for mode in BOTH_VERSIONS:
    compare(mol, filename, mode)
    try:
        indigo.loadMolecule(saved(mol, mode))
        print("V%s read back" % mode)
    except IndigoException as e:
        print("V%s read back: %s" % (mode, getIndigoExceptionText(e)))

print("*** Input that is rejected ***")
for filename in [
    "bracket-style-sgroup-beyond-list-v2000",
    # bracket styles outside the CTfile lists, M  SBT 2 and BRKTYP=CURLY
    "bracket-style-outside-list-v2000",
    "bracket-style-curly-v3000",
    # M  SBT whose line ends before the value
    "bracket-style-value-missing-v2000",
    # M  SBT whose value is not a number
    "bracket-style-value-not-number-v2000",
]:
    try:
        load(filename)
        print("%s: loaded" % filename)
    except IndigoException as e:
        print("%s: %s" % (filename, getIndigoExceptionText(e)))
