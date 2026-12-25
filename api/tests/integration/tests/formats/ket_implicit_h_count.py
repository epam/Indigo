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

print("*** KET implicit hydrogen count of a molecule atom ***")

root = joinPathPy("molecules/ket_implicit_h_count/", __file__)
ref_path = joinPathPy("ref/ket_implicit_h_count/", __file__)

# A ring carbon with two bonds: with "implicitHCount" alone its valence comes from
# the count, with a radical or an explicit valence it does not.
for filename in (
    "ring-carbon-h-count",
    "ring-carbon-radical",
    "ring-carbon-valence",
):
    mol = indigo.loadMoleculeFromFile(os.path.join(root, filename + ".ket"))
    ref_name = filename + "-saved.ket"
    saved = mol.json()
    compare_diff(ref_path, ref_name, saved)
    print("%s reloaded:" % filename)
    compare_diff(ref_path, ref_name, indigo.loadMolecule(saved).json())
