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
indigo.setOption("molfile-saving-mode", "3000")
indigo.setOption("molfile-saving-skip-date", True)
indigo.setOption("json-saving-pretty", True)
indigo.setOption("json-use-native-precision", True)
indigo.setOption("json-set-native-precision", 3)

root = joinPathPy("molecules/" + SUBFOLDER, __file__)
reactions_root = joinPathPy("reactions/" + SUBFOLDER, __file__)
ref_path = joinPathPy("ref/" + SUBFOLDER, __file__)


def load(filename, extension=".cdxml"):
    return indigo.loadMoleculeFromFile(
        os.path.join(root, filename + extension)
    )


def load_reaction(filename, extension=".cdxml"):
    return indigo.loadReactionFromFile(
        os.path.join(reactions_root, filename + extension)
    )


def compare_molfiles(filenames):
    for filename in filenames:
        molfile = load(filename).molfile()
        compare_diff(ref_path, filename + "-cdxml.mol", molfile)


def print_load_errors(filenames, extension, load_file=load):
    for filename in filenames:
        try:
            load_file(filename, extension)
            print("%s%s: loaded" % (filename, extension))
        except IndigoException as e:
            print(
                "%s%s: %s" % (filename, extension, getIndigoExceptionText(e))
            )


print("*** Type, subtype, label, repeat pattern, component order ***")
compare_molfiles(
    [
        # a group for every BracketUsage of a repeating unit, a copolymer, a
        # component, a mixture and a formulation
        "bracket-usages",
        # repeating units without SRULabel and with it, with every
        # PolymerRepeatPattern; a copolymer without the property and with it
        "unit-labels-and-patterns",
        # components with ComponentOrder 2, 0 and without the property
        "component-orders",
    ]
)

print("*** Crossing bonds, nested groups ***")
compare_molfiles(
    [
        # a repeating unit with a crossingbond in each bracketattachment
        "unit-crossing-bonds",
        # two repeating units in a copolymer, a unit in a unit, components
        # in a mixture and in a formulation
        "nested-groups",
    ]
)

print("*** Brackets and their style from bracket graphics ***")
compare_molfiles(
    [
        # repeating units with two single brackets (Square, Round, Curly),
        # with one pair graphic (SquarePair, RoundPair, CurlyPair, without
        # BracketType) and with a single bracket on one side only
        "bracket-graphics",
        # BracketUsage and PolymerRepeatPattern only on the bracket graphic;
        # on the group and on the graphic, where those of the group are taken;
        # a BracketUsage outside the list on the graphic, which is skipped
        "usage-on-graphic",
    ]
)

print("*** Groups in the fragments of R-groups ***")
compare_molfiles(
    [
        # a document with a BoundingBox: a repeating unit in the fragment of
        # each of two R-groups, the brackets of one on the page and of the
        # other inside its fragment; a group that names no atom of the file,
        # which gives no S-group; a mixture that names an atom of a fragment
        # and atoms of the molecule, which keeps it
        "units-in-rgroup-fragments",
    ]
)

print("*** A reaction: one S-group for every bracketedgroup ***")
for filename in [
    # a repeating unit with a crossingbond in each of its two
    # bracketattachments
    "unit-two-crossing-bonds",
    # a repeating unit with bracket graphics and a unit nested in it
    "nested-units",
    # bracket graphics inside other elements: in the group that is the
    # reactant, and for the product one in a group and one in a fragment
    # that are outside the step
    "unit-brackets-in-groups",
    # groups without BracketedObjectIDs, which give no S-group: the molecule
    # of a repeating unit is found by the inner atoms of its crossing bonds,
    # the one of a mixture by the atom of the component nested in it
    "groups-without-object-ids",
]:
    reaction = load_reaction(filename)
    compare_diff(ref_path, filename + "-cdxml.rxn", reaction.rxnfile())

print("*** Binary CDX: the same content as the CDXML file ***")
for filename in [
    "bracket-usages",
    "unit-labels-and-patterns",
    "component-orders",
    "unit-crossing-bonds",
    "nested-groups",
    "bracket-graphics",
    "usage-on-graphic",
]:
    # the file is the CDXML one written in binary, so the reference is the
    # one of the CDXML file
    molfile = load(filename, ".cdx").molfile()
    compare_diff(ref_path, filename + "-cdxml.mol", molfile)

print("*** Binary CDX of ChemDraw ***")
for filename in [
    # a repeating unit y with round slanted brackets and a repeating unit n
    # nested in it
    "chemdraw-nested-units",
    # the same file with PolymerRepeatPattern head-to-head added to the
    # outer unit
    "chemdraw-nested-units-head-to-head",
]:
    compare_diff(
        ref_path, filename + "-cdx.mol", load(filename, ".cdx").molfile()
    )

EXPORTED = [
    # a formulation of two numbered components, in one of them a copolymer
    # of two repeating units with crossing bonds
    "formulation-words-v3000.mol",
    # a mixture of two components on two fragments
    "mixture-of-two-components-v3000.mol",
    # every subtype of a copolymer and every repeat pattern
    "sgroup-words-v3000.mol",
    # a repeating unit with round brackets and a copolymer with square ones,
    # both with brackets of their own
    "bracket-styles-v3000.mol",
    # a copolymer and two repeating units, nested by their atoms
    "copolymer-without-parent-ids.ket",
    # groups over the atoms of two fragments
    "formulation-over-two-fragments.ket",
    "mixture-over-two-fragments.ket",
    # a repeating unit whose file lists no crossing bonds; one of its two
    # crossing bonds crosses no bracket
    "sru-without-bonds.ket",
    # a repeating unit with a crossing bond to an atom of a superatom
    "unit-next-to-superatom-v3000.mol",
    # a copolymer without a subtype, in it a repeating unit with a subtype,
    # which CDX has no usage for
    "subtype-on-unit-not-on-copolymer-v3000.mol",
    # a copolymer with a repeating unit in the molecule and in a fragment of
    # an R-group
    "rgroup-fragment-without-parent-ids.ket",
]

print("*** Export to CDXML ***")
for filename in EXPORTED:
    molecule = indigo.loadMoleculeFromFile(os.path.join(root, filename))
    reference = os.path.splitext(filename)[0] + ".cdxml"
    compare_diff(ref_path, reference, molecule.cdxml())

print("*** Export to binary CDX ***")
for filename in EXPORTED:
    molecule = indigo.loadMoleculeFromFile(os.path.join(root, filename))
    reference = os.path.splitext(filename)[0] + ".b64cdx"
    compare_diff(ref_path, reference, molecule.b64cdx())

print("*** Round trips through CDXML and binary CDX ***")
for filename in EXPORTED:
    molecule = indigo.loadMoleculeFromFile(os.path.join(root, filename))
    name, extension = os.path.splitext(filename)
    for suffix, exported in [
        ("-from-cdxml", molecule.cdxml()),
        ("-from-cdx", molecule.b64cdx()),
    ]:
        returned = indigo.loadMolecule(exported)
        if extension == ".mol":
            compare_diff(ref_path, name + suffix + ".mol", returned.molfile())
        else:
            compare_diff(ref_path, name + suffix + ".ket", returned.json())

print("*** Round trips of a reaction through CDXML and binary CDX ***")
reaction = load_reaction("nested-units")
for suffix, exported in [
    ("-from-cdxml", reaction.cdxml()),
    ("-from-cdx", reaction.b64cdx()),
]:
    returned = indigo.loadReaction(exported)
    compare_diff(
        ref_path, "nested-units" + suffix + ".rxn", returned.rxnfile()
    )

print("*** Input that is rejected ***")
REJECTED = ["rejected-repeat-pattern", "rejected-bracket-type"]
print_load_errors(REJECTED, ".cdxml")
# the same files in binary, where the value outside the list is the number 9
print_load_errors(REJECTED, ".cdx")
# a repeating unit with crossing bonds on a fragment that is not in the step
print_load_errors(["rejected-unit-outside-the-step"], ".cdxml", load_reaction)
