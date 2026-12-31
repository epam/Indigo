import json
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
indigo.setOption("molfile-saving-skip-date", True)

print("*** KET hydrogen count of a metal that has none in the source ***")

root = joinPathPy("molecules/ket_metal_h_count/", __file__)
ref_path = joinPathPy("ref/ket_metal_h_count/", __file__)

# A metal with more bonds than its valence allows: neither a count nor a valence
# is made up for it, and a molfile saved from the KET has no valence either. A
# metal with a valence in the source keeps that valence and gets no count to it.
for name in (
    "potassium-two-bonds",
    "metals-two-bonds",
    "potassium-cation-three-bonds",
    "metals-with-valence",
):
    mol = indigo.loadMoleculeFromFile(os.path.join(root, name + ".mol"))
    saved = mol.json()
    compare_diff(ref_path, name + "-saved.ket", saved)
    for version in ("2000", "3000"):
        indigo.setOption("molfile-saving-mode", version)
        compare_diff(
            ref_path,
            "%s-from-ket-%s.mol" % (name, version),
            indigo.loadMolecule(saved).molfile(),
        )

mol = indigo.loadMoleculeFromFile(
    os.path.join(root, "potassium-cation-three-bonds.mol")
)
mol = indigo.loadMolecule(mol.json())
mol.layout()
metal = json.loads(mol.json())["mol0"]["atoms"][0]
print(
    "%s after layout: explicitValence %s, implicitHCount %s"
    % (
        metal["label"],
        metal.get("explicitValence"),
        metal.get("implicitHCount"),
    )
)

# The warning about the valence is still there in the KET that an operation returns.
query = indigo.loadSmartsFromFile(
    os.path.join(root, "potassium-two-bonds.smarts")
)
source = query.json()
print("check: %s" % indigo.loadMolecule(source).check("valence"))


def calculate_cip(mol):
    indigo.setOption("json-saving-add-stereo-desc", True)


for name, operation in (
    ("aromatize", lambda mol: mol.aromatize()),
    ("dearomatize", lambda mol: mol.dearomatize()),
    ("layout", lambda mol: mol.layout()),
    ("clean2d", lambda mol: mol.clean2d()),
    ("calculate CIP", calculate_cip),
):
    mol = indigo.loadMolecule(source)
    operation(mol)
    returned = indigo.loadMolecule(mol.json())
    print("check after %s: %s" % (name, returned.check("valence")))
