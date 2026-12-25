#pragma once

namespace indigo
{
    class BaseMolecule;
    class KetDocument;
    // Expand and lay out monomers, preferring rightward R2–R1 and downward R3–R1 connections.
    void indigoExpand(KetDocument& mol);
    // The same for the monomers of a molecule. Its atoms keep their indices; a molecule without monomers stays as it is.
    void indigoExpand(BaseMolecule& mol);
}
