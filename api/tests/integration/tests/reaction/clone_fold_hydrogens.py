import os
import sys

sys.path.append(
    os.path.normpath(
        os.path.join(os.path.abspath(__file__), "..", "..", "..", "common")
    )
)
from common.util import compare_diff  # noqa
from env_indigo import (  # noqa
    Indigo,
    IndigoException,
    getIndigoExceptionText,
    joinPathPy,
)

indigo = Indigo()
indigo.setOption("molfile-saving-skip-date", True)

print("*** Clone of a reaction after foldHydrogens ***")

root = joinPathPy("reactions/clone_fold_hydrogens/", __file__)
ref_path = joinPathPy("ref/clone_fold_hydrogens/", __file__)

QUERY = "query"
PLAIN = "plain"
loaders = [
    (QUERY, indigo.loadQueryReactionFromFile),
    (PLAIN, indigo.loadReactionFromFile),
]
# the folded hydrogen precedes the heavy atoms, so the atom indices of the
# folded molecule have a hole where it was
files = [
    "1505-hydrogen-first.rsmi",
    "1505-hydrogens-in-middle.rsmi",
    # exact change flags on the atoms after the hydrogen are kept by the clone
    "1505-exact-change-after-hydrogen.rxn",
]

for filename in files:
    base = os.path.splitext(filename)[0]
    for kind, load in loaders:
        name = "%s-%s.rxn" % (base, kind)
        try:
            rxn = load(os.path.join(root, filename))
            rxn.foldHydrogens()
            folded = rxn.rxnfile()
            cloned = rxn.clone().rxnfile()
        except IndigoException as e:
            print("%s: %s" % (name, getIndigoExceptionText(e)))
            continue
        compare_diff(ref_path, name, cloned)
        print(
            "%s clone equals source: %s"
            % (name, "SUCCEED" if cloned == folded else "FAILED")
        )
