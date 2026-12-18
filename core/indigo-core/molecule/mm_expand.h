#pragma once

namespace indigo
{
    class KetDocument;
    // Expand and lay out monomers, preferring rightward R2–R1 and downward R3–R1 connections.
    void indigoExpand(KetDocument& mol);
}
