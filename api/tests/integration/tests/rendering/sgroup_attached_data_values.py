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


def compare_svg(name, mol):
    svg = "".join(chr(b & 0xFF) for b in renderer.renderToBuffer(mol))
    compare_diff(ref_path, "sgroups/" + name + ".svg", svg)


print("*** Where an attached data value stands, from a molfile ***")
molecules = [
    "data-on-angled-bond",
    "data-on-bonds-with-positions",
    "data-on-one-atom",
    "data-on-three-atoms",
    "data-on-unbonded-atoms",
    "data-on-vertical-bond",
]
for name in molecules:
    compare_svg(
        name,
        indigo.loadMoleculeFromFile(
            os.path.join(molecules_path, name + ".mol")
        ),
    )

print("*** An attached data value of a bond, from CXSMILES ***")
compare_svg(
    "data-on-bond-from-cxsmiles",
    indigo.loadMoleculeFromFile(
        os.path.join(molecules_path, "data-on-bond-from-cxsmiles.smi")
    ),
)

if isIronPython():
    renderer.Dispose()
    indigo.Dispose()
