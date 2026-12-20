import os
import sys

sys.path.append(
    os.path.normpath(
        os.path.join(os.path.abspath(__file__), "..", "..", "..", "common")
    )
)
from common.util import compare_diff
from env_indigo import Indigo, IndigoRenderer, isIronPython, joinPathPy

indigo = Indigo()
renderer = IndigoRenderer(indigo)
indigo.setOption("render-output-format", "svg")
indigo.setOption("render-svg-unique-id", False)

molecules_path = joinPathPy("molecules/sgroups/", __file__)
ref_path = joinPathPy("ref/", __file__)


def load(filename):
    return indigo.loadMoleculeFromFile(os.path.join(molecules_path, filename))


def compare_svg(name, mol):
    svg = "".join(chr(b & 0xFF) for b in renderer.renderToBuffer(mol))
    compare_diff(ref_path, "sgroups/" + name + ".svg", svg)


print(
    "*** A generic group without a pair of brackets gets one placed by the"
    " layout ***"
)
for filename in ("gen-cxsmiles.smi", "gen-one-bracket.mol"):
    compare_svg(os.path.splitext(filename)[0], load(filename))

print("*** A generic group gets new brackets when hydrogens are unfolded ***")
mol = load("gen-on-chain.mol")
mol.unfoldHydrogens()
compare_svg("gen-on-chain-unfolded", mol)

if isIronPython():
    renderer.Dispose()
    indigo.Dispose()
