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
indigo.setOption("ignore-stereochemistry-errors", True)
indigo.setOption("json-saving-pretty", True)
indigo.setOption("json-use-native-precision", True)
indigo.setOption("json-set-native-precision", 3)

ref = joinPathPy("ref/", __file__)
formats = joinPathPy("../formats/", __file__)
lib = indigo.loadMonomerLibraryFromFile(
    os.path.join(formats, "ref", "monomer_library.ket")
)


def with_expanded(document, numbers=None, selected=()):
    # A molecule with these monomers expanded, all of them by default, at the places they have collapsed.
    data = json.loads(document.json())
    for number, node in enumerate(data["root"]["nodes"]):
        monomer = data[node["$ref"]]
        monomer["expanded"] = numbers is None or number in numbers
        if number in selected:
            monomer["selected"] = True
    return indigo.loadMolecule(json.dumps(data))


def smiles(molecule):
    return molecule.expandedMonomersToAtoms().canonicalSmiles()


preset = indigo.loadHelm("RNA1{R(A)P}$$$$V2.0", lib)
peptide = indigo.loadHelm("PEPTIDE1{A.C.D.E.F}$$$$V2.0", lib)
ring = indigo.loadHelm(
    "RNA1{R(A)P.R(C)P.R(G)P}$RNA1,RNA1,9:R2-1:R1$$$V2.0", lib
)
duplex = indigo.loadKetDocumentFromFile(
    os.path.join(formats, "molecules/expand_monomers/rna_double.ket")
)

cases = [
    ("preset", preset, {}),
    ("duplex", duplex, {}),
    ("ring", ring, {}),
    ("selected", peptide, {"selected": [1, 2]}),
    ("some_collapsed", peptide, {"numbers": [0, 1]}),
]
for call in ["layout", "clean2d"]:
    print("*** %s of expanded monomers ***" % call)
    for name, document, options in cases:
        molecule = with_expanded(document, **options)
        before = smiles(molecule)
        getattr(molecule, call)()
        drawn = molecule.json()
        compare_diff(ref, "expanded_monomers/%s_%s.ket" % (call, name), drawn)
        print("same structure: %s" % (smiles(molecule) == before))
        getattr(molecule, call)()
        print("same drawing again: %s" % (molecule.json() == drawn))

print("*** Part of a molecule ***")

for call in ["layout", "clean2d"]:
    molecule = with_expanded(peptide)
    getattr(molecule.getSubmolecule([1, 2]), call)()
    compare_diff(
        ref, "expanded_monomers/%s_selected_part.ket" % call, molecule.json()
    )

print("*** Smart layout ***")

indigo.setOption("smart-layout", True)
molecule = with_expanded(preset)
molecule.layout()
compare_diff(ref, "expanded_monomers/layout_preset.ket", molecule.json())
