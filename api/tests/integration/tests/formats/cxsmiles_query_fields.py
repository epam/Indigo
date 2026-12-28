import os
import sys

sys.path.append(
    os.path.normpath(
        os.path.join(os.path.abspath(__file__), "..", "..", "..", "common")
    )
)
from common.util import compare_diff
from env_indigo import *  # noqa

SUBFOLDER = "cxsmiles_query_fields"

indigo = Indigo()

root = joinPathPy("molecules/" + SUBFOLDER, __file__)
ref_path = joinPathPy("ref/" + SUBFOLDER, __file__)


def load_query(name):
    return indigo.loadQueryMoleculeFromFile(os.path.join(root, name + ".smi"))


print("*** Ring bonds, unsaturation, substitution stay on their atoms ***")
for name in [
    # the nitrogen is the last atom of the file and the third one of the
    # saved string, the ring carbons with a condition move as well
    "fields-on-aniline",
    # the same atoms, and the fields come after the fragment of an R-group
    "fields-on-aniline-with-rgroup",
]:
    saved = load_query(name).smiles()
    compare_diff(ref_path, name + ".smi", saved)
    loaded_back = indigo.loadQueryMolecule(saved)
    compare_diff(ref_path, name + "-loaded-back.sma", loaded_back.smarts())

print("*** Atoms are numbered in the saved string, not in the query ***")
# as drawn on the nitrogen, none on the carbon next to it; the first component,
# hexane, is removed, so the atoms of the query are numbered from 6
query = load_query("fields-after-removed-component")
query.removeAtoms([0, 1, 2, 3, 4, 5])
compare_diff(ref_path, "fields-after-removed-component.smi", query.smiles())

print("*** The number of an atom the query does not have is skipped ***")
# Indigo before 1.52 wrote such numbers in rb, u and s for a query some of
# whose atoms were removed; every field names a missing atom and then one the
# query has
compare_diff(
    ref_path,
    "fields-on-missing-atoms.smi",
    load_query("fields-on-missing-atoms").smiles(),
)

print("*** The fields of a query are rejected in a molecule ***")
for name in [
    "rejected-ring-bonds-in-molecule",
    "rejected-unsaturation-in-molecule",
    "rejected-substitution-in-molecule",
]:
    try:
        indigo.loadMoleculeFromFile(os.path.join(root, name + ".smi"))
        print("%s: loaded" % name)
    except IndigoException as e:
        print("%s: %s" % (name, getIndigoExceptionText(e)))
