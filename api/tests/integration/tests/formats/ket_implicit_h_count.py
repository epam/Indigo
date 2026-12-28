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
# the count, with a radical or an explicit valence it does not. An explicit valence
# that the count contradicts is kept.
for filename in (
    "ring-carbon-h-count",
    "ring-carbon-radical",
    "ring-carbon-valence",
    "ring-carbon-valence-against-h-count",
):
    mol = indigo.loadMoleculeFromFile(os.path.join(root, filename + ".ket"))
    ref_name = filename + "-saved.ket"
    saved = mol.json()
    compare_diff(ref_path, ref_name, saved)
    print("%s reloaded:" % filename)
    compare_diff(ref_path, ref_name, indigo.loadMolecule(saved).json())


def through_ket(mol):
    return indigo.loadMolecule(mol.json())


# The valence model marks no explicit valence for these atoms but carbon; an atom
# read without its zero count is a hydride.
mol = indigo.loadMoleculeFromFile(os.path.join(root, "bare-atoms.smi"))
compare_diff(ref_path, "bare-atoms-saved.ket", mol.json())
print("bare atoms: %s" % mol.grossFormula())
print("bare atoms reloaded: %s" % through_ket(mol).grossFormula())

# Ketcher sends a KET and reads a KET back for each of the two operations.
mol = indigo.loadMoleculeFromFile(
    os.path.join(root, "benzene-atom-without-hydrogen.ket")
)
print("benzene atom without hydrogen: %s" % mol.grossFormula())
mol.aromatize()
mol = through_ket(mol)
print("aromatized and reloaded: %s" % mol.grossFormula())
mol.dearomatize()
mol = through_ket(mol)
print("dearomatized and reloaded: %s" % mol.grossFormula())

# A bracket SMILES atom sets a count for an R-site and a pseudoatom as well, which
# have none to write.
mol = indigo.loadMoleculeFromFile(
    os.path.join(root, "r-sites-and-pseudoatoms.smi")
)
compare_diff(ref_path, "r-sites-and-pseudoatoms-saved.ket", mol.json())
rxn = indigo.loadReactionFromFile(os.path.join(root, "r-sites-reaction.smi"))
compare_diff(ref_path, "r-sites-reaction-saved.ket", rxn.json())
