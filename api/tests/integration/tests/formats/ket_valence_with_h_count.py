import os
import sys

sys.path.append(
    os.path.normpath(
        os.path.join(os.path.abspath(__file__), "..", "..", "..", "common")
    )
)
from common.util import compare_diff
from env_indigo import Indigo, joinPathPy  # noqa

indigo = Indigo()
indigo.setOption("json-saving-pretty", True)
indigo.setOption("json-use-native-precision", True)
indigo.setOption("json-set-native-precision", 3)

print(
    "*** KET of an atom with a valence and a hydrogen count in the source ***"
)

root = joinPathPy("molecules/ket_valence_with_h_count/", __file__)
ref_path = joinPathPy("ref/ket_valence_with_h_count/", __file__)

# The valence that the source gives is written, and the count next to it only where
# the two disagree: the hydrogens of the atom are those of the count.
for name in (
    "valence-and-h-count.cml",
    "valence-and-h-count.ket",
    "valence-against-h-count.ket",
):
    mol = indigo.loadMoleculeFromFile(os.path.join(root, name))
    formula = mol.grossFormula()
    ref_name = name.replace(".", "-") + "-saved.ket"
    saved = mol.json()
    compare_diff(ref_path, ref_name, saved)
    mol = indigo.loadMolecule(saved)
    print("%s reloaded:" % name)
    compare_diff(ref_path, ref_name, mol.json())
    print("formula: %s, reloaded: %s" % (formula, mol.grossFormula()))
