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
    return indigo.loadMoleculeFromFile(os.path.join(root, filename + ".cdxml"))


def compare_molfiles(filenames):
    for filename in filenames:
        molfile = load(filename).molfile()
        compare_diff(ref_path, filename + "-cdxml.mol", molfile)


print("*** Type, subtype, label, repeat pattern, component order ***")
compare_molfiles(
    [
        # a group for every BracketUsage of a repeating unit, a copolymer, a
        # component, a mixture and a formulation
        "bracket-usages",
        # repeating units without SRULabel and with it, with every
        # PolymerRepeatPattern; a copolymer without the property and with it
        "unit-labels-and-patterns",
        # components with ComponentOrder 2, 0 and without the property
        "component-orders",
    ]
)

print("*** Crossing bonds, nested groups ***")
compare_molfiles(
    [
        # a repeating unit with a crossingbond in each bracketattachment
        "unit-crossing-bonds",
        # two repeating units in a copolymer, a unit in a unit, components
        # in a mixture and in a formulation
        "nested-groups",
    ]
)

print("*** Input that is rejected ***")
for filename in ["rejected-repeat-pattern"]:
    try:
        load(filename)
        print("%s: loaded" % filename)
    except IndigoException as e:
        print("%s: %s" % (filename, getIndigoExceptionText(e)))
