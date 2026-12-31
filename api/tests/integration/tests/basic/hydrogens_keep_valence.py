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

print("*** Explicit hydrogens leave the valence of an atom as it was set ***")

root = joinPathPy("molecules/hydrogens_keep_valence/", __file__)
ref_path = joinPathPy("ref/hydrogens_keep_valence/", __file__)

# The atoms with a charge or a radical get their hydrogens back as a count: a reader may
# take the charge and the radical off a valence. The last three have a hydrogen count:
# they get it back, and no radical for it.
STRUCTURES = (
    "unusual-valences.ket",
    "carbon-valence-6.mol",
    "isolated-atoms.ket",
    "selected-ring-carbon.ket",
    "selected-ring-germanium.ket",
    "selected-sulfur.ket",
    "sulfur-valence-5.smarts",
    "fluorine-valence-8.smarts",
    "carbons-and-any-atom.ket",
    "reaction.ket",
    "sulfur-five-hydrogens.smi",
    "charged-and-radical-atoms.smi",
    "carbon-with-hydrogen-count.ket",
    "fewer-hydrogens.ket",
    "valence-against-hydrogen-count.ket",
)
LOADERS = {
    "carbons-and-any-atom.ket": "loadQueryMolecule",
    "reaction.ket": "loadReaction",
}
KETCHER_OPTIONS = {
    "ignore-stereochemistry-errors": True,
    "smart-layout": True,
    "ignore-no-chiral-flag": False,
    "aromatize-skip-superatoms": True,
}


def load(indigo, name, data):
    return getattr(indigo, LOADERS.get(name, "loadMolecule"))(data)


def source_ket(indigo, name):
    with open(os.path.join(root, name)) as source:
        data = source.read()
    if name.endswith(".smarts"):
        return indigo.loadSmarts(data.strip()).json()
    return load(indigo, name, data).json()


def describe(ket):
    """The heavy atoms with what the KET says of their valence. The places of the
    hydrogens are the matter of the layout."""
    lines = []
    molecules = json.loads(ket)
    for name in sorted(key for key in molecules if key.startswith("mol")):
        atoms = molecules[name]["atoms"]
        bonds = molecules[name].get("bonds", [])
        for i, atom in enumerate(atoms):
            if atom["label"] == "H":
                continue
            neighbours = [
                atoms[end if begin == i else begin]["label"]
                for begin, end in (bond["atoms"] for bond in bonds)
                if i in (begin, end)
            ]
            line = "  %s: %d H" % (atom["label"], neighbours.count("H"))
            for key in ("explicitValence", "implicitHCount", "radical"):
                if key in atom:
                    line += ", %s %d" % (key, atom[key])
            lines.append(line)
    return "\n".join(lines)


for title, options in (
    ("default options", {}),
    ("options of Ketcher", KETCHER_OPTIONS),
):
    indigo = Indigo()
    indigo.setOption("json-saving-pretty", True)
    indigo.setOption("json-use-native-precision", True)
    indigo.setOption("json-set-native-precision", 3)
    for option in sorted(options):
        indigo.setOption(option, options[option])

    for name in STRUCTURES:
        print("%s, %s" % (name, title))
        ref_name = name.replace(".", "-") + "-folded.ket"
        source = source_ket(indigo, name)

        # Ketcher sends a KET and reads a KET back for each of the two steps.
        mol = load(indigo, name, source)
        mol.foldUnfoldHydrogens()
        unfolded = mol.json()
        print(describe(unfolded))
        mol = load(indigo, name, unfolded)
        mol.foldUnfoldHydrogens()
        compare_diff(ref_path, ref_name, mol.json())

        # Both steps on the same molecule.
        mol = load(indigo, name, source)
        mol.unfoldHydrogens()
        mol.foldHydrogens()
        compare_diff(ref_path, ref_name, mol.json())
