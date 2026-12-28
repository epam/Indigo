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

print("*** The label and the repeat pattern of each polymer type ***")
molecules = [
    "any-polymer",
    "crosslink",
    "graft",
    "mer",
    "mer-head-to-head",
    "mer-head-to-tail",
    "modification",
    "monomer",
]
for name in molecules:
    mol = indigo.loadMoleculeFromFile(
        os.path.join(molecules_path, name + ".mol")
    )
    svg = "".join(chr(b & 0xFF) for b in renderer.renderToBuffer(mol))
    compare_diff(ref_path, "sgroups/" + name + ".svg", svg)

if isIronPython():
    renderer.Dispose()
    indigo.Dispose()
