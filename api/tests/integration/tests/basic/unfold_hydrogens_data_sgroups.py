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
indigo.setOption("json-saving-pretty", True)
indigo.setOption("json-use-native-precision", True)
indigo.setOption("json-set-native-precision", 3)

molecules_path = joinPathPy("molecules/sgroups/", __file__)
ref_path = joinPathPy("ref/", __file__)

print("*** A data S-group on a bond keeps its atoms in unfoldHydrogens() ***")
# Its bonds include "single or double" and the like, so it loads as a query
mol = indigo.loadQueryMoleculeFromFile(
    os.path.join(molecules_path, "data-sgroups-on-bonds.ket")
)
mol.unfoldHydrogens()
compare_diff(
    ref_path, "sgroups/data-sgroups-on-bonds-unfolded.ket", mol.json()
)

print(
    "*** A data S-group takes the hydrogens of its atoms in unfoldHydrogens()"
    " whatever its context but Bond ***"
)
mol = indigo.loadMoleculeFromFile(
    os.path.join(molecules_path, "data-sgroups-of-each-context.ket")
)
mol.unfoldHydrogens()
compare_diff(
    ref_path, "sgroups/data-sgroups-of-each-context-unfolded.ket", mol.json()
)
