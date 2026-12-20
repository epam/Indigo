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


def compare_svg(filename):
    mol = indigo.loadMoleculeFromFile(os.path.join(molecules_path, filename))
    svg = "".join(chr(b & 0xFF) for b in renderer.renderToBuffer(mol))
    name = os.path.splitext(filename)[0]
    compare_diff(ref_path, "sgroups/" + name + ".svg", svg)


print("*** Round brackets of every drawn type, from a molfile ***")
for name in [
    "round-generic",
    "round-horizontal",
    "round-mer",
    "round-mixture",
    "round-multiple-group",
    "round-nested",
    "round-repeating-unit",
    "round-single-atom",
    "round-superatom",
]:
    compare_svg(name + ".mol")

print("*** Curly brackets, from KET ***")
for name in [
    "curly-generic",
    "curly-mixture",
    "curly-multiple-group",
    "curly-repeating-unit",
    "curly-single-atom",
    "curly-superatom",
]:
    compare_svg(name + ".ket")

if isIronPython():
    renderer.Dispose()
    indigo.Dispose()
