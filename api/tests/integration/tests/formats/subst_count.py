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
indigo.setOption("molfile-saving-skip-date", True)

print("*** 4110 substitution count 6 and above ***")

root = joinPathPy("molecules/", __file__)
ref_path = joinPathPy("ref/", __file__)

for name in (
    "subst_count_6_v2000",
    "subst_count_6_v3000",
    "subst_count_v2000",
    "subst_count_v3000",
):
    print("*** %s ***" % name)
    mol = indigo.loadQueryMoleculeFromFile(os.path.join(root, name + ".mol"))
    compare_diff(ref_path, name + ".ket", mol.json())
    for mode in ("2000", "3000"):
        indigo.setOption("molfile-saving-mode", mode)
        compare_diff(ref_path, "%s_to_%s.mol" % (name, mode), mol.molfile())
    indigo.setOption("molfile-saving-mode", "auto")
