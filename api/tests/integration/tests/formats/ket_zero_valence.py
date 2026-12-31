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
indigo.setOption("json-saving-pretty", True)
indigo.setOption("json-use-native-precision", True)
indigo.setOption("json-set-native-precision", 3)
indigo.setOption("molfile-saving-skip-date", True)

print("*** KET of an atom with an explicit valence of zero ***")

root = joinPathPy("molecules/ket_zero_valence/", __file__)
ref_path = joinPathPy("ref/ket_zero_valence/", __file__)


def hydrogens(atom):
    try:
        return str(atom.countImplicitHydrogens())
    except IndigoException as e:
        return getIndigoExceptionText(e)


# Two bonds are too many for the valence, so the carbon has no hydrogen count: it
# must not turn into an ordinary CH2 on the way through KET. The carbon is
# selected and has no hydrogens to draw: the structure comes back as it was.
mol = indigo.loadMoleculeFromFile(os.path.join(root, "ring-carbon.ket"))
print("ring carbon: %s" % hydrogens(mol.getAtom(0)))
compare_diff(ref_path, "ring-carbon-saved.ket", mol.json())
mol = indigo.loadMolecule(mol.json())
print("ring carbon reloaded: %s" % hydrogens(mol.getAtom(0)))
mol.foldUnfoldHydrogens()
print("ring carbon with explicit hydrogens:")
compare_diff(ref_path, "ring-carbon-saved.ket", mol.json())

query = indigo.loadSmartsFromFile(os.path.join(root, "ring-carbon.smarts"))
compare_diff(ref_path, "ring-carbon-query-saved.ket", query.json())
query = indigo.loadQueryMolecule(query.json())
print("ring carbon of a query reloaded:")
compare_diff(ref_path, "ring-carbon-query-saved.ket", query.json())

# Bare metals of a reaction, VAL=-1 in V3000 and 15 in V2000: they must not turn
# into hydrides on the way through KET, whatever the valence mode is.
for mode in ("default", "biovia-2009", "biovia-2017"):
    indigo.setOption("valence-mode", mode)
    print("valence mode: %s" % mode)
    rxn = indigo.loadReactionFromFile(os.path.join(root, "bare-metals.rxn"))
    saved = rxn.json()
    compare_diff(ref_path, "bare-metals-saved.ket", saved)
    rxn = indigo.loadReaction(saved)
    for mol in rxn.iterateMolecules():
        print("bare metal reloaded: %s" % mol.grossFormula())
    for version in ("2000", "3000"):
        indigo.setOption("molfile-saving-mode", version)
        compare_diff(
            ref_path, "bare-metals-from-ket-%s.rxn" % version, rxn.rxnfile()
        )
indigo.setOption("valence-mode", "default")

# In V3000 the valence of zero is VAL=-1, and VAL=0 is no valence at all.
mol = indigo.loadMoleculeFromFile(os.path.join(root, "default-and-zero.mol"))
compare_diff(ref_path, "default-and-zero-saved.ket", mol.json())
print(
    "VAL=0 and VAL=-1: %s" % [hydrogens(atom) for atom in mol.iterateAtoms()]
)

# An unusual valence that is cleared leaves no valence, not one of zero.
indigo.setOption("standardize-clear-unusual-valences", True)
mol = indigo.loadMoleculeFromFile(os.path.join(root, "unusual-valences.smi"))
mol.standardize()
compare_diff(ref_path, "unusual-valences-cleared.ket", mol.json())
print("unusual valences cleared: %s" % mol.smiles())
