#include "molecule/structure_checker.h"
#include "common.h"
#include "pi_structures.h"
#include <base_cpp/scanner.h>
#include <molecule/molecule_auto_loader.h>
#include <numeric>

using namespace std;
using namespace indigo;

static char check_types[] = "radicals;pseudoatoms;stereo;query;overlap_atoms;overlap_bonds;rgroups;chiral;3d";
class IndigoCoreStructureCheckTest : public IndigoCoreTest
{
};

TEST_F(IndigoCoreStructureCheckTest, issue731)
{
    Molecule molecule;
    loadMolecule("|RG:_R23={C1CCCC[CH]1 |^1:5|}|", molecule);
    StructureChecker checker;
    StructureChecker::CheckResult result = checker.checkMolecule(molecule, check_types);
    ASSERT_EQ(result.messages.size(), 2);
    ASSERT_EQ(result.messages[0].code, StructureChecker::CheckMessageCode::CHECK_MSG_RGROUP);
    ASSERT_EQ(result.messages[1].code, StructureChecker::CheckMessageCode::CHECK_MSG_RADICAL);
    ASSERT_EQ(result.messages[1].ids.size(), 1);
    ASSERT_EQ(result.messages[1].ids[0], 5);
    ASSERT_STREQ(result.messages[1].prefix.c_str(), "R-Group R23");
}

TEST_F(IndigoCoreStructureCheckTest, no_msg)
{
    Molecule molecule;
    loadMolecule("C1CCCCC1", molecule);
    StructureChecker checker;
    StructureChecker::CheckResult result = checker.checkMolecule(molecule, check_types);
    ASSERT_EQ(result.messages.size(), 0);
}

TEST_F(IndigoCoreStructureCheckTest, radical)
{
    Molecule molecule;
    loadMolecule("C1CC[CH]CC1 |^1:3|", molecule);
    StructureChecker checker;
    StructureChecker::CheckResult result = checker.checkMolecule(molecule, check_types);
    ASSERT_EQ(result.messages.size(), 1);
    ASSERT_EQ(result.messages[0].code, StructureChecker::CheckMessageCode::CHECK_MSG_RADICAL);
    ASSERT_EQ(result.messages[0].ids.size(), 1);
    ASSERT_EQ(result.messages[0].ids[0], 3);
}

TEST_F(IndigoCoreStructureCheckTest, issue731_stereo)
{
    Molecule molecule;
    const char* mol = R"({"root":{"nodes":[{"$ref":"rg2"}]},
"header":{"moleculeName":"null"},"rg2":{"rlogic":{"number":2},"type":"rgroup",
"atoms":[{"label":"C","location":[14.808632653403645,17.2218585385598,0]},
{"label":"C","location":[13.997755777985581,16.696221303012916,0]},
{"label":"C","location":[14.046217359380686,15.737848286709752,0]},
{"label":"C","location":[14.903343876794077,15.29948211475405,0]},
{"label":"N","location":[15.711606642012404,15.823410124401105,0],"isotope":14},
{"label":"C","location":[15.663547231417262,16.790027642103436,0]},
{"label":"N","location":[16.61478171602114,15.375391853246377,0],"isotope":15},
{"label":"C","location":[16.67329756741523,17.514739423630207,0]},
{"label":"O","location":[14.959044532588447,14.329647230652046,0]}],
"bonds":[{"type":1,"atoms":[0,1]},
{"type":1,"atoms":[1,2]},
{"type":1,"atoms":[2,3]},
{"type":1,"atoms":[3,4]},
{"type":1,"atoms":[4,5]},
{"type":1,"atoms":[0,5]},
{"type":1,"atoms":[4,6]},
{"type":1,"atoms":[5,7]},
{"type":1,"atoms":[3,8]}]}})";
    loadMolecule(mol, molecule);
    StructureChecker checker;
    StructureChecker::CheckResult result = checker.checkMolecule(molecule, check_types);
    ASSERT_EQ(result.messages.size(), 2);
    ASSERT_EQ(result.messages[0].code, StructureChecker::CheckMessageCode::CHECK_MSG_RGROUP);
    ASSERT_EQ(result.messages[1].code, StructureChecker::CheckMessageCode::CHECK_MSG_UNDEFINED_STEREO);
    ASSERT_EQ(result.messages[1].ids.size(), 3);
    ASSERT_EQ(result.messages[1].ids[0], 3);
    ASSERT_EQ(result.messages[1].ids[1], 4);
    ASSERT_EQ(result.messages[1].ids[2], 5);
    ASSERT_STREQ(result.messages[1].prefix.c_str(), "R-Group R2");
}

// A delocalised pi system: its charge and its radical are those of the attachment group that holds it.
class IndigoCoreStructureCheckGroupTest : public IndigoCoreTest
{
protected:
    static constexpr int RING_SIZE = 5;
    static constexpr int IRON_CHARGE = 2;

    // A cyclopentadienyl ring with aromatic bonds whose charge is on its group; returns the group.
    static int addDelocalisedCyclopentadienide(Molecule& mol)
    {
        const int first = pi_structures::addAromaticRing(mol, RING_SIZE);
        std::vector<int> atoms(RING_SIZE);
        std::iota(atoms.begin(), atoms.end(), first);
        return pi_structures::addChargedGroup(mol, atoms, -1);
    }

    // An allyl radical with aromatic bonds whose radical is on its group.
    static int addDelocalisedAllylRadical(Molecule& mol)
    {
        const int first = pi_structures::addAromaticChain(mol, {2, 1, 2});
        const int group = pi_structures::addGroup(mol, {first, first + 1, first + 2});
        mol.attachment_groups.group(group).setRadical(RADICAL_DOUBLET);
        return group;
    }

    static StructureChecker::CheckResult check(Molecule& mol, const char* types, const std::vector<int>& atoms = {})
    {
        StructureChecker checker;
        return checker.checkMolecule(mol, types, atoms, std::vector<int>{});
    }
};

TEST_F(IndigoCoreStructureCheckGroupTest, chargedGroupMakesTheStructureCharged)
{
    Molecule mol;
    addDelocalisedCyclopentadienide(mol);

    const auto result = check(mol, "charge");
    ASSERT_EQ(1, result.messages.size());
    EXPECT_EQ(StructureChecker::CheckMessageCode::CHECK_MSG_CHARGE, result.messages[0].code);
}

TEST_F(IndigoCoreStructureCheckGroupTest, groupChargesBalanceTheAtomCharges)
{
    Molecule mol;
    pi_structures::addCharged(mol, ELEM_Fe, IRON_CHARGE);
    addDelocalisedCyclopentadienide(mol);
    addDelocalisedCyclopentadienide(mol);

    EXPECT_TRUE(check(mol, "charge").isEmpty());
}

TEST_F(IndigoCoreStructureCheckGroupTest, groupChargeCountsOnlyWhenTheWholeGroupIsSelected)
{
    Molecule mol;
    addDelocalisedCyclopentadienide(mol);

    EXPECT_TRUE(check(mol, "charge", {0, 1, 2, 3}).isEmpty());
    EXPECT_EQ(1, check(mol, "charge", {0, 1, 2, 3, 4}).messages.size());
}

TEST_F(IndigoCoreStructureCheckGroupTest, radicalOfAGroupIsReportedOnItsAtoms)
{
    Molecule mol;
    addDelocalisedAllylRadical(mol);
    const int methyl = mol.addAtom(ELEM_C);
    mol.setAtomRadical(methyl, RADICAL_DOUBLET);
    addDelocalisedCyclopentadienide(mol);

    const auto result = check(mol, "radicals");
    ASSERT_EQ(1, result.messages.size());
    EXPECT_EQ(StructureChecker::CheckMessageCode::CHECK_MSG_RADICAL, result.messages[0].code);
    EXPECT_EQ((std::vector<int>{0, 1, 2, methyl}), result.messages[0].ids);
}

TEST_F(IndigoCoreStructureCheckGroupTest, groupRadicalCountsOnlyWhenTheWholeGroupIsSelected)
{
    Molecule mol;
    addDelocalisedAllylRadical(mol);

    EXPECT_TRUE(check(mol, "radicals", {0, 1}).isEmpty());
    EXPECT_EQ(1, check(mol, "radicals", {0, 1, 2}).messages.size());
}
