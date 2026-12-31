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

print("*** KET of the hydrogen counts of other formats ***")

root = joinPathPy("molecules/ket_h_count_of_other_formats/", __file__)
ref_path = joinPathPy("ref/ket_h_count_of_other_formats/", __file__)

# A count becomes the valence it gives. An atom whose count no valence tells, such
# as a bare one, gets the count itself, and so does an atom with a charge or a
# radical: a reader may take them off the valence.
for name in (
    "hydrides.cdxml",
    "hydrides.cml",
    "bracket-atoms.smi",
    "charged-atoms.smi",
):
    mol = indigo.loadMoleculeFromFile(os.path.join(root, name))
    ref_name = name.replace(".", "-") + "-saved.ket"
    saved = mol.json()
    compare_diff(ref_path, ref_name, saved)
    reloaded = indigo.loadMolecule(saved)
    print("%s reloaded:" % name)
    compare_diff(ref_path, ref_name, reloaded.json())
    print(
        "formula: %s, reloaded: %s"
        % (mol.grossFormula(), reloaded.grossFormula())
    )

# A count set through the API is a property of the atom, as "implicitHCount" is.
mol = indigo.loadMolecule("C")
mol.getAtom(0).setImplicitHCount(5)
compare_diff(ref_path, "count-of-the-api-saved.ket", mol.json())
