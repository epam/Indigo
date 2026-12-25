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
indigo.setOption("molfile-saving-skip-date", True)

molecules_path = joinPathPy("molecules/sgroups/", __file__)
ref_path = joinPathPy("ref/", __file__)


def load(filename):
    return indigo.loadMoleculeFromFile(os.path.join(molecules_path, filename))


def compare_molfile(name, mol):
    compare_diff(ref_path, "sgroups/" + name + ".mol", mol.molfile())


print("*** Loaded brackets stay while their atoms stay ***")
# The copolymer keeps its brackets though its repeating units get new ones
mol = load("nested-brackets-from-file.mol")
compare_molfile("nested-brackets-from-file", mol)

# Indices 3 to 6, atoms 4 to 7 in the file: the second repeating unit and
# its `*` ends, a crooked chain. The first unit gets a new pair on load: the
# label of its atom reaches the right bracket of the file
mol = load("brackets-from-file.mol")
compare_molfile("brackets-from-file", mol)
mol.getSubmolecule([3, 4, 5, 6]).layout()
compare_molfile("brackets-from-file-layout-selection", mol)

mol = load("brackets-from-file.mol")
mol.getSubmolecule([3, 4, 5, 6]).clean2d()
compare_molfile("brackets-from-file-clean2d-selection", mol)

mol = load("brackets-from-file.mol")
mol.clean2d()
compare_molfile("brackets-from-file-clean2d", mol)

print("*** Bracketed groups without brackets get them on load and layout ***")
# A second layout() keeps the brackets of the first one; the ticket-* files
# are the structures of the pictures in the ticket
files = [
    "copolymer-without-brackets",
    "formulation-without-brackets",
    "mixture-without-brackets",
    "sru-without-brackets",
    "ticket-nested-copolymer",
    "ticket-single-sru",
    "zero-brackets",
]
files.sort()
for filename in files:
    mol = load(filename + ".mol")
    compare_molfile(filename, mol)
    mol.layout()
    compare_molfile(filename + "-layout", mol)
    mol.layout()
    compare_molfile(filename + "-layout", mol)

mol = load("copolymer.ket")
compare_molfile("copolymer-from-ket", mol)

# An explicit valence past the label table adds nothing to the label box
mol = load("sru-valence-out-of-range.mol")
compare_molfile("sru-valence-out-of-range", mol)

print("*** Brackets by the bond length of the file, then of layout() ***")
mol = load("nested-units-long-bonds.mol")
compare_molfile("nested-units-long-bonds", mol)
mol.layout()
compare_molfile("nested-units-long-bonds-layout", mol)

# Without the atoms that a multiple group repeats, every bond counts
mol = load("unit-in-multiple-group-without-originals.mol")
compare_molfile("unit-in-multiple-group-without-originals", mol)

print("*** Zero-length brackets are not written ***")
indigo.setOption("molfile-saving-mode", "3000")
compare_molfile("zero-brackets-v3000", load("zero-brackets.mol"))
indigo.setOption("molfile-saving-mode", "auto")
# The real bracket next to a zero-length one is written; a bracketed group
# gets a new pair in place of both
for mode in ("2000", "3000"):
    indigo.setOption("molfile-saving-mode", mode)
    compare_molfile(
        "gen-sup-zero-next-to-real-v" + mode,
        load("gen-sup-zero-next-to-real.mol"),
    )
indigo.setOption("molfile-saving-mode", "auto")

print("*** The mock-up structures, as loaded and after layout() ***")
mockups = [
    "f01-sru-straight",
    "f02-sru-zigzag",
    "f03-sru-steep",
    "f04-polystyrene",
    "f05-issue-1969",
    "f06-block-copolymer",
    "f07-mixture",
    "f08-sru-vertical",
    "f09-sru-branching",
    "f10-sru-adjacent-sides",
    "f11-copolymer-in-mixture",
    "f12-mixture-close",
    "f13-repeat-pattern",
    "f14-three-on-one-bond",
]
for filename in mockups:
    mol = load(filename + ".mol")
    compare_molfile(filename, mol)
    mol.layout()
    compare_molfile(filename + "-layout", mol)

print(
    "*** Labels are measured at the font size and label mode of the options ***"
)
indigo.setOption("render-font-size", 80.0)
mol = load("f05-issue-1969.mol")
mol.layout()
compare_molfile("f05-issue-1969-layout-font-80", mol)
indigo.setOption("render-font-size", -1.0)

indigo.setOption("render-label-mode", "all")
mol = load("f05-issue-1969.mol")
mol.layout()
compare_molfile("f05-issue-1969-layout-label-mode-all", mol)
# The fragments of R-groups are laid out with the same options
mol = load("rgroup-fragment-sru.mol")
mol.layout()
compare_molfile("rgroup-fragment-sru-layout-label-mode-all", mol)
rxn = indigo.loadReactionFromFile(
    os.path.join(molecules_path, "sru-reaction.rxn")
)
rxn.layout()
compare_diff(
    ref_path, "sgroups/sru-reaction-layout-label-mode-all.rxn", rxn.rxnfile()
)
indigo.setOption("render-label-mode", "terminal-hetero")

print(
    "*** A reaction or a pathway layout places the brackets it moves anew ***"
)
rxn = indigo.loadReactionFromFile(
    os.path.join(molecules_path, "sru-reaction.rxn")
)
rxn.layout()
compare_diff(ref_path, "sgroups/sru-reaction-layout.rxn", rxn.rxnfile())

# With the molecules kept as drawn, the layout still scales them to the
# default bond length, and the brackets follow the rules at the new scale
indigo.setOption("layout-preserve-existing", True)
for filename in ["sru-reaction", "sru-reaction-scaled"]:
    rxn = indigo.loadReactionFromFile(
        os.path.join(molecules_path, filename + ".rxn")
    )
    rxn.layout()
    compare_diff(
        ref_path, "sgroups/" + filename + "-layout-preserve.rxn", rxn.rxnfile()
    )
indigo.setOption("layout-preserve-existing", False)

pathway = indigo.loadReactionFromFile(
    os.path.join(molecules_path, "sru-pathway.rdf")
)
buffer = indigo.writeBuffer()
saver = indigo.createSaver(buffer, "rdf")
for reaction in pathway.iterateReactions():
    saver.append(reaction.clone())
saver.close()
compare_diff(ref_path, "sgroups/sru-pathway.rdf", buffer.toString())
