"""
A delocalised pi system that is a chain bending one way is drawn with an arc:
the second line of a double bond along the whole chain on its concave side,
its bonds as single lines. A part of a ring gets the part of the circle that
the whole ring would get, as long as that runs close to its bonds. A chain
that bends both ways or hardly bends keeps the second lines of its aromatic
bonds, and a whole ring keeps its circle.

Every picture is compared as SVG, a grid with the name of each case under it;
the complexes are compared as PNG too. The fixtures are delocalised structures
as KET saves them: aromatic bonds, the charge on the attachment group, a haptic
bond to a metal.
"""

# The Java job runs this suite under Jython 2.7, where a bare print() would print
# an empty tuple instead of an empty line.
from __future__ import print_function

import errno
import os
import sys

sys.path.append(
    os.path.normpath(
        os.path.join(os.path.abspath(__file__), "..", "..", "..", "common")
    )
)
from common.util import compare_diff  # noqa
from env_indigo import Indigo, IndigoRenderer, joinPathPy, turnMolecule  # noqa
from rendering import checkImageSimilarity  # noqa

SUBJECT = "delocalised_arcs"
molecules_path = joinPathPy("molecules/%s/" % SUBJECT, __file__)
ref_path = joinPathPy("ref/%s/" % SUBJECT, __file__)

indigo = Indigo()
renderer = IndigoRenderer(indigo)
# No render-fonts: the bundled font draws the same glyphs on every platform, so
# one reference serves them all.
indigo.resetOptions()
indigo.setOption("render-output-format", "svg")
indigo.setOption("render-svg-unique-id", False)
GRID_TITLE = "grid-comment"
indigo.setOption("render-grid-title-property", GRID_TITLE)
indigo.setOption("render-grid-margins", "40, 40")
indigo.setOption("render-grid-title-offset", 10)

DECIMALS = 3  # of the coordinates in the fixtures
# The direction of the haptic bond in the allyl fixture, in degrees
# counterclockwise from the x axis.
ALLYL_BOND = 270
DIRECTIONS = (90, 0, 270, 180, 45, 135, 225, 315)
AROMATIC = 4  # the order Indigo gives an aromatic bond


def load(fixture):
    return indigo.loadMoleculeFromFile(
        os.path.join(molecules_path, fixture + ".ket")
    )


def turned(fixture, degrees):
    """The fixture turned counterclockwise about the origin, the coordinates
    rounded as in the fixtures."""
    return turnMolecule(load(fixture), degrees, DECIMALS)


def chain_bonds(molecule):
    """The bonds of the delocalised system: the aromatic ones."""
    return [
        bond
        for bond in molecule.iterateBonds()
        if bond.bondOrder() == AROMATIC
    ]


def highlighted(fixture, count=None):
    """The fixture with its first `count` aromatic bonds highlighted, all of
    them by default, and their atoms."""
    molecule = load(fixture)
    bonds = chain_bonds(molecule)
    for bond in bonds[: len(bonds) if count is None else count]:
        bond.highlight()
        bond.source().highlight()
        bond.destination().highlight()
    return molecule


def grid_svg(cells, columns=None):
    """One picture of the cells, each a (title, molecule), `columns` a row;
    all of them in one row by default."""
    grid = indigo.createArray()
    for title, molecule in cells:
        molecule.setProperty(GRID_TITLE, title)
        grid.arrayAdd(molecule)
    return "".join(
        chr(b & 0xFF)
        for b in renderer.renderGridToBuffer(grid, None, columns or len(cells))
    )


def compare(name, cells, columns=None):
    compare_diff(ref_path, name + ".svg", grid_svg(cells, columns))


def as_drawn(fixtures):
    return [(fixture, load(fixture)) for fixture in fixtures]


print("*** Chains that bend one way get an arc ***")
compare("arcs", as_drawn(("allyl", "amidinate", "pentadienyl")))

print("*** Chains that bend both ways or hardly bend keep their bonds ***")
compare("no-arc", as_drawn(("pentadienyl-zigzag", "allyl-almost-straight")))

print("*** A ring and parts of rings ***")
RINGS = (
    "cyclopentadienyl",
    "cyclopentenyl",
    "cyclohexenyl",
    "cyclohexadienyl",
    "cycloheptadienyl",
)
compare("rings", as_drawn(RINGS))

print("*** Parts of rings that are not regular polygons ***")
# The elongated ring and the ring inside the bridge are close enough to regular
# ones for their circles; the other chains get the arc of a chain.
IRREGULAR_RINGS = (
    "cyclopentenyl-elongated",
    "methylcyclohexadienyl-perspective",
    "methylcyclohexenyl-perspective",
    "bicyclononenyl",
    "bicyclotetradecenyl-bridge",
    "cyclodecenyl-inner-corner",
    "bicyclopentenyl-across-rings",
)
compare("irregular-rings", as_drawn(IRREGULAR_RINGS), columns=4)

print("*** A chain only partly in a ring is drawn as a chain ***")
compare("partly-in-a-ring", as_drawn(("methylenecyclopentenyl",)))

print("*** The arc on the concave side, whatever the direction ***")
compare(
    "directions",
    [
        ("allyl-bond-%d" % degrees, turned("allyl", degrees - ALLYL_BOND))
        for degrees in DIRECTIONS
    ],
    len(DIRECTIONS) // 2,
)

print(
    "*** Highlighted: a chain with all of its bonds, a ring part by bond ***"
)
compare(
    "highlighted",
    [
        ("allyl-all-bonds", highlighted("allyl")),
        ("allyl-one-bond", highlighted("allyl", 1)),
        ("cyclohexadienyl-one-bond", highlighted("cyclohexadienyl", 1)),
    ],
)

print("*** Complexes: a ring or a chain on each side of the metal ***")
COMPLEXES = ("ferrocene", "uranocene", "bis-allyl-nickel")
compare("complexes", as_drawn(COMPLEXES))

print("*** Complexes as PNG ***")
# One reference for every platform: the bundled font draws the same glyphs on
# each of them, as the SVG references show.
png_dir = joinPathPy("out/%s" % SUBJECT, __file__)
try:
    os.makedirs(png_dir)
except OSError as error:
    if error.errno != errno.EEXIST:
        raise
indigo.setOption("render-output-format", "png")
for fixture in COMPLEXES:
    png_name = fixture + ".png"
    renderer.renderToFile(load(fixture), os.path.join(png_dir, png_name))
    print(checkImageSimilarity("%s/%s" % (SUBJECT, png_name), shared=True))
