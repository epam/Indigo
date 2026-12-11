import os
import sys

sys.path.append(
    os.path.normpath(
        os.path.join(os.path.abspath(__file__), "..", "..", "..", "common")
    )
)
from common.util import compare_diff
from env_indigo import *  # noqa

SUBFOLDER = "sgroup"

indigo = Indigo()
indigo.setOption("molfile-saving-skip-date", True)
indigo.setOption("molfile-saving-mode", "2000")
indigo.setOption("json-saving-pretty", True)
indigo.setOption("json-use-native-precision", True)
indigo.setOption("json-set-native-precision", 3)

root = joinPathPy("molecules/" + SUBFOLDER, __file__)
ref_path = joinPathPy("ref/" + SUBFOLDER, __file__)

# two data S-groups with neither M  SAL nor M  SBL, as in the file of the
# issue
filename = "data-sgroups-without-atoms-v2000"
mol = indigo.loadMoleculeFromFile(os.path.join(root, filename + ".mol"))
print("data S-groups loaded: %d" % mol.countDataSGroups())

print("*** MOL and KET ***")
compare_diff(ref_path, filename + ".mol", mol.molfile())
compare_diff(ref_path, filename + ".ket", mol.json())
print("MOL of the KET read back")
compare_diff(
    ref_path, filename + "-ket.mol", indigo.loadMolecule(mol.json()).molfile()
)

print("*** A copy of the whole molecule ***")
print("the same after clone()")
compare_diff(ref_path, filename + ".mol", mol.clone().molfile())
print("the same after merge into an empty molecule")
merged = indigo.createMolecule()
merged.merge(mol)
compare_diff(ref_path, filename + ".mol", merged.molfile())

print("*** A copy of a part ***")
for component in mol.iterateComponents():
    print(
        "data S-groups of component %d: %d"
        % (component.index(), component.clone().countDataSGroups())
    )

print("*** A structure of one fragment ***")
# its only component covers every atom and is still a part
one_fragment = "data-sgroup-without-atoms-one-fragment-v2000"
mol = indigo.loadMoleculeFromFile(os.path.join(root, one_fragment + ".mol"))
compare_diff(ref_path, one_fragment + ".ket", mol.json())
round_trips = indigo.loadMolecule(indigo.loadMolecule(mol.json()).json())
print("after two KET round trips: %d" % round_trips.countDataSGroups())
component = mol.component(0).clone()
print("data S-groups of the component: %d" % component.countDataSGroups())

print("*** A reaction in KET ***")
# KET has no node for the data of a molecule of a reaction
rxn = indigo.createReaction()
rxn.addReactant(mol)
rxn.addProduct(
    indigo.loadMoleculeFromFile(os.path.join(root, filename + ".mol"))
)
ket = rxn.json()
print("data S-groups in the KET: %d" % ket.count('"type": "DAT"'))

print("*** A copy keeps the order of the S-groups ***")
# the data of the molecule comes first, before a repeating unit and a data
# S-group on atom 0
ordered = "data-of-molecule-before-other-sgroups-v2000"
mol = indigo.loadMoleculeFromFile(os.path.join(root, ordered + ".mol"))
compare_diff(ref_path, ordered + ".mol", mol.molfile())
print("the same after clone()")
compare_diff(ref_path, ordered + ".mol", mol.clone().molfile())
print("the same after merge into an empty molecule")
merged = indigo.createMolecule()
merged.merge(mol)
compare_diff(ref_path, ordered + ".mol", merged.molfile())
compare_diff(ref_path, ordered + ".ket", mol.json())
# the file gives its data S-groups no display record, and KET writes no
# display for such a value: read back, it is detached
print("MOL of the KET read back")
compare_diff(
    ref_path,
    ordered + "-ket.mol",
    indigo.loadMolecule(mol.json()).molfile(),
)
# a monomer makes the first component and no molecule node: the data goes to
# the first node there is, still before the data S-group on atom 1
after_monomer = "data-of-molecule-after-monomer-v3000"
path = os.path.join(root, after_monomer + ".mol")
compare_diff(
    ref_path, after_monomer + ".ket", indigo.loadMoleculeFromFile(path).json()
)
# a monomer bonded to atom 1 shares its component: the atoms left without the
# monomer make the first molecule node and take the data
bonded_monomer = "data-of-molecule-with-bonded-monomer-v3000"
path = os.path.join(root, bonded_monomer + ".mol")
compare_diff(
    ref_path, bonded_monomer + ".ket", indigo.loadMoleculeFromFile(path).json()
)

# each data S-group on one bond, M  SBL without M  SAL, as in the title of
# the issue
bonds_only = "data-sgroups-bonds-only-v2000"

print("*** Loaded with a monomer library ***")
lib = indigo.loadMonomerLibrary('{"root":{}}')
for name in [filename, bonds_only]:
    path = os.path.join(root, name + ".mol")
    compare_diff(
        ref_path, name + ".mol", indigo.loadMoleculeFromFile(path).molfile()
    )
    print("the same with the library")
    compare_diff(
        ref_path,
        name + ".mol",
        indigo.loadMoleculeWithLibFromFile(path, lib).molfile(),
    )


def print_data_sgroups(mol, what):
    values = [sgroup.data() for sgroup in mol.iterateDataSGroups()]
    print("%s: %s" % (what, ", ".join(values) or "none"))


def parents_of(sgroups):
    return ", ".join(str(sgroup.getSGroupParentId()) for sgroup in sgroups)


def bonds_of(sgroup):
    return ", ".join(
        "%s-%s" % (bond.source().symbol(), bond.destination().symbol())
        for bond in sgroup.iterateBonds()
    )


def crossing_bonds_written(mol):
    # the API gives no crossing bonds of a data S-group, V3000 writes them
    indigo.setOption("molfile-saving-mode", "3000")
    molfile = mol.molfile()
    indigo.setOption("molfile-saving-mode", "2000")
    found = [
        "(" + line.split("XBONDS=(")[1].split(")")[0] + ")"
        for line in molfile.split("\n")
        if "XBONDS=(" in line
    ]
    return ", ".join(found) or "none"


print("*** Atoms removed ***")
mol = indigo.loadMoleculeFromFile(os.path.join(root, filename + ".mol"))
mol.removeAtoms([0])
print_data_sgroups(mol, "without atoms, an atom removed")
mol = indigo.loadMoleculeFromFile(os.path.join(root, bonds_only + ".mol"))
mol.removeAtoms([7])
print_data_sgroups(mol, "on bonds, an atom of no data bond removed")
mol.removeAtoms([0])
print_data_sgroups(mol, "on bonds, an atom of the bond of 75 % removed")
# a data S-group without atoms in a unit on atoms 1 and 2 goes with the unit
mol = indigo.loadMoleculeFromFile(
    os.path.join(root, "data-without-atoms-with-parent-id.ket")
)
mol.removeAtoms([0])
print_data_sgroups(mol, "in a unit, atom 0 outside the unit removed")
mol.removeAtoms([1])
print_data_sgroups(mol, "in a unit, atom 1 of the unit removed")
mol.removeAtoms([2])
print_data_sgroups(mol, "in a unit, atom 2, the last of the unit, removed")
# a repeating unit without atoms holds no data of the molecule
mol = indigo.loadMoleculeFromFile(
    os.path.join(root, "repeating-unit-without-atoms-v2000.mol")
)
print("repeating units without atoms: %d" % mol.countRepeatingUnits())
print("after clone(): %d" % mol.clone().countRepeatingUnits())
mol.removeAtoms([0])
print("after an atom removed: %d" % mol.countRepeatingUnits())

print("*** Bonds removed ***")
mol = indigo.loadMoleculeFromFile(os.path.join(root, filename + ".mol"))
mol.getBond(0).remove()
print_data_sgroups(mol, "without atoms, a bond removed")
mol = indigo.loadMoleculeFromFile(os.path.join(root, bonds_only + ".mol"))
mol.getBond(0).remove()
print_data_sgroups(mol, "on bonds, a bond of no data S-group removed")
mol.getBond(1).remove()
print_data_sgroups(mol, "on bonds, the bond of 75 % removed")

print("*** A data S-group on a crossing bond only ***")
# XBONDS is no bond of a data S-group: it holds no data of the molecule
crossing = "data-sgroup-on-crossing-bond-only-v3000"
mol = indigo.loadMoleculeFromFile(os.path.join(root, crossing + ".mol"))
print("data S-groups loaded: %d" % mol.countDataSGroups())
print("after clone(): %d" % mol.clone().countDataSGroups())
mol.removeAtoms([2])
print("after an atom removed: %d" % mol.countDataSGroups())
# a removal of bonds keeps it while its crossing bond stays and drops it with
# that bond: it does not become data of the whole molecule
mol = indigo.loadMoleculeFromFile(os.path.join(root, crossing + ".mol"))
mol.getBond(1).remove()
print("after the other bond removed: %d" % mol.countDataSGroups())
mol.getBond(0).remove()
print("after its crossing bond removed: %d" % mol.countDataSGroups())

print("*** A crossing bond that does not exist ***")
# a malformed file: a data S-group on atoms 0 and 1 names bond 1-2 and a ninth
# bond, which the structure does not have, as its crossing bonds. A removal
# drops the missing bond and keeps the other while it stays
missing = "data-sgroup-on-missing-crossing-bond-v3000"
path = os.path.join(root, missing + ".mol")
mol = indigo.loadMoleculeFromFile(path)
mol.removeAtoms([3])
print("with atom 3 removed: %s" % crossing_bonds_written(mol))
mol = indigo.loadMoleculeFromFile(path)
mol.getBond(2).remove()
print("with bond 2 removed: %s" % crossing_bonds_written(mol))

print("*** A data S-group without atoms under one on a bond ***")
# the bond of its parent keeps it
under_bond = "data-under-data-on-bond-v3000"
path = os.path.join(root, under_bond + ".mol")
mol = indigo.loadMoleculeFromFile(path)
print_data_sgroups(mol, "loaded")
print_data_sgroups(mol.clone(), "after clone()")
print_data_sgroups(
    indigo.loadMoleculeWithLibFromFile(path, lib), "loaded with the library"
)
mol.getBond(1).remove()
print_data_sgroups(mol, "the other bond removed")
mol.getBond(0).remove()
print_data_sgroups(mol, "the bond of the parent removed")
mol = indigo.loadMoleculeFromFile(path)
mol.removeAtoms([0])
print_data_sgroups(mol, "an atom of the bond of the parent removed")

print("*** A group left behind passes on its children ***")
# a data S-group without atoms in a generic group on atom 2, which is in one
# on atoms 0, 1 and 2: without atom 2 the data S-group goes with the outer
# group, in a copy of atoms 0 and 1 as when atom 2 is removed
nested = "data-without-atoms-in-nested-groups-v3000"
mol = indigo.loadMoleculeFromFile(os.path.join(root, nested + ".mol"))
compare_diff(
    ref_path,
    nested + "-outer.mol",
    mol.getSubmolecule([0, 1]).clone().molfile(),
)
print("the same with atom 2 removed")
mol.removeAtoms([2])
compare_diff(ref_path, nested + "-outer.mol", mol.molfile())
mol = indigo.loadMoleculeFromFile(os.path.join(root, nested + ".mol"))
mol.getBond(0).remove()
mol.getBond(1).remove()
print_data_sgroups(mol, "both bonds removed, the groups keep their atoms")
# listed before the groups, the data S-group names the outer group by its
# number in a copy as after a removal
first = "data-without-atoms-listed-first-in-nested-groups-v3000"
mol = indigo.loadMoleculeFromFile(os.path.join(root, first + ".mol"))
copy = mol.getSubmolecule([0, 1]).clone()
print(
    "listed first, its parent in a copy: %s"
    % parents_of(copy.iterateDataSGroups())
)
mol.removeAtoms([2])
print(
    "listed first, its parent with atom 2 removed: %s"
    % parents_of(mol.iterateDataSGroups())
)

print("*** A group with atoms is left without its parent ***")
# generic groups on atoms 0, 1 and 2, each in the one before, and a data
# S-group without atoms in the group on atom 1: a copy of atoms 0 and 2
# leaves the group on atom 2 without a parent and passes the data S-group to
# the group on atom 0
left_behind = "parent-left-behind-v3000"
mol = indigo.loadMoleculeFromFile(os.path.join(root, left_behind + ".mol"))
compare_diff(
    ref_path,
    left_behind + "-copy.mol",
    mol.getSubmolecule([0, 2]).clone().molfile(),
)

print("*** A data S-group on a bond in nested groups ***")
# it goes with its bond, not with its parent: a copy without the bond does
# not take it, as removing the bond with its atoms does not keep it, and a
# copy of the bond leaves it without the parent that stays behind
on_bond = "data-on-bond-in-nested-groups-v3000"
path = os.path.join(root, on_bond + ".mol")
mol = indigo.loadMoleculeFromFile(path)
print_data_sgroups(
    mol.getSubmolecule([2, 3]).clone(), "a copy without its bond"
)
mol.removeAtoms([0, 1])
print_data_sgroups(mol, "its bond removed with atoms 0 and 1")
compare_diff(
    ref_path,
    on_bond + "-copy.mol",
    indigo.loadMoleculeFromFile(path).getSubmolecule([0, 1]).clone().molfile(),
)

print("*** Groups under data of the whole molecule ***")
# data of the whole molecule holds a data S-group without atoms and a generic
# group on atoms 0 and 1, which holds a data S-group on its crossing bond 1-2
# and a multiple group without atoms. The first data S-group goes with the data
# of the whole molecule, which a copy of the whole molecule and a removal of
# atoms or bonds keep. The others go with the generic group, and the crossing
# bond leaves the data S-group when it is removed
under_whole = "data-under-data-of-whole-molecule-v3000"
path = os.path.join(root, under_whole + ".mol")


def print_parents(mol, what):
    print(
        "%s: data %s, generic %s, multiple %s"
        % (
            what,
            parents_of(mol.iterateDataSGroups()),
            parents_of(mol.iterateGenericSGroups()),
            parents_of(mol.iterateMultipleGroups()),
        )
    )


print_data_sgroups(
    indigo.loadMoleculeWithLibFromFile(path, lib), "loaded with the library"
)
mol = indigo.loadMoleculeFromFile(path)
print("crossing bonds written when loaded: %s" % crossing_bonds_written(mol))
copy = mol.clone()
print_data_sgroups(copy, "after clone()")
print_parents(copy, "their parents after clone()")
mol.removeAtoms([2])
print_data_sgroups(mol, "atom 2 removed")
print_parents(mol, "their parents with atom 2 removed")
print(
    "crossing bonds written with atom 2 removed: %s"
    % crossing_bonds_written(mol)
)
mol = indigo.loadMoleculeFromFile(path)
mol.getBond(1).remove()
print_data_sgroups(mol, "bond 1 removed")
print(
    "crossing bonds written with bond 1 removed: %s"
    % crossing_bonds_written(mol)
)

print("*** Two ancestors removed at once ***")
# a generic group on atoms 0-2 holds one on atom 1, which holds one on atom
# 2, which holds a data S-group without atoms. Removing atoms 1 and 2 removes
# the two inner groups in one call: the outer one keeps the data S-group and
# becomes its parent
two_removed = "data-under-two-removed-groups-v3000"
mol = indigo.loadMoleculeFromFile(os.path.join(root, two_removed + ".mol"))
mol.removeAtoms([1, 2])
print_data_sgroups(mol, "atoms 1 and 2 removed")
print_parents(mol, "their parents")

print("*** A product of a reaction enumeration ***")
# each monomer holds data of its own, and the product is a copy of neither;
# data on a bond of a monomer goes with its bond
reaction = indigo.loadQueryReaction("[C:1][OH:2].[N:3]>>[C:1][N:3]")
monomers = indigo.createArray()
for smiles, value in [("CCO", "of the alcohol"), ("NC", "of the amine")]:
    monomer = indigo.loadMolecule(smiles)
    monomer.addDataSGroup([], [], "note", value)
    monomer.addDataSGroup([], [0], "note", "on the first bond " + value)
    row = indigo.createArray()
    row.arrayAdd(monomer)
    monomers.arrayAdd(row)
products = indigo.reactionProductEnumerate(reaction, monomers)
for item in products.iterateArray():
    for product in item.iterateProducts():
        print_data_sgroups(product, product.canonicalSmiles())
        for sgroup in product.iterateDataSGroups():
            print("%s: %s" % (sgroup.data(), bonds_of(sgroup)))

print("*** A cycle of parents ***")
# a malformed file: a repeating unit on atom 1 and a data S-group without
# atoms are each the parent of the other. No chain of parents ends, so none
# keeps the data S-group: a copy and a removal of atoms drop it, and the cycle
# with it
cycle = "unit-in-cycle-of-parents-v3000"
mol = indigo.loadMoleculeFromFile(os.path.join(root, cycle + ".mol"))
print("data S-groups loaded: %d" % mol.countDataSGroups())
print("after clone(): %d" % mol.clone().countDataSGroups())
mol.removeAtoms([3])
print("after an atom removed: %d" % mol.countDataSGroups())
# generic groups on atoms 0 and 1 are each the parent of the other, and the
# one on atom 2 is in the group on atom 1: without atom 1 it goes into the
# group on atom 0, as when the groups are removed one at a time
under_cycle = "generic-under-cycle-of-parents-v3000"
mol = indigo.loadMoleculeFromFile(os.path.join(root, under_cycle + ".mol"))
mol.removeAtoms([1])
print_parents(mol, "the group under the cycle with atom 1 removed")

print("*** A picture shows none of them ***")
# neither where they stand nor, attached to no atom, over the structure
renderer = IndigoRenderer(indigo)
indigo.setOption("render-output-format", "png")


def picture(structure):
    return "".join(chr(b & 0xFF) for b in renderer.renderToBuffer(structure))


mol = indigo.loadMoleculeFromFile(os.path.join(root, filename + ".mol"))
drawn = picture(mol)
for sgroup in [sgroup for sgroup in mol.iterateDataSGroups()]:
    sgroup.remove()
bare = picture(mol)
print("detached ones: %s" % ("not drawn" if drawn == bare else "drawn"))
mol.addDataSGroup([], [], "note", "attached")
print(
    "an attached one: %s" % ("not drawn" if picture(mol) == bare else "drawn")
)
# attached and without atoms, a data S-group in a generic group or under one
# on a bond has no atom to stand next to
for name, data in ((nested, "inner"), (under_bond, "under the bond data")):
    mol = indigo.loadMoleculeFromFile(os.path.join(root, name + ".mol"))
    drawn = picture(mol)
    for sgroup in [sgroup for sgroup in mol.iterateDataSGroups()]:
        if sgroup.data() == data:
            sgroup.remove()
    print(
        "'%s': %s" % (data, "not drawn" if picture(mol) == drawn else "drawn")
    )
# detached and without atoms, the data S-groups A and B of generic groups
# stand where the file places them, also once the picture has collapsed the
# multiple group of the structure, which removes atoms
mol = indigo.loadMoleculeFromFile(
    joinPathPy("molecules/indsp-144-non-stoichio_test1.mol", __file__)
)
drawn = picture(mol)
for sgroup in [sgroup for sgroup in mol.iterateDataSGroups()]:
    if sgroup.data() in ("A", "B"):
        sgroup.remove()
print(
    "detached ones in generic groups: %s"
    % ("drawn" if picture(mol) != drawn else "not drawn")
)
# a unit in a cycle of parents with a data S-group without atoms, which has a
# parent and is no data of the whole molecule
mol = indigo.loadMoleculeFromFile(os.path.join(root, cycle + ".mol"))
drawn = picture(mol)
sgroups = [sgroup for sgroup in mol.iterateDataSGroups()]
sgroups += [sgroup for sgroup in mol.iterateRepeatingUnits()]
for sgroup in sgroups:
    sgroup.remove()
print(
    "a unit in a cycle of parents: %s"
    % ("drawn" if picture(mol) != drawn else "not drawn")
)
# the groups under data of the whole molecule: their data S-group without
# atoms stands between atoms 0 and 1, goes with the data of the whole molecule
# and is not drawn either. The generic group is drawn as when that data is
# removed, and the data S-group on its crossing bond, attached and with no
# atoms or bonds of its own, is not drawn in either picture
mol = indigo.loadMoleculeFromFile(os.path.join(root, under_whole + ".mol"))
drawn = picture(mol)
for sgroup in [sgroup for sgroup in mol.iterateDataSGroups()]:
    if sgroup.data() == "of the molecule":
        sgroup.remove()
print(
    "the groups under the data of the whole molecule: %s"
    % ("as without it" if picture(mol) == drawn else "changed")
)
