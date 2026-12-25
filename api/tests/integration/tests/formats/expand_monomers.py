import json
import os
import sys

sys.path.append(
    os.path.normpath(
        os.path.join(os.path.abspath(__file__), "..", "..", "..", "common")
    )
)
from common.util import compare_diff
from env_indigo import (  # noqa
    Indigo,
    IndigoException,
    getIndigoExceptionText,
    joinPathPy,
)

indigo = Indigo()
indigo.setOption("ignore-stereochemistry-errors", True)
indigo.setOption("json-saving-pretty", True)
indigo.setOption("json-use-native-precision", True)
indigo.setOption("molfile-saving-skip-date", True)

root = joinPathPy("molecules/", __file__)
ref = joinPathPy("ref/", __file__)
lib = indigo.loadMonomerLibraryFromFile(
    os.path.join(ref, "monomer_library.ket")
)


def expand_selected(document, numbers):
    # Expands the monomers with these numbers, or all that are left when there are no numbers.
    data = json.loads(document.json())
    for number, node in enumerate(data["root"]["nodes"]):
        monomer = data[node["$ref"]]
        monomer["selected"] = number in numbers
    result = indigo.loadKetDocument(json.dumps(data))
    result.expandMonomers()
    return result


print("*** Expand monomers ***")

files = [
    "expand_monomers",
    "expand_monomers_no_selection",
    "expand_monomers/monomer_group_templates",
    "expand_monomers/peptides_ring",
    "expand_monomers/rna",
    "expand_monomers/rna_double",
    "expand_monomers/rna_ring",
]

for filename in files:
    mol = indigo.loadKetDocumentFromFile(os.path.join(root, filename + ".ket"))
    try:
        mol.expandMonomers()
    except IndigoException as e:
        print("Test %s failed: %s" % (filename, getIndigoExceptionText(e)))
        continue
    except Exception as e:
        print("Test %s failed: %s" % (filename, e))
        continue
    ket = mol.json()
    compare_diff(ref, filename + ".ket", ket)

indigo.setOption("json-set-native-precision", 3)

print("*** Expand monomers in steps ***")

peptide = "PEPTIDE1{A.C.D.E.F.G.H.I.K.L}$$$$V2.0"
rna_ring = "RNA1{R(A)P.R(C)P.R(G)P}$RNA1,RNA1,9:R2-1:R1$$$V2.0"
disulfide = "PEPTIDE1{A.C.A.A.C.G.G}$PEPTIDE1,PEPTIDE1,2:R3-5:R3$$$V2.0"
duplex = indigo.loadKetDocumentFromFile(
    os.path.join(root, "expand_monomers/rna_double.ket")
)
upper_strand = range(17)
steps = [
    ("peptide", indigo.loadHelm(peptide, lib), [[0, 3, 6, 9], []]),
    ("peptide", indigo.loadHelm(peptide, lib), [[2], [0], [1], []]),
    ("peptide_selected", indigo.loadHelm(peptide, lib), [[0, 3], [1]]),
    ("rna_ring", indigo.loadHelm(rna_ring, lib), [[0, 3, 6], []]),
    ("disulfide", indigo.loadHelm(disulfide, lib), [[1, 3], []]),
    ("duplex", duplex, [upper_strand, []]),
]
for name, document, selections in steps:
    for selection in selections:
        document = expand_selected(document, selection)
    compare_diff(ref, "expand_monomers/steps_%s.ket" % name, document.json())

print("*** Presets with a crowded sugar ***")

for sugar in ["UNA", "bnoe2r", "moe3an", "trina1"]:
    document = indigo.loadHelm("RNA1{[%s](A)P.R(C)P}$$$$V2.0" % sugar, lib)
    document.expandMonomers()
    compare_diff(ref, "expand_monomers/preset_%s.ket" % sugar, document.json())

print("*** Rings of mixed links ***")

rings = {
    "head_to_head": "PEPTIDE1{A.C.D}|PEPTIDE2{E.F.G}"
    "$PEPTIDE1,PEPTIDE2,1:R1-1:R1|PEPTIDE1,PEPTIDE2,3:R2-3:R2$$$V2.0",
    "disulfide_bulky": "PEPTIDE1{C.W.W.C}"
    "$PEPTIDE1,PEPTIDE1,1:R3-4:R3$$$V2.0",
}
for name in sorted(rings):
    document = indigo.loadHelm(rings[name], lib)
    document.expandMonomers()
    compare_diff(ref, "expand_monomers/ring_%s.ket" % name, document.json())

print("*** Molecule of an expanded document ***")

for filename in ["1822-peptide", "macro/sa-mono"]:
    document = indigo.loadKetDocumentFromFile(
        os.path.join(root, filename + ".ket")
    )
    document.molfile()
    document.layout()
    document.expandMonomers()
    name = "expand_monomers/%s.mol" % os.path.basename(filename)
    compare_diff(ref, name, document.molfile())
    compare_diff(ref, name, indigo.loadKetDocument(document.json()).molfile())

print("*** Molecule objects ***")

for filename in ["expand_monomers", "expand_monomers/rna", "mon_long_id"]:
    molecule = indigo.loadMoleculeFromFile(
        os.path.join(root, filename + ".ket")
    )
    molecule.expandMonomers()
    name = "expand_monomers/molecule_%s.ket" % os.path.basename(filename)
    compare_diff(ref, name, molecule.json())

mixture = "RNA1{R(A:10+G:30)P.R(C)P}$$$$V2.0"
molecule = indigo.loadMolecule(indigo.loadHelm(mixture, lib).json())
molecule.expandMonomers()
compare_diff(ref, "expand_monomers/molecule_mixture.ket", molecule.json())

preset = indigo.loadHelm("RNA1{R(A)P}$$$$V2.0", lib).molfile()
from_molfile = indigo.loadMolecule(preset)
from_molfile.expandMonomers()
compare_diff(ref, "expand_monomers/molecule_v3000.ket", from_molfile.json())

for loader in [indigo.loadMolecule, indigo.loadQueryMolecule]:
    benzene = loader("c1ccccc1")
    benzene.expandMonomers()
    print(benzene.smiles())

print("*** Not a molecule ***")

try:
    indigo.createReaction().expandMonomers()
    print("expanded")
except IndigoException as e:
    print(getIndigoExceptionText(e))
