import os
import sys

sys.path.append(
    os.path.normpath(
        os.path.join(os.path.abspath(__file__), "..", "..", "..", "common")
    )
)
from common.util import compare_diff
from env_indigo import *  # noqa

SUBFOLDER = "cdx_arrows"

indigo = Indigo()
indigo.setOption("json-saving-pretty", True)
indigo.setOption("json-use-native-precision", True)
indigo.setOption("json-set-native-precision", 3)

root = joinPathPy("molecules/" + SUBFOLDER, __file__)
ref_path = joinPathPy("ref/" + SUBFOLDER, __file__)


def compare_kets(filenames, reference):
    for filename in filenames:
        print(filename)
        mol = indigo.loadMoleculeFromFile(os.path.join(root, filename))
        compare_diff(ref_path, reference, mol.json())


# the same eight arrows in every file: an end without an arrowhead reads the
# same however it is written, so all the files share one reference
print("*** An end without an arrowhead ***")
compare_kets(
    [
        "no-arrowhead-absent.cdxml",
        "no-arrowhead-none.cdxml",
        "no-arrowhead-unspecified.cdxml",
        "no-arrowhead-unknown.cdxml",
        "no-arrowhead-absent.cdx",
        "no-arrowhead-none.cdx",
        "no-arrowhead-unspecified.cdx",
    ],
    "no-arrowhead.ket",
)

print("*** Arrow types of a graphic without an arrow object ***")
compare_kets(["graphic-types.cdxml", "graphic-types.cdx"], "graphic-types.ket")
