/****************************************************************************
 * Copyright (C) from 2009 to Present EPAM Systems.
 *
 * This file is part of Indigo toolkit.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 ***************************************************************************/

#include <gtest/gtest.h>

#include <base_cpp/output.h>
#include <base_cpp/scanner.h>
#include <molecule/crippen.h>
#include <molecule/hybridization.h>
#include <molecule/lipinski.h>
#include <molecule/molecule_mass.h>
#include <molecule/molfile_loader.h>
#include <molecule/smiles_loader.h>
#include <molecule/smiles_saver.h>
#include <molecule/tpsa.h>

#include "common.h"
#include "molecule/elements.h"
#include "pi_structures.h"

using namespace std;
using namespace indigo;

class IndigoCoreMoleculeTest : public IndigoCoreTest
{
};

TEST_F(IndigoCoreMoleculeTest, mass)
{
    Molecule molecule;
    loadMolecule("[81Br]", molecule);
    MoleculeMass mm;
    const auto m = mm.monoisotopicMass(molecule);
    ASSERT_NEAR(80.9163, m, 0.01);
}

TEST_F(IndigoCoreMoleculeTest, tpsa)
{
    Molecule molecule;
    loadMolecule("C", molecule);
    EXPECT_NEAR(0, TPSA::calculate(molecule), 0.01);
    loadMolecule("O=C([O-])c1ccccc1O", molecule);
    EXPECT_NEAR(60.36, TPSA::calculate(molecule), 0.1);
    loadMolecule("CC(=O)Oc1cccc1C(=O)[O-]", molecule);
    EXPECT_NEAR(66.43, TPSA::calculate(molecule), 0.1);
    loadMolecule("OCC(O)C(O)C(O)C(O)CO", molecule);
    EXPECT_NEAR(121.37, TPSA::calculate(molecule), 0.1);
    loadMolecule("C1CC1N2C=C(C(=O)C3=CC(=C(C=C32)N4CCNCC4)F)C(=O)O", molecule);
    EXPECT_NEAR(72.9, TPSA::calculate(molecule), 0.1);
    loadMolecule("CN1C=NC2=C1C(=O)N(C(=O)N2C)C", molecule);
    EXPECT_NEAR(58.44, TPSA::calculate(molecule), 0.1);
    loadMolecule("C1CN1C2=NC(=NC(=N2)N3CC3)N4CC4", molecule);
    EXPECT_NEAR(47.7, TPSA::calculate(molecule), 0.1);
    loadMolecule("C1=CC(=CC=C1C(=O)NC(CCC(=O)O)C(=O)O)NCC2=CN=C3C(=N2)C(=O)NC(=N3)N", molecule);
    EXPECT_NEAR(209.0, TPSA::calculate(molecule), 0.1);
    loadMolecule("CC1(C(C1C(=O)OC(C#N)C2=CC(=CC=C2)OC3=CC=CC=C3)C=C(C(F)(F)F)Cl)C", molecule);
    EXPECT_NEAR(59.3, TPSA::calculate(molecule), 0.1);
    loadMolecule("C1=CC=NC(=C1)NS(=O)(=O)C2=CC=C(C=C2)N=NC3=CC(=C(C=C3)O)C(=O)O", molecule);
    EXPECT_NEAR(141.31, TPSA::calculate(molecule), 0.1);
    EXPECT_NEAR(149.69, TPSA::calculate(molecule, true), 0.1);
    loadMolecule("C1=CC=C2C(=C1)NC(=S)S2", molecule);
    EXPECT_NEAR(12.03, TPSA::calculate(molecule), 0.1);
    EXPECT_NEAR(69.4, TPSA::calculate(molecule, true), 0.1);
    loadMolecule("COP(=O)(OC)OC(=CCl)C1=CC(=C(C=C1Cl)Cl)Cl", molecule);
    EXPECT_NEAR(44.76, TPSA::calculate(molecule), 0.1);
    EXPECT_NEAR(54.57, TPSA::calculate(molecule, true), 0.1);
    loadMolecule("C(=O)(O)P(=O)(O)O", molecule);
    EXPECT_NEAR(94.8, TPSA::calculate(molecule), 0.1);
    EXPECT_NEAR(104.6, TPSA::calculate(molecule, true), 0.1);
}

TEST_F(IndigoCoreMoleculeTest, numRotatableBonds)
{
    Molecule molecule;
    loadMolecule("C", molecule);
    EXPECT_EQ(0, Lipinski::getNumRotatableBonds(molecule));
    loadMolecule("CC", molecule);
    EXPECT_EQ(0, Lipinski::getNumRotatableBonds(molecule));
    loadMolecule("CCC", molecule);
    EXPECT_EQ(0, Lipinski::getNumRotatableBonds(molecule));
    loadMolecule("CCCC", molecule);
    EXPECT_EQ(1, Lipinski::getNumRotatableBonds(molecule));
    loadMolecule("O=C([O-])c1ccccc1O", molecule);
    EXPECT_EQ(1, Lipinski::getNumRotatableBonds(molecule));
    loadMolecule("C1=CC=NC(=C1)NS(=O)(=O)C2=CC=C(C=C2)N=NC3=CC(=C(C=C3)O)C(=O)O", molecule);
    EXPECT_EQ(6, Lipinski::getNumRotatableBonds(molecule));
    loadMolecule("COP(=O)(OC)OC(=CCl)C1=CC(=C(C=C1Cl)Cl)Cl", molecule);
    EXPECT_EQ(5, Lipinski::getNumRotatableBonds(molecule));
}

TEST_F(IndigoCoreMoleculeTest, numHydrogenBondAcceptors)
{
    Molecule molecule;
    loadMolecule("C", molecule);
    EXPECT_EQ(0, Lipinski::getNumHydrogenBondAcceptors(molecule));
    loadMolecule("O=C([O-])c1ccccc1O", molecule);
    EXPECT_EQ(3, Lipinski::getNumHydrogenBondAcceptors(molecule));
    loadMolecule("C1=CC=NC(=C1)NS(=O)(=O)C2=CC=C(C=C2)N=NC3=CC(=C(C=C3)O)C(=O)O", molecule);
    EXPECT_EQ(9, Lipinski::getNumHydrogenBondAcceptors(molecule));
    loadMolecule("COP(=O)(OC)OC(=CCl)C1=CC(=C(C=C1Cl)Cl)Cl", molecule);
    EXPECT_EQ(4, Lipinski::getNumHydrogenBondAcceptors(molecule));
}

TEST_F(IndigoCoreMoleculeTest, numHydrogenBondDonors)
{
    Molecule molecule;
    loadMolecule("C", molecule);
    EXPECT_EQ(0, Lipinski::getNumHydrogenBondDonors(molecule));
    loadMolecule("O=C([O-])c1ccccc1O", molecule);
    EXPECT_EQ(1, Lipinski::getNumHydrogenBondDonors(molecule));
    loadMolecule("C1=CC=NC(=C1)NS(=O)(=O)C2=CC=C(C=C2)N=NC3=CC(=C(C=C3)O)C(=O)O", molecule);
    EXPECT_EQ(3, Lipinski::getNumHydrogenBondDonors(molecule));
    loadMolecule("COP(=O)(OC)OC(=CCl)C1=CC(=C(C=C1Cl)Cl)Cl", molecule);
    EXPECT_EQ(0, Lipinski::getNumHydrogenBondDonors(molecule));
}

TEST_F(IndigoCoreMoleculeTest, logP)
{
    Molecule molecule;
    {
        loadMolecule(METHANE, molecule);
        EXPECT_NEAR(0.6361, Crippen::logP(molecule), 0.01);
    }
    {
        loadMolecule("C[U]", molecule);
        EXPECT_NEAR(0.5838, Crippen::logP(molecule), 0.01);
    }
    {
        loadMolecule(BENZENE, molecule);
        EXPECT_NEAR(1.6865, Crippen::logP(molecule), 0.01);
    }
    {
        loadMolecule(CAFFEINE, molecule);
        EXPECT_NEAR(0.06, Crippen::logP(molecule), 0.01);
    }
    {
        loadMolecule(SULFASALAZINE, molecule);
        EXPECT_NEAR(3.7, Crippen::logP(molecule), 0.01);
    }
}

TEST_F(IndigoCoreMoleculeTest, molarRefractivity)
{
    Molecule molecule;
    {
        loadMolecule(METHANE, molecule);
        EXPECT_NEAR(6.731, Crippen::molarRefractivity(molecule), 0.01);
    }
    {
        loadMolecule(BENZENE, molecule);
        EXPECT_NEAR(26.442, Crippen::molarRefractivity(molecule), 0.01);
    }
    {
        loadMolecule(CAFFEINE, molecule);
        EXPECT_NEAR(49.1, Crippen::molarRefractivity(molecule), 0.01);
    }
    {
        loadMolecule(SULFASALAZINE, molecule);
        EXPECT_NEAR(100.73, Crippen::molarRefractivity(molecule), 0.01);
    }
}

TEST_F(IndigoCoreMoleculeTest, hybridization)
{
    Molecule molecule;
    {
        loadMolecule(METHANE, molecule);
        EXPECT_EQ(Hybridization::SP3, HybridizationCalculator::calculate(molecule, 0));
    }
    {
        loadMolecule(BENZENE_AROMATIC, molecule);
        for (auto i = molecule.vertexBegin(); i < molecule.vertexEnd(); i = molecule.vertexNext(i))
        {
            EXPECT_EQ(Hybridization::SP2, HybridizationCalculator::calculate(molecule, i));
        }
    }
    {
        loadMolecule("OC1=CC=CC=C1", molecule); // Phenol
        for (auto i = molecule.vertexBegin(); i < molecule.vertexEnd(); i = molecule.vertexNext(i))
        {
            EXPECT_EQ(Hybridization::SP2, HybridizationCalculator::calculate(molecule, i));
        }
    }
    {
        loadMolecule("[C-]#[O+]", molecule); // Carbon monoxide
        for (auto i = molecule.vertexBegin(); i < molecule.vertexEnd(); i = molecule.vertexNext(i))
        {
            EXPECT_EQ(Hybridization::SP, HybridizationCalculator::calculate(molecule, i));
        }
    }
    {
        loadMolecule("O=C=O", molecule); // Carbon monoxide
        array<Hybridization, 3> expected{Hybridization::SP2, Hybridization::SP, Hybridization::SP2};
        for (auto i = molecule.vertexBegin(); i < molecule.vertexEnd(); i = molecule.vertexNext(i))
        {
            EXPECT_EQ(expected[i], HybridizationCalculator::calculate(molecule, i));
        }
    }
    {
        loadMolecule("C#N", molecule);
        array<Hybridization, 2> expected{Hybridization::SP, Hybridization::SP};
        for (auto i = molecule.vertexBegin(); i < molecule.vertexEnd(); i = molecule.vertexNext(i))
        {
            EXPECT_EQ(expected[i], HybridizationCalculator::calculate(molecule, i));
        }
    }
    {
        loadMolecule("O=C(N)C", molecule);
        array<Hybridization, 4> expected{Hybridization::SP2, Hybridization::SP2, Hybridization::SP, Hybridization::SP3};
        for (auto i = molecule.vertexBegin(); i < molecule.vertexEnd(); i = molecule.vertexNext(i))
        {
            EXPECT_EQ(expected[i], HybridizationCalculator::calculate(molecule, i));
        }
    }
    {
        loadMolecule("OS(=O)(=O)O", molecule);
        array<Hybridization, 5> expected{Hybridization::SP3, Hybridization::SP3, Hybridization::SP2, Hybridization::SP2, Hybridization::SP3};
        for (auto i = molecule.vertexBegin(); i < molecule.vertexEnd(); i = molecule.vertexNext(i))
        {
            EXPECT_EQ(expected[i], HybridizationCalculator::calculate(molecule, i));
        }
    }
    {
        loadMolecule("N(=O)O", molecule);
        array<Hybridization, 3> expected{Hybridization::SP2, Hybridization::SP2, Hybridization::SP3};
        for (auto i = molecule.vertexBegin(); i < molecule.vertexEnd(); i = molecule.vertexNext(i))
        {
            EXPECT_EQ(expected[i], HybridizationCalculator::calculate(molecule, i));
        }
    }
    {
        loadMolecule("N(=O)O", molecule);
        array<Hybridization, 3> expected{Hybridization::SP2, Hybridization::SP2, Hybridization::SP3};
        for (auto i = molecule.vertexBegin(); i < molecule.vertexEnd(); i = molecule.vertexNext(i))
        {
            EXPECT_EQ(expected[i], HybridizationCalculator::calculate(molecule, i));
        }
    }
    {
        loadMolecule("O=[Xe](=O)(=O)=O", molecule);
        array<Hybridization, 5> expected{Hybridization::SP2, Hybridization::SP3, Hybridization::SP2, Hybridization::SP2, Hybridization::SP2};
        for (auto i = molecule.vertexBegin(); i < molecule.vertexEnd(); i = molecule.vertexNext(i))
        {
            EXPECT_EQ(expected[i], HybridizationCalculator::calculate(molecule, i));
        }
    }
    {
        loadMolecule("FS(F)(F)(F)(F)F", molecule);
        array<Hybridization, 7> expected{Hybridization::SP3, Hybridization::SP3D2, Hybridization::SP3, Hybridization::SP3,
                                         Hybridization::SP3, Hybridization::SP3,   Hybridization::SP3};
        for (auto i = molecule.vertexBegin(); i < molecule.vertexEnd(); i = molecule.vertexNext(i))
        {
            EXPECT_EQ(expected[i], HybridizationCalculator::calculate(molecule, i));
        }
    }
    {
        loadMolecule("FS(F)(F)(F)(F)F", molecule);
        array<Hybridization, 7> expected{Hybridization::SP3, Hybridization::SP3D2, Hybridization::SP3, Hybridization::SP3,
                                         Hybridization::SP3, Hybridization::SP3,   Hybridization::SP3};
        for (auto i = molecule.vertexBegin(); i < molecule.vertexEnd(); i = molecule.vertexNext(i))
        {
            EXPECT_EQ(expected[i], HybridizationCalculator::calculate(molecule, i));
        }
    }
    {
        loadMolecule("FBr(F)F", molecule);
        array<Hybridization, 4> expected{Hybridization::SP3, Hybridization::SP3D, Hybridization::SP3, Hybridization::SP3};
        for (auto i = molecule.vertexBegin(); i < molecule.vertexEnd(); i = molecule.vertexNext(i))
        {
            EXPECT_EQ(expected[i], HybridizationCalculator::calculate(molecule, i));
        }
    }
    {
        loadMolecule("[Be](Cl)Cl", molecule);
        array<Hybridization, 3> expected{Hybridization::SP, Hybridization::SP3, Hybridization::SP3};
        for (auto i = molecule.vertexBegin(); i < molecule.vertexEnd(); i = molecule.vertexNext(i))
        {
            EXPECT_EQ(expected[i], HybridizationCalculator::calculate(molecule, i));
        }
    }
    {
        loadMolecule("C1=CC=CS1", molecule); // Thiophene
        for (auto i = molecule.vertexBegin(); i < molecule.vertexEnd(); i = molecule.vertexNext(i))
        {
            EXPECT_EQ(Hybridization::SP2, HybridizationCalculator::calculate(molecule, i));
        }
    }
}

TEST_F(IndigoCoreMoleculeTest, pKa)
{
    Molecule molecule;
    {
        loadMolecule("Oc1cc(cc([N+](C)(C)C)c1)C", molecule);
        EXPECT_NEAR(6.5, Crippen::pKa(molecule), 0.01);
    }
}

TEST_F(IndigoCoreMoleculeTest, atom_reorder_query)
{
    QueryMolecule molecule;
    loadQueryMolecule("[A:1][C:2](=[O:3])[OH1:4] |$R1;;;OH$|", molecule);
    EXPECT_STREQ("*C([OH])=O |$R1;;OH;$|", smiles(molecule).c_str());
}

TEST_F(IndigoCoreMoleculeTest, atom_reorder_nonquery)
{
    Molecule molecule;
    loadMolecule("SC(=N)O |$R1;;;OH$|", molecule);
    EXPECT_STREQ("SC(O)=N |$R1;;OH;$|", smiles(molecule).c_str());
}

TEST_F(IndigoCoreMoleculeTest, dearomatize_query)
{
    QueryMolecule molecule;
    AromaticityOptions opts;
    loadQueryMolecule("c1ccccc1", molecule);
    bool res = molecule.dearomatize(opts);
    EXPECT_EQ(res, true);
    std::string sm = smiles(molecule);
    // printf("%s", sm.c_str());
    EXPECT_STREQ("C1-C=C-C=C-C=1", sm.c_str());
}

TEST_F(IndigoCoreMoleculeTest, dearomatizeLeavesADelocalisedSystemAsItIs)
{
    // A cyclopentadienide and an allyl anion whose charges have moved to their attachment groups: without the
    // charge neither has a Kekule structure, so dearomatisation reports that it could not finish and changes
    // neither the bonds, nor the hydrogens, nor the groups. Localisation is what gives them bonds.
    Molecule mol;
    const int ring_group = pi_structures::addDelocalisedCyclopentadienide(mol);
    const int chain = pi_structures::addAromaticChain(mol, {2, 1, 2});
    const int chain_group = pi_structures::addChargedGroup(mol, {chain, chain + 1, chain + 2}, -1);

    AromaticityOptions options;
    EXPECT_FALSE(mol.dearomatize(options));

    for (int bond : mol.edges())
        EXPECT_EQ(BOND_AROMATIC, mol.getBondOrder(bond)) << "bond " << bond;
    const std::vector<int> hydrogens = {1, 1, 1, 1, 1, 2, 1, 2};
    for (int atom : mol.vertices())
        EXPECT_EQ(hydrogens[atom], mol.getImplicitH(atom)) << "atom " << atom;
    EXPECT_EQ(-1, mol.attachment_groups.group(ring_group).charge());
    EXPECT_EQ(-1, mol.attachment_groups.group(chain_group).charge());
}

TEST_F(IndigoCoreMoleculeTest, dearomatize_smarts)
{
    QueryMolecule molecule;
    AromaticityOptions opts;
    std::string mol = "c1ccccc1";
    BufferScanner scanner(mol.c_str());
    SmilesLoader loader(scanner);
    loader.loadSMARTS(molecule);
    bool res = molecule.dearomatize(opts);
    EXPECT_EQ(res, true);
    std::string sm;
    StringOutput out(sm);
    SmilesSaver saver(out);
    saver.smarts_mode = true;
    saver.saveQueryMolecule(molecule);
    // printf("%s", sm.c_str());
    EXPECT_STREQ("c1-c=c-c=c-c=1", sm.c_str());
}

// [Sapio] [CHEMBUGS-184] Stereo reaction molecules (from former stereo_reaction.rxn): load as mol blocks to verify parsing.
namespace
{
    const char* const stereoReactionReactant1 = R"(
  Mrv2305 05232323372D

 18 19  0  0  0  0            999 V2000
   -6.9420   -0.0902    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -7.6565   -0.5027    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -7.6565   -1.3278    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -6.9420   -1.7402    0.0000 N   0  0  0  0  0  0  0  0  0  0  0  0
   -6.2275   -1.3278    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -6.2275   -0.5027    0.0000 N   0  0  0  0  0  0  0  0  0  0  0  0
   -5.5357    0.0000    0.0000 C   0  0  2  0  0  0  0  0  0  0  0  0
   -4.7511   -0.2549    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
   -4.2661    0.4125    0.0000 C   0  0  1  0  0  0  0  0  0  0  0  0
   -4.7510    1.0800    0.0000 C   0  0  2  0  0  0  0  0  0  0  0  0
   -5.5356    0.8250    0.0000 C   0  0  1  0  0  0  0  0  0  0  0  0
   -3.4411    0.4125    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -6.2031    1.3100    0.0000 F   0  0  0  0  0  0  0  0  0  0  0  0
   -4.4961    1.8646    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
   -5.4066    1.6399    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -8.3709   -1.7403    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
   -5.5130   -1.7403    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
   -2.8891    1.0256    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  2  0  0  0  0
  2  3  1  0  0  0  0
  9 10  1  0  0  0  0
 10 11  1  0  0  0  0
  7 11  1  0  0  0  0
  9 12  1  1  0  0  0
  3 16  2  0  0  0  0
  5 17  2  0  0  0  0
  8  9  1  0  0  0  0
  7  8  1  0  0  0  0
 10 14  1  6  0  0  0
 12 18  1  0  0  0  0
 11 15  1  1  0  0  0
 11 13  1  6  0  0  0
  1  6  1  0  0  0  0
  5  6  1  0  0  0  0
  7  6  1  1  0  0  0
  3  4  1  0  0  0  0
  4  5  1  0  0  0  0
M  STY  1   1 SUP
M  SAL   1  1  15
M  SBL   1  1  13
M  SMT   1 Me
M  SAP   1  1  15  11  1
M  END
)";
    const char* const stereoReactionReactant2 = R"(
  Mrv2305 05232323372D

 24 26  0  0  0  0            999 V2000
   -4.7105   -3.1000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -1.1382   -0.2125    0.0000 Cl  0  0  0  0  0  0  0  0  0  0  0  0
   -4.7106   -2.2750    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
   -3.9961   -1.8625    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -3.9961   -1.0375    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -3.2816   -0.6250    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -2.5671   -1.0375    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -2.5671   -1.8625    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -3.2816   -2.2750    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -1.8527   -0.6250    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -1.8527    0.2000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -2.5672    0.6126    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -2.5671    1.4375    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -1.8527    1.8500    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -1.1382    1.4376    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -1.1382    0.6125    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -1.1382   -1.0375    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -0.4237   -0.6250    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.2907   -1.0375    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.2907   -1.8625    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    1.0052   -2.2750    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
    1.7197   -1.8625    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -0.4237   -2.2750    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -1.1382   -1.8625    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
 10  2  1  0  0  0  0
  1  3  1  0  0  0  0
  3  4  1  0  0  0  0
  4  5  2  0  0  0  0
  4  9  1  0  0  0  0
  5  6  1  0  0  0  0
  6  7  2  0  0  0  0
  7  8  1  0  0  0  0
  7 10  1  0  0  0  0
  8  9  2  0  0  0  0
 10 11  1  0  0  0  0
 10 17  1  0  0  0  0
 11 12  2  0  0  0  0
 11 16  1  0  0  0  0
 12 13  1  0  0  0  0
 13 14  2  0  0  0  0
 14 15  1  0  0  0  0
 15 16  2  0  0  0  0
 17 18  2  0  0  0  0
 17 24  1  0  0  0  0
 18 19  1  0  0  0  0
 19 20  2  0  0  0  0
 20 21  1  0  0  0  0
 20 23  1  0  0  0  0
 21 22  1  0  0  0  0
 23 24  2  0  0  0  0
M  STY  1   1 SUP
M  SAL   1 15   1   3   4   5   6   7   8   9  10  11  12  13  14  15  16
M  SAL   1  8  17  18  19  20  21  22  23  24
M  SBL   1  1   1
M  SMT   1 DMTr
M  SAP   1  1  10   2  1
M  END
)";
    const char* const stereoReactionProduct = R"(
  Mrv2305 05232323372D

 41 45  0  0  0  0            999 V2000
    2.9291   -0.1300    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    2.2146   -0.5425    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    2.2146   -1.3676    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    2.9291   -1.7800    0.0000 N   0  0  0  0  0  0  0  0  0  0  0  0
    3.6436   -1.3676    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    3.6436   -0.5425    0.0000 N   0  0  0  0  0  0  0  0  0  0  0  0
    4.3354   -0.0398    0.0000 C   0  0  2  0  0  0  0  0  0  0  0  0
    5.1200   -0.2947    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
    5.6049    0.3727    0.0000 C   0  0  1  0  0  0  0  0  0  0  0  0
    5.1200    1.0402    0.0000 C   0  0  2  0  0  0  0  0  0  0  0  0
    4.3354    0.7852    0.0000 C   0  0  1  0  0  0  0  0  0  0  0  0
    6.4299    0.3727    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    3.6680    1.2701    0.0000 F   0  0  0  0  0  0  0  0  0  0  0  0
    5.3749    1.8248    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
    4.4645    1.6000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    1.5002   -1.7801    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
    4.3581   -1.7801    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
    6.9820    0.9858    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
   11.5195    1.7003    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.1070    0.9858    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
   10.2820    0.9858    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    9.8695    0.2713    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    9.0445    0.2713    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.6320    0.9858    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    9.0445    1.7003    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    9.8695    1.7003    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.8070    0.9858    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.3945    0.2713    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.8070   -0.4432    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.3945   -1.1576    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.5695   -1.1576    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.1570   -0.4432    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.5695    0.2713    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.3945    1.7003    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.5695    1.7003    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.1570    2.4147    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.5695    3.1292    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.1570    3.8437    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
    5.3320    3.8437    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.3945    3.1292    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.8070    2.4147    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  2  0  0  0  0
  2  3  1  0  0  0  0
  9 10  1  0  0  0  0
 10 11  1  0  0  0  0
  7 11  1  0  0  0  0
  9 12  1  1  0  0  0
  3 16  2  0  0  0  0
  5 17  2  0  0  0  0
  8  9  1  0  0  0  0
  7  8  1  0  0  0  0
 10 14  1  6  0  0  0
 12 18  1  0  0  0  0
 11 15  1  1  0  0  0
 11 13  1  6  0  0  0
  1  6  1  0  0  0  0
  5  6  1  0  0  0  0
  7  6  1  1  0  0  0
  3  4  1  0  0  0  0
  4  5  1  0  0  0  0
 18 27  1  0  0  0  0
 19 20  1  0  0  0  0
 20 21  1  0  0  0  0
 21 22  2  0  0  0  0
 21 26  1  0  0  0  0
 22 23  1  0  0  0  0
 23 24  2  0  0  0  0
 24 25  1  0  0  0  0
 24 27  1  0  0  0  0
 25 26  2  0  0  0  0
 27 28  1  0  0  0  0
 27 34  1  0  0  0  0
 28 29  2  0  0  0  0
 28 33  1  0  0  0  0
 29 30  1  0  0  0  0
 30 31  2  0  0  0  0
 31 32  1  0  0  0  0
 32 33  2  0  0  0  0
 34 35  2  0  0  0  0
 34 41  1  0  0  0  0
 35 36  1  0  0  0  0
 36 37  2  0  0  0  0
 37 38  1  0  0  0  0
 37 40  1  0  0  0  0
 38 39  1  0  0  0  0
 40 41  2  0  0  0  0
M  STY  2   1 SUP   2 SUP
M  SAL   1  1  15
M  SBL   1  1  13
M  SMT   1 Me
M  SAP   1  1  15  11  1
M  SAL   2 15  19  20  21  22  23  24  25  26  27  28  29  30  31  32  33
M  SAL   2  8  34  35  36  37  38  39  40  41
M  SBL   2  1  20
M  SMT   2 DMTr
M  SAP   2  1  27  18  1
M  END
)";
}

TEST_F(IndigoCoreMoleculeTest, stereoReactionReactant1)
{
    Molecule mol;
    BufferScanner scanner(stereoReactionReactant1);
    MolfileLoader loader(scanner);
    loader.loadMolecule(mol);
    EXPECT_EQ(18, mol.vertexCount());
    EXPECT_EQ(19, mol.edgeCount());
}

TEST_F(IndigoCoreMoleculeTest, stereoReactionReactant2)
{
    Molecule mol;
    BufferScanner scanner(stereoReactionReactant2);
    MolfileLoader loader(scanner);
    loader.loadMolecule(mol);
    EXPECT_EQ(24, mol.vertexCount());
    EXPECT_EQ(26, mol.edgeCount());
}

TEST_F(IndigoCoreMoleculeTest, stereoReactionProduct)
{
    Molecule mol;
    BufferScanner scanner(stereoReactionProduct);
    MolfileLoader loader(scanner);
    loader.loadMolecule(mol);
    EXPECT_EQ(41, mol.vertexCount());
    EXPECT_EQ(45, mol.edgeCount());
}

// Whether a saver writes the hydrogen count of an aromatic atom. A reader tells the hydrogens of an aromatic
// carbon or oxygen whose system has no Kekule structure, as a pi system delocalised onto its attachment
// group, from its degree alone, so a count the degree does not give has to be written.
class IndigoCoreAromaticHCountTest : public IndigoCoreTest
{
};

TEST_F(IndigoCoreAromaticHCountTest, ringCarbonsGetNoHydrogenCount)
{
    Molecule mol;
    pi_structures::addAromaticRing(mol, 6);

    for (int atom : mol.vertices())
        EXPECT_FALSE(Molecule::shouldWriteHCount(mol, atom)) << "atom " << atom;
}

TEST_F(IndigoCoreAromaticHCountTest, endsOfAnAromaticChainGetTheirHydrogenCount)
{
    // A delocalised allyl, CH2~CH~CH2: a carbon with a single aromatic bond may carry one or two hydrogens.
    Molecule mol;
    pi_structures::addAromaticChain(mol, {2, 1, 2});

    EXPECT_TRUE(Molecule::shouldWriteHCount(mol, 0));
    EXPECT_FALSE(Molecule::shouldWriteHCount(mol, 1));
    EXPECT_TRUE(Molecule::shouldWriteHCount(mol, 2));
}

TEST_F(IndigoCoreAromaticHCountTest, carbonWithFewerHydrogensThanItsDegreeGivesGetsItsCount)
{
    // A delocalised propargyl, CH~C~CH2: the middle carbon has two aromatic bonds and no hydrogen.
    Molecule mol;
    pi_structures::addAromaticChain(mol, {1, 0, 2});

    EXPECT_TRUE(Molecule::shouldWriteHCount(mol, 1));
}

TEST_F(IndigoCoreAromaticHCountTest, aromaticOxygenWithAHydrogenGetsItsCount)
{
    // A delocalised enol, CH2~CH~OH.
    Molecule mol;
    const int first = pi_structures::addChain(mol, {BOND_AROMATIC});
    const int oxygen = mol.addAtom(ELEM_O);
    mol.addBond(first + 1, oxygen, BOND_AROMATIC);
    mol.setImplicitH(first, 2);
    mol.setImplicitH(first + 1, 1);
    mol.setImplicitH(oxygen, 1);

    EXPECT_TRUE(Molecule::shouldWriteHCount(mol, oxygen));
}

TEST_F(IndigoCoreAromaticHCountTest, hydrogenAtomsASaverFoldsAreLeftOutOfTheDegree)
{
    // CH~CH~CH2 whose first carbon has one of its two hydrogens drawn as an atom: with that atom folded
    // into the count, as SMILES does, the carbon is left with a single aromatic bond.
    Molecule mol;
    const int first = pi_structures::addChain(mol, {BOND_AROMATIC, BOND_AROMATIC});
    const int hydrogen = mol.addAtom(ELEM_H);
    mol.addBond(first, hydrogen, BOND_SINGLE);
    mol.setImplicitH(first, 1);
    mol.setImplicitH(first + 1, 1);
    mol.setImplicitH(first + 2, 2);

    EXPECT_FALSE(Molecule::shouldWriteHCount(mol, first));
    EXPECT_TRUE(Molecule::shouldWriteHCountEx(mol, first, 1));
}

TEST_F(IndigoCoreAromaticHCountTest, ringCarbonWhoseHydrogenIsDrawnGetsNoCountOnceItIsFolded)
{
    Molecule mol;
    const int first = pi_structures::addAromaticRing(mol, 6);
    const int hydrogen = mol.addAtom(ELEM_H);
    mol.addBond(first, hydrogen, BOND_SINGLE);
    mol.setImplicitH(first, 0);

    EXPECT_FALSE(Molecule::shouldWriteHCountEx(mol, first, 1));
}

TEST_F(IndigoCoreAromaticHCountTest, nitrogenOfAGroupWithTwoBondsAndNoHydrogenGetsItsCount)
{
    // A delocalised amidinate, CH3-N~CH~N-CH3: the degree does not tell a pyridine-like nitrogen from a
    // pyrrole-like one, and the system has no Kekule structure to tell it.
    Molecule mol;
    const int first_nitrogen = mol.addAtom(ELEM_N);
    const int carbon = mol.addAtom(ELEM_C);
    const int second_nitrogen = mol.addAtom(ELEM_N);
    mol.addBond(first_nitrogen, carbon, BOND_AROMATIC);
    mol.addBond(carbon, second_nitrogen, BOND_AROMATIC);
    mol.addBond(first_nitrogen, mol.addAtom(ELEM_C), BOND_SINGLE);
    mol.addBond(second_nitrogen, mol.addAtom(ELEM_C), BOND_SINGLE);
    mol.setImplicitH(first_nitrogen, 0);
    mol.setImplicitH(carbon, 1);
    mol.setImplicitH(second_nitrogen, 0);

    EXPECT_FALSE(mol.aromaticHCountDiffersFromDegree(first_nitrogen));
    pi_structures::addChargedGroup(mol, {first_nitrogen, carbon, second_nitrogen}, -1);
    EXPECT_TRUE(mol.aromaticHCountDiffersFromDegree(first_nitrogen));
    EXPECT_TRUE(mol.aromaticHCountDiffersFromDegree(second_nitrogen));
    EXPECT_FALSE(mol.aromaticHCountDiffersFromDegree(carbon));
}

TEST_F(IndigoCoreAromaticHCountTest, chargedNitrogenOfAGroupWithTwoBondsGetsItsCount)
{
    // Diazomethane bound through its C=N bond, CH2~N(+)=N(-): the nitrogen keeps the charge the other pi system
    // counts, and a charged nitrogen with two neighbours may carry a hydrogen or none.
    Molecule mol;
    const int carbon = mol.addAtom(ELEM_C);
    const int nitrogen = pi_structures::addCharged(mol, ELEM_N, 1);
    const int last_nitrogen = pi_structures::addCharged(mol, ELEM_N, -1);
    mol.addBond(carbon, nitrogen, BOND_AROMATIC);
    mol.addBond(nitrogen, last_nitrogen, BOND_DOUBLE);
    mol.setImplicitH(carbon, 2);
    mol.setImplicitH(nitrogen, 0);

    EXPECT_FALSE(mol.aromaticHCountDiffersFromDegree(nitrogen));
    pi_structures::addGroup(mol, {carbon, nitrogen});
    EXPECT_TRUE(mol.aromaticHCountDiffersFromDegree(nitrogen));
}

TEST_F(IndigoCoreAromaticHCountTest, chargedCarbonOfAGroupGetsNoCount)
{
    // A cyclopentadienide drawn with its charge on a carbon, in a group: the ring has a Kekule structure, and
    // the count of a charged carbon is a reader's to work out.
    Molecule mol;
    const int first = pi_structures::addAromaticRing(mol, 5);
    mol.setAtomCharge(first, -1);
    mol.setImplicitH(first, 1);
    pi_structures::addGroup(mol, {first, first + 1, first + 2, first + 3, first + 4});

    EXPECT_FALSE(mol.aromaticHCountDiffersFromDegree(first));
}

TEST_F(IndigoCoreAromaticHCountTest, nitrogenOfAGroupWithThreeBondsGetsNoCount)
{
    // CH2~CH~N(CH3)2 in a group: a nitrogen with three neighbours has no hydrogen, and the degree tells so.
    Molecule mol;
    const int first = pi_structures::addChain(mol, {BOND_AROMATIC});
    const int nitrogen = mol.addAtom(ELEM_N);
    mol.addBond(first + 1, nitrogen, BOND_AROMATIC);
    mol.addBond(nitrogen, mol.addAtom(ELEM_C), BOND_SINGLE);
    mol.addBond(nitrogen, mol.addAtom(ELEM_C), BOND_SINGLE);
    mol.setImplicitH(first, 2);
    mol.setImplicitH(first + 1, 1);
    mol.setImplicitH(nitrogen, 0);
    pi_structures::addGroup(mol, {first, first + 1, nitrogen});

    EXPECT_FALSE(mol.aromaticHCountDiffersFromDegree(nitrogen));
}

TEST_F(IndigoCoreAromaticHCountTest, sulfurOfAGroupWithOneBondGetsItsCount)
{
    // A delocalised thioenolate, S~CH~CH2.
    Molecule mol;
    const int sulfur = mol.addAtom(ELEM_S);
    const int first = pi_structures::addChain(mol, {BOND_AROMATIC});
    mol.addBond(sulfur, first, BOND_AROMATIC);
    mol.setImplicitH(sulfur, 0);
    mol.setImplicitH(first, 1);
    mol.setImplicitH(first + 1, 2);
    pi_structures::addChargedGroup(mol, {sulfur, first, first + 1}, -1);

    EXPECT_TRUE(mol.aromaticHCountDiffersFromDegree(sulfur));
}

TEST_F(IndigoCoreAromaticHCountTest, countThatWasNeverSetIsNotWritten)
{
    // An aromatic chain drawn without hydrogen counts: with bad valences ignored, as a saver does, the ends
    // report a stand-in zero that is no count of theirs.
    Molecule mol;
    pi_structures::addChain(mol, {BOND_AROMATIC, BOND_AROMATIC});
    mol.setIgnoreBadValenceFlag(true);

    EXPECT_FALSE(Molecule::shouldWriteHCount(mol, 0));
}

TEST_F(IndigoCoreAromaticHCountTest, countIsUnknownOnceAnAromaticNeighbourIsRemoved)
{
    Molecule mol;
    pi_structures::addAromaticRing(mol, 6);
    ASSERT_EQ(1, mol.getImplicitHIfSet(0));
    mol.removeAtom(5);

    EXPECT_EQ(-1, mol.getImplicitHIfSet(0));
    EXPECT_EQ(1, mol.getImplicitHIfSet(1));
    EXPECT_FALSE(mol.aromaticHCountDiffersFromDegree(0));

    // A saver ignores bad valences: the stand-in zero it gets does not become a count of the atom.
    mol.setIgnoreBadValenceFlag(true);
    EXPECT_EQ(0, mol.getImplicitH(0));
    EXPECT_EQ(-1, mol.getImplicitHIfSet(0));
    EXPECT_FALSE(mol.aromaticHCountDiffersFromDegree(0));
}

TEST_F(IndigoCoreAromaticHCountTest, countIsUnknownInAPartOfARing)
{
    Molecule ring;
    pi_structures::addAromaticRing(ring, 6);
    Array<int> part_atoms;
    for (int atom : {0, 1, 2})
        part_atoms.push(atom);
    Molecule part;
    Array<int> mapping;
    part.makeSubmolecule(ring, part_atoms, &mapping);

    EXPECT_EQ(-1, part.getImplicitHIfSet(mapping[0]));
    EXPECT_EQ(1, part.getImplicitHIfSet(mapping[1]));
    EXPECT_FALSE(part.aromaticHCountDiffersFromDegree(mapping[0]));
}

class IndigoCoreExplicitValenceTest : public IndigoCoreTest
{
protected:
    static constexpr int VALENCE = 5;
    static constexpr int UNKNOWN = -1;
};

TEST_F(IndigoCoreExplicitValenceTest, givenValenceIsKnownUntilItIsReset)
{
    Molecule mol;
    const int atom = mol.addAtom(ELEM_C);
    EXPECT_EQ(UNKNOWN, mol.getGivenValence(atom));

    mol.setExplicitValence(atom, VALENCE);
    EXPECT_EQ(VALENCE, mol.getGivenValence(atom));

    mol.resetExplicitValence(atom);
    EXPECT_EQ(UNKNOWN, mol.getGivenValence(atom));
}

TEST_F(IndigoCoreExplicitValenceTest, valenceOfTheHydrogenCountIsExplicitButNotGiven)
{
    Molecule mol;
    const int atom = mol.addAtom(ELEM_C);
    mol.setImplicitH(atom, VALENCE);

    ASSERT_EQ(VALENCE, mol.getExplicitValence(atom));
    EXPECT_TRUE(mol.isExplicitValenceSet(atom));
    EXPECT_EQ(UNKNOWN, mol.getGivenValence(atom));

    mol.setExplicitValence(atom, VALENCE);
    EXPECT_EQ(VALENCE, mol.getGivenValence(atom));
}

TEST_F(IndigoCoreExplicitValenceTest, givenValenceIsUnknownOnceTheAtomGetsABond)
{
    Molecule mol;
    const int atom = mol.addAtom(ELEM_C);
    mol.setExplicitValence(atom, VALENCE);
    mol.addBond(atom, mol.addAtom(ELEM_C), BOND_SINGLE);

    EXPECT_EQ(UNKNOWN, mol.getGivenValence(atom));
}

TEST_F(IndigoCoreExplicitValenceTest, copyKeepsTheGivenValenceAndAPartWithoutANeighbourDoesNot)
{
    Molecule mol;
    const int atom = mol.addAtom(ELEM_C);
    mol.addBond(atom, mol.addAtom(ELEM_C), BOND_SINGLE);
    mol.setExplicitValence(atom, VALENCE);
    const int counted = mol.addAtom(ELEM_C);
    mol.setImplicitH(counted, VALENCE);
    ASSERT_EQ(VALENCE, mol.getExplicitValence(counted));

    Molecule copy;
    Array<int> mapping;
    copy.clone(mol, &mapping);
    EXPECT_EQ(VALENCE, copy.getGivenValence(mapping[atom]));
    EXPECT_EQ(VALENCE, copy.getExplicitValence(mapping[counted]));
    EXPECT_EQ(UNKNOWN, copy.getGivenValence(mapping[counted]));

    Array<int> part_atoms;
    part_atoms.push(atom);
    Molecule part;
    part.makeSubmolecule(mol, part_atoms, &mapping);
    EXPECT_EQ(UNKNOWN, part.getGivenValence(mapping[atom]));
    // The valence that the part works out is not a given one.
    ASSERT_EQ(4, part.getAtomValence(mapping[atom]));
    EXPECT_EQ(UNKNOWN, part.getGivenValence(mapping[atom]));
}

TEST_F(IndigoCoreExplicitValenceTest, valenceOfTheHydrogenCountFollowsANewCount)
{
    Molecule mol;
    const int atom = mol.addAtom(ELEM_C);
    mol.setImplicitH(atom, VALENCE);
    ASSERT_EQ(VALENCE, mol.getExplicitValence(atom));

    mol.setImplicitH(atom, VALENCE + 1);
    EXPECT_EQ(VALENCE + 1, mol.getExplicitValence(atom));

    mol.setExplicitValence(atom, VALENCE);
    mol.setImplicitH(atom, VALENCE + 1);
    EXPECT_EQ(VALENCE, mol.getExplicitValence(atom));
}

TEST_F(IndigoCoreExplicitValenceTest, atomInTheSlotOfARemovedOneHasNoValence)
{
    Molecule mol;
    const int removed = mol.addAtom(ELEM_C);
    mol.setExplicitValence(removed, VALENCE);
    mol.removeAtom(removed);
    const int added = mol.addAtom(ELEM_C);

    ASSERT_EQ(removed, added);
    EXPECT_EQ(UNKNOWN, mol.getGivenValence(added));
}

TEST_F(IndigoCoreExplicitValenceTest, measuringAnAtomPutsTheOriginOfItsValenceBack)
{
    Molecule mol;
    const int atom = mol.addAtom(ELEM_C);
    mol.setExplicitValence(atom, VALENCE);
    {
        const Molecule::ValenceKeeper keeper(mol, atom);
        mol.resetExplicitValence(atom);
        ASSERT_EQ(UNKNOWN, mol.getGivenValence(atom));
    }

    EXPECT_EQ(VALENCE, mol.getGivenValence(atom));
}

TEST_F(IndigoCoreExplicitValenceTest, unfoldedHydrogensLeaveTheGivenValence)
{
    Molecule mol;
    const int atom = mol.addAtom(ELEM_C);
    mol.setExplicitValence(atom, VALENCE);
    mol.unfoldHydrogens(nullptr);

    ASSERT_EQ(VALENCE, mol.getVertex(atom).degree());
    EXPECT_EQ(VALENCE, mol.getGivenValence(atom));
    EXPECT_EQ(0, mol.getImplicitH(atom));
}

TEST_F(IndigoCoreExplicitValenceTest, unfoldedHydrogensGiveNoValenceToAnAtomWithoutOne)
{
    Molecule mol;
    const int plain = mol.addAtom(ELEM_C);
    const int counted = mol.addAtom(ELEM_C);
    mol.setImplicitH(counted, VALENCE);
    mol.unfoldHydrogens(nullptr);

    ASSERT_EQ(4, mol.getVertex(plain).degree());
    ASSERT_EQ(VALENCE, mol.getVertex(counted).degree());
    EXPECT_EQ(UNKNOWN, mol.getGivenValence(plain));
    EXPECT_EQ(UNKNOWN, mol.getGivenValence(counted));
}

TEST_F(IndigoCoreExplicitValenceTest, unfoldedHydrogensMakeNoRadical)
{
    constexpr int H_COUNT = 3;
    Molecule mol;
    const int atom = mol.addAtom(ELEM_C);
    mol.setAtomRadical(atom, 0);
    mol.setImplicitH(atom, H_COUNT);
    const int radical = mol.addAtom(ELEM_C);
    mol.setAtomRadical(radical, RADICAL_DOUBLET);
    mol.setImplicitH(radical, H_COUNT);
    mol.unfoldHydrogens(nullptr);

    ASSERT_EQ(H_COUNT, mol.getVertex(atom).degree());
    EXPECT_EQ(0, mol.getAtomRadical(atom));
    EXPECT_EQ(RADICAL_DOUBLET, mol.getAtomRadical(radical));
}

TEST_F(IndigoCoreMoleculeTest, hydrogenCountIsAPropertyOnlyWhenItWasSetAsOne)
{
    constexpr int H_COUNT = 5;
    Molecule mol;
    const int atom = mol.addAtom(ELEM_C);
    mol.setImplicitH(atom, H_COUNT);
    EXPECT_FALSE(mol.isImplicitHProperty(atom));

    mol.setImplicitHProperty(atom, H_COUNT);
    EXPECT_EQ(H_COUNT, mol.getImplicitHIfSet(atom));
    EXPECT_TRUE(mol.isImplicitHProperty(atom));

    Molecule copy;
    Array<int> mapping;
    copy.clone(mol, &mapping);
    EXPECT_TRUE(copy.isImplicitHProperty(mapping[atom]));

    // Hydrogens that are drawn leave the property with the atom: folded, they are its count again.
    mol.unfoldHydrogens(nullptr);
    ASSERT_EQ(H_COUNT, mol.getVertex(atom).degree());
    EXPECT_TRUE(mol.isImplicitHProperty(atom));

    mol.removeAtom(atom);
    ASSERT_EQ(atom, mol.addAtom(ELEM_C));
    EXPECT_FALSE(mol.isImplicitHProperty(atom));
}
