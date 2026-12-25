import os
import sys

sys.path.append(
    os.path.normpath(
        os.path.join(os.path.abspath(__file__), "..", "..", "..", "common")
    )
)
from env_indigo import *  # noqa

indigo = Indigo()


def printAtoms(mol):
    print(
        " ".join(
            "%d:%s" % (atom.index(), atom.symbol())
            for atom in mol.iterateAtoms()
        )
    )


def countWithIgnored(mol, ignored, query):
    matcher = indigo.substructureMatcher(mol)
    for idx in ignored:
        matcher.ignoreAtom(mol.getAtom(idx))
    try:
        count = matcher.countMatches(indigo.loadQueryMolecule(query))
        print("ignore %s, query %s: %d" % (ignored, query, count))
    except IndigoException as e:
        print(
            "ignore %s, query %s: %s"
            % (ignored, query, getIndigoExceptionText(e))
        )


def matchWithIgnored(mol, ignored, query):
    matcher = indigo.substructureMatcher(mol)
    for idx in ignored:
        matcher.ignoreAtom(mol.getAtom(idx))
    q = indigo.loadQueryMolecule(query)
    try:
        match = matcher.match(q)
    except IndigoException as e:
        print(
            "ignore %s, match %s: %s"
            % (ignored, query, getIndigoExceptionText(e))
        )
        return
    if match is None:
        print("ignore %s, match %s: none" % (ignored, query))
        return
    print(
        "ignore %s, match %s: %s"
        % (
            ignored,
            query,
            [match.mapAtom(qa).index() for qa in q.iterateAtoms()],
        )
    )


def checkMolecule(mol):
    printAtoms(mol)
    for ignored in ([], [1], [2], [3], [1, 3]):
        for query in ("O", "C", "[H]O", "CC"):
            countWithIgnored(mol, ignored, query)
    matchWithIgnored(mol, [2], "C")
    matchWithIgnored(mol, [3], "C")


print("*** foldHydrogens: atom indices start at 1 ***")
folded = indigo.loadMolecule("[H]OCC")
folded.foldHydrogens()
checkMolecule(folded)

print("*** removeAtoms: gap in the middle ***")
removed = indigo.loadMolecule("OSCC")
removed.removeAtoms([1])
printAtoms(removed)
for ignored in ([], [0], [2], [3]):
    for query in ("O", "C", "CC"):
        countWithIgnored(removed, ignored, query)
