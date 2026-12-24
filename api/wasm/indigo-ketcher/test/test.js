const indigoModuleFn = require('./indigo-ketcher.js')
const assert = require('assert').strict;
const looksSame = require('looks-same');

// Extremely simple test framework, thanks to @sohamkamari (https://github.com/sohamkamani/nodejs-test-without-library)
let tests = []

function test(group, name, fn) {
    tests.push({ group, name, fn })
}

function parseHrtimeToSeconds(hrtime) {
    return (hrtime[0] + (hrtime[1] / 1e9)).toFixed(3);
}

async function run() {
    let succeeded = 0;
    let failed = 0;
    console.log("Starting tests...\n")
    var startTestsTime = process.hrtime();
    for (const t of tests) {
        try {
            var startTestTime = process.hrtime();
            await t.fn()
            const elapsedSeconds = parseHrtimeToSeconds(process.hrtime(startTestTime));
            console.log(`✅ ${t.group}.${t.name} [${elapsedSeconds}s]`);
            succeeded++;
        } catch (e) {
            console.log(`❌ ${t.group}.${t.name}`)
            console.log(e.stack)
            failed++
        }
    }
    const elapsedSeconds = parseHrtimeToSeconds(process.hrtime(startTestsTime));
    const total = succeeded + failed;
    console.log(`\n${total} tests executed in ${elapsedSeconds} seconds. ${succeeded} succeeded, ${failed} failed.`)

    if (failed) {
        process.exit(1);
    }
}

// Tests definition
indigoModuleFn().then(indigo => {
    // Common constants
    const mol_smiles = "C1=CC=CC=C1";
    const mol_smiles_aromatized = "c1ccccc1";
    const qmol_smarts = "[$([NX1-]=[NX2+]=[NX1-]),$([NX1]#[NX2+]-[NX1-2])]";
    const rxn_smiles = "C1=CC=CC=C1.N>>C1=CC=CC=N1.[CH3-]";

    // Aromatize
    {
        test("aromatize", "basic", () => {
            var options = new indigo.MapStringString();
            const aromatized_smiles = indigo.convert(indigo.aromatize(mol_smiles, "molfile", options), "smiles", options);
            assert.equal(aromatized_smiles, mol_smiles_aromatized);
            options.delete();
        });
    }

    // Automap
    {
        test("automap", "basic", () => {
            let options = new indigo.MapStringString();
            assert.doesNotThrow(() => {
                const result = indigo.automap(rxn_smiles, "discard", "molfile", options);
                assert.equal(result.indexOf("$RXN"), 0);
            });
            options.delete();
        });
    }

    // Calculate
    {
        test("calculate", "basic", () => {
            let options = new indigo.MapStringString();
            selected = new indigo.VectorInt();
            const values = JSON.parse(indigo.calculate("C.N.P.O", options, selected));
            assert.equal(values['gross-formula'], "C H4; H3 N; H3 P; H2 O");
            selected.delete();
            options.delete();
        });

        test("calculate", "selected", () => {
            let options = new indigo.MapStringString();
            selected = new indigo.VectorInt();
            let ketfile = `{"root":{"nodes":[{"$ref":"mol0"},{"$ref":"mol1"},{"$ref":"mol2"},{"$ref":"mol3"}],"connections":[],"templates":[]},
"mol0":{"type":"molecule","atoms":[{"label":"C","location":[28,-21,0]}],"stereoFlagPosition":{"x":28,"y":20,"z":0}},
"mol1":{"type":"molecule","atoms":[{"label":"N","location":[30,-21,0],"selected":true}],"stereoFlagPosition":{"x":30,"y":20,"z":0}},
"mol2":{"type":"molecule","atoms":[{"label":"P","location":[28,-19,0],"selected":true}],"stereoFlagPosition":{"x":28,"y":18,"z":0}},
"mol3":{"type":"molecule","atoms":[{"label":"O","location":[31,-19,0]}],"stereoFlagPosition":{"x":31,"y":18,"z":0}}}`
            const values = JSON.parse(indigo.calculate(ketfile, options, selected));
            assert.equal(values['gross-formula'], "H3 N; H3 P");
            selected.delete();
            options.delete();
        });

        test("calculate", "complex", () => {
            let options = new indigo.MapStringString();
            selected = new indigo.VectorInt();
            let ketfile1 = `{"root":{"nodes":[{"$ref":"mol0"},{"$ref":"mol1"},{"$ref":"mol2"},
{"type":"arrow","data":{"mode":"open-angle","pos":[{"x":31,"y":-21,"z":0},{"x":34,"y":-21,"z":0}]}}],"connections":[],"templates":[]},
"mol0":{"type":"molecule","atoms":[{"label":"C","location":[29,-21,0]},{"label":"C","location":[30,-19,0]},{"label":"C","location":[30,-20,0]}],"bonds":[{"type":1,"atoms":[0,1]},{"type":1,"atoms":[1,2]},{"type":1,"atoms":[0,2]}],"stereoFlagPosition":{"x":29,"y":17,"z":0}},
"mol1":{"type":"molecule","atoms":[{"label":"S","location":[28,-22,0]},{"label":"S","location":[28,-20,0]}],"bonds":[{"type":1,"atoms":[0,1]}],"stereoFlagPosition":{"x":29,"y":20,"z":0}},
"mol2":{"type":"molecule","atoms":[{"label":"C","location":[35,-21,0]}]}}`
            assert.deepStrictEqual(
                JSON.parse(indigo.calculate(ketfile1, options, selected)),
                {
                    "molecular-weight": "[42.0809991; 66.1360028] > [16.0429997]",
                    "most-abundant-mass": "[42.0469501; 65.9597914] > [16.0313001]",
                    "monoisotopic-mass": "[42.0469501; 65.9597914] > [16.0313001]",
                    "mass-composition": "[C 85.63 H 14.37; H 3.05 S 96.95] > [C 74.87 H 25.13]",
                    "gross-formula": "[C3 H6; H2 S2] > [C H4]"
                }
            );

            let ketfile2 = `{"root":{"nodes":[{"$ref":"mol0"},{"$ref":"mol1"},{"$ref":"mol2"},
{"type":"arrow","data":{"mode":"open-angle","pos":[{"x":31,"y":-21,"z":0},{"x":34,"y":-21,"z":0}]}}],"connections":[],"templates":[]},
"mol0":{"type":"molecule","atoms":[{"label":"C","location":[29,-21,0]},{"label":"C","location":[30,-19,0]},{"label":"C","location":[30,-20,0]}],"bonds":[{"type":1,"atoms":[0,1]},{"type":1,"atoms":[1,2]},{"type":1,"atoms":[0,2]}],"stereoFlagPosition":{"x":29,"y":17,"z":0}},
"mol1":{"type":"molecule","atoms":[{"label":"S","location":[28,-22,0]},{"label":"S","location":[28,-20,0]}],"bonds":[{"type":1,"atoms":[0,1]}],"stereoFlagPosition":{"x":29,"y":20,"z":0}},
"mol2":{"type":"molecule","atoms":[{"label":"C","location":[35,-21,0],"selected": true}]}}`
            assert.deepStrictEqual(
                JSON.parse(indigo.calculate(ketfile2, options, selected)),
                {
                    "molecular-weight": "16.0429997",
                    "most-abundant-mass": "16.0313001",
                    "monoisotopic-mass": "16.0313001",
                    "mass-composition": "C 74.87 H 25.13",
                    "gross-formula": "C H4"
                }
            );

            let ketfile3 = `{"root":{"nodes":[{"$ref":"mol0"},{"$ref":"mol1"},{"$ref":"mol2"},
{"type":"arrow","data":{"mode":"open-angle","pos":[{"x":31,"y":-21,"z":0},{"x":34,"y":-21,"z":0}]}}],"connections":[],"templates":[]},
"mol0":{"type":"molecule","atoms":[{"label":"C","location":[29,-21,0],"selected": true},{"label":"C","location":[30,-19,0],"selected": true},{"label":"C","location":[30,-20,0],"selected": true}],"bonds":[{"type":1,"atoms":[0,1]},{"type":1,"atoms":[1,2]},{"type":1,"atoms":[0,2]}],"stereoFlagPosition":{"x":29,"y":17,"z":0}},
"mol1":{"type":"molecule","atoms":[{"label":"S","location":[28,-22,0],"selected": true},{"label":"S","location":[28,-20,0],"selected": true}],"bonds":[{"type":1,"atoms":[0,1]}],"stereoFlagPosition":{"x":29,"y":20,"z":0}},
"mol2":{"type":"molecule","atoms":[{"label":"C","location":[35,-21,0]}]}}`
            assert.deepStrictEqual(
                JSON.parse(indigo.calculate(ketfile3, options, selected)),
                {
                    "molecular-weight": "42.0809991; 66.1360028",
                    "most-abundant-mass": "42.0469501; 65.9597914",
                    "monoisotopic-mass": "42.0469501; 65.9597914",
                    "mass-composition": "C 85.63 H 14.37; H 3.05 S 96.95",
                    "gross-formula": "C3 H6; H2 S2"
                }
            );

            // select product and partial reagent
            let ketfile4 = `{"root":{"nodes":[{"$ref":"mol0"},{"$ref":"mol1"},{"$ref":"mol2"},
{"type":"arrow","data":{"mode":"open-angle","pos":[{"x":31,"y":-21,"z":0},{"x":34,"y":-21,"z":0}]}}],"connections":[],"templates":[]},
"mol0":{"type":"molecule","atoms":[{"label":"C","location":[29,-21,0],"selected": true},{"label":"C","location":[30,-19,0],"selected": true},{"label":"C","location":[30,-20,0],"selected": true}],"bonds":[{"type":1,"atoms":[0,1]},{"type":1,"atoms":[1,2]},{"type":1,"atoms":[0,2]}],"stereoFlagPosition":{"x":29,"y":17,"z":0}},
"mol1":{"type":"molecule","atoms":[{"label":"S","location":[28,-22,0]},{"label":"S","location":[28,-20,0]}],"bonds":[{"type":1,"atoms":[0,1]}],"stereoFlagPosition":{"x":29,"y":20,"z":0}},
"mol2":{"type":"molecule","atoms":[{"label":"C","location":[35,-21,0],"selected": true}]}}`
            assert.deepStrictEqual(
                JSON.parse(indigo.calculate(ketfile4, options, selected)),
                {
                    "molecular-weight": "[42.0809991] > [16.0429997]",
                    "most-abundant-mass": "[42.0469501] > [16.0313001]",
                    "monoisotopic-mass": "[42.0469501] > [16.0313001]",
                    "mass-composition": "[C 85.63 H 14.37] > [C 74.87 H 25.13]",
                    "gross-formula": "[C3 H6] > [C H4]"
                }
            );
            selected.delete();
            options.delete();
        })

        test("calculate", "pathway", () => {
            var fs = require('fs');
            const ket = fs.readFileSync("pathway_2859.ket");
            let options = new indigo.MapStringString();
            selected = new indigo.VectorInt();
            const values = indigo.calculate(ket, options, selected);
            // fs.writeFileSync("pathway_2859_calc.json", values);
            const calc_ref = fs.readFileSync("pathway_2859_calc.json");
            assert.equal(values, calc_ref.toString());
            selected.delete();
            options.delete();
        });

        test("calculate", "reaction_undefined", () => {
            var fs = require('fs');
            const ket = fs.readFileSync("undefined_2897.ket");
            let options = new indigo.MapStringString();
            selected = new indigo.VectorInt();
            const values = indigo.calculate(ket, options, selected);
            // fs.writeFileSync("undefined_2897_calc.json", values);
            const calc_ref = fs.readFileSync("undefined_2897_calc.json");
            assert.equal(values, calc_ref.toString());
            selected.delete();
            options.delete();
        });
    }

    // Check
    {
        test("check", "basic", () => {
            let options = new indigo.MapStringString();
            const values = JSON.parse(indigo.check(mol_smiles, "", options));
            assert.equal(values.coord, 'Structure has no atoms coordinates');
            options.delete();
        });

        test("check", "complex", () => {
            let options = new indigo.MapStringString();
            let molfile = `
  SMMXDraw04061618152D

 27 26  2  0  0  0  0  0  0  0999 V2000
    6.5709   -4.1572    0.0000 N   0  3  0  0  0  4  0  0  0  0  0  0
    7.3070   -3.7322    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.0432   -4.1572    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.7793   -3.7322    0.0000 Q   0  0  0  0  0  0  0  0  0  0  0  0
    9.5154   -4.1572    0.0000 A   0  0  0  0  0  0  0  0  0  0  0  0
   10.2515   -3.7322    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   10.9877   -4.1572    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.7238   -3.7322    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   12.4599   -4.1572    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   13.1960   -3.7322    0.0000 C   0  0  3  1  0  0  1  0  0  0  0  0
   13.9321   -4.1572    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   14.6683   -3.7322    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   15.4044   -4.1572    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   16.1405   -3.7322    0.0000 C   0  0  3  0  0  0  0  0  0  0  0  0
   16.8766   -4.1572    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   17.6128   -3.7322    0.0000 C   0  0  3  0  0  0  0  0  0  0  0  0
   18.3489   -4.1572    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   19.0850   -3.7322    0.0000 C   0  4  0  0  0  0  0  0  0  0  0  0
    9.5154   -5.0072    0.0000 C   0  0  3  0  0  0  0  0  0  0  0  0
    8.7793   -5.4322    0.0000 L   0  0  0  0  0  0  0  0  0  0  0  0
   10.2515   -5.4322    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   10.2515   -6.2822    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   10.9877   -6.7072    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   10.9877   -7.5572    0.0000 C   1  0  0  0  0  0  0  0  0  0  0  0
   11.7238   -7.9822    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.7238   -8.8322    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   12.4599   -9.2572    0.0000 L   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0  0  0  0
  2  3  1  0  0  0  0
  3  4  1  0  0  0  0
  4  5  1  0  0  0  0
  5  6  1  0  0  0  0
  6  7  1  0  0  0  0
  7  8  1  0  0  0  0
  8  9  1  0  0  0  0
  9 10  1  0  0  0  0
 10 11  1  0  0  0  0
 11 12  1  0  0  0  0
 12 13  1  0  0  0  0
 13 14  1  0  0  0  0
 14 15  1  0  0  0  0
 15 16  1  0  0  0  0
 16 17  1  0  0  0  0
 17 18  1  0  0  0  0
  5 19  1  0  0  0  0
 19 20  1  0  0  0  0
 19 21  1  0  0  0  0
 21 22  1  0  0  0  0
 22 23  1  0  0  0  0
 23 24  1  0  0  0  0
 24 25  1  0  0  0  0
 25 26  1  0  0  0  0
 26 27  1  0  0  0  0
 20 F    5   6   7   8   9  17
 27 T    5   6   7   5  13  31
M  CHG  1   1   1
M  RAD  3  14   3  16   1  18   2
M  ISO  3   6  24   7   7  24  13
M  RBC  4   6  -1  21   4  23   3  25   2
M  SUB  1  12   2
M  UNS  1   8   1
M  ALS  20  7 F C   N   O   F   Cl  Br  I
M  ALS  27  5 T C   N   B   Al  Ga
M  END
`
            assert.deepStrictEqual(
                JSON.parse(indigo.check(molfile, "", options)),
                {
                    "valence": "Structure contains query features, so valency could not be checked",
                    "radicals": "Structure contains radicals: (13,15,17)",
                    "stereo": "Structure contains stereocenters with undefined stereo configuration",
                    "query": "Structure contains query features",
                    "charge": "Structure has non-zero charge",
                    "isotopes": 'Structure contains atoms with impossible isotopic number: (5,6)',
                    "ambiguous_h": "Structure contains query features, so ambiguous H could not be checked"
                }
            );
            options.delete();
        })
    }

    // CIP
    {
        test("cip", "basic", () => {
            let options = new indigo.MapStringString();
            options.set("ignore-stereochemistry-errors", "true");
            const molfile_cip = indigo.calculateCip("CN1C=C(/C=C2/SC(=S)N(CC([O-])=O)C/2=O)C2=CC=CC=C12", "molfile", options);
            assert(molfile_cip.indexOf("INDIGO_CIP_DESC") !== -1);
            assert(molfile_cip.indexOf("(E)") !== -1);
            options.delete();
        });
    }

    // Clean2D
    {

        test("clean2d", "basic", () => {
            let options = new indigo.MapStringString();
            let selected = new indigo.VectorInt();
            assert.doesNotThrow(() => {
                indigo.clean2d(mol_smiles, "molfile", options, selected)
            });
            selected.delete();
            options.delete();
        });

        test("clean2d", "selected", () => {
            let options = new indigo.MapStringString();
            let selected = new indigo.VectorInt();
            selected.push_back(1);
            selected.push_back(2);
            assert.doesNotThrow(() => {
                indigo.clean2d(mol_smiles, "molfile", options, selected)
            });
            selected.delete();
            options.delete();
        });
    }

    // Delocalize and localize
    {
        // A cyclopentadienide held by an attachment group, with its charged atom at (x, y).
        const ring_at = (x, y, selected) => ({
            type: "molecule",
            atoms: [[0, 0], [-1, 0], [-1.309, -0.951], [-0.5, -1.539], [0.309, -0.951]].map(([dx, dy], idx) => ({
                label: "C",
                location: [x + dx, y + dy, 0],
                ...(idx === 0 ? {charge: -1} : {}),
                ...(selected ? {selected: true} : {})
            })),
            bonds: [
                {type: 1, atoms: [0, 1]},
                {type: 2, atoms: [1, 2]},
                {type: 1, atoms: [2, 3]},
                {type: 2, atoms: [3, 4]},
                {type: 1, atoms: [4, 0]}
            ],
            attachmentGroups: [{id: "0", atoms: [0, 1, 2, 3, 4]}]
        });
        const cyclopentadienide_in_group = JSON.stringify({root: {nodes: [{$ref: "mol0"}]}, mol0: ring_at(0, 0)});

        const REACTANT_X = -8;
        const AGENT_X = 0;
        const PRODUCT_X = 8;
        // The KET lists the product before the agent, the reaction the other way round.
        const reaction_of_rings = product_selected => JSON.stringify({
            root: {
                nodes: [
                    {$ref: "mol0"},
                    {$ref: "mol1"},
                    {$ref: "mol2"},
                    {type: "arrow", data: {mode: "open-angle", pos: [{x: -4, y: 0, z: 0}, {x: 4, y: 0, z: 0}]}}
                ]
            },
            mol0: ring_at(REACTANT_X, 0),
            mol1: ring_at(PRODUCT_X, 0, product_selected),
            mol2: ring_at(AGENT_X, 3)
        });

        const call_with_selection = (operation, struct, atoms) => {
            let options = new indigo.MapStringString();
            let selected = new indigo.VectorInt();
            atoms.forEach(atom => selected.push_back(atom));
            const answer = JSON.parse(indigo[operation](struct, "ket", options, selected));
            selected.delete();
            options.delete();
            return Object.keys(answer).filter(name => name.startsWith("mol")).map(name => answer[name]);
        };
        // The x of every ring whose group took the charge.
        const delocalized_rings = (struct, atoms) => call_with_selection("delocalize", struct, atoms)
            .filter(mol => mol.attachmentGroups[0].charge === -1)
            .map(mol => Math.round(mol.atoms[0].location[0]));

        test("delocalize", "basic", () => {
            let options = new indigo.MapStringString();
            let selected = new indigo.VectorInt();
            const delocalised = JSON.parse(indigo.delocalize(cyclopentadienide_in_group, "ket", options, selected)).mol0;
            assert.equal(delocalised.attachmentGroups[0].charge, -1);
            assert(delocalised.bonds.every(bond => bond.type === 4));
            const localised = JSON.parse(indigo.localize(JSON.stringify({root: {nodes: [{$ref: "mol0"}]}, mol0: delocalised}), "ket", options, selected)).mol0;
            assert.equal(localised.attachmentGroups[0].charge, undefined);
            assert.equal(localised.atoms.filter(atom => atom.charge === -1).length, 1);
            selected.delete();
            options.delete();
        });

        test("delocalize", "selected", () => {
            let options = new indigo.MapStringString();
            let selected = new indigo.VectorInt();
            selected.push_back(0);
            selected.push_back(1);
            selected.push_back(2);
            const untouched = JSON.parse(indigo.delocalize(cyclopentadienide_in_group, "ket", options, selected)).mol0;
            assert.equal(untouched.attachmentGroups[0].charge, undefined);
            assert.equal(untouched.atoms[0].charge, -1);
            selected.delete();
            options.delete();
        });

        test("delocalize", "selected in Ketcher", () => {
            // A methyl added to the first ring after the second one was drawn: Ketcher numbers it last and writes it as
            // the sixth atom of mol0, so its list does not name the atoms of the second ring here.
            const first = ring_at(0, 0);
            first.atoms.push({label: "C", location: [-1.5, 0.866, 0]});
            first.bonds.push({type: 1, atoms: [1, 5]});
            const struct = JSON.stringify({root: {nodes: [{$ref: "mol0"}, {$ref: "mol1"}]}, mol0: first, mol1: ring_at(5, 0, true)});
            assert.deepEqual(delocalized_rings(struct, [5, 6, 7, 8, 9]), [5]);
        });

        test("delocalize", "selected product", () => {
            assert.deepEqual(delocalized_rings(reaction_of_rings(true), [5, 6, 7, 8, 9]), [PRODUCT_X]);
            // Without the marks the list decides, in the order of the reaction.
            assert.deepEqual(delocalized_rings(reaction_of_rings(false), [10, 11, 12, 13, 14]), [PRODUCT_X]);
        });

        test("clean2d", "selected product", () => {
            const locations = mols => mols.map(mol => mol.atoms.map(atom => atom.location));
            const is_moved = (before, after) => before.some((location, idx) =>
                Math.hypot(location[0] - after[idx][0], location[1] - after[idx][1]) > 0.01);
            const reaction = JSON.parse(reaction_of_rings(true));
            reaction.mol1.atoms[3].location[1] -= 1; // a distorted ring, so that the clean-up has something to move
            const [reactant, product, agent] = locations([reaction.mol0, reaction.mol1, reaction.mol2]);
            const cleaned = locations(call_with_selection("clean2d", JSON.stringify(reaction), [5, 6, 7, 8, 9]));
            const ring_near = x => cleaned.find(ring => Math.abs(ring[0][0] - x) < 2);
            assert(is_moved(product, ring_near(PRODUCT_X)));
            assert(!is_moved(reactant, ring_near(REACTANT_X)));
            assert(!is_moved(agent, ring_near(AGENT_X)));
        });

        test("localize", "error", () => {
            let options = new indigo.MapStringString();
            let selected = new indigo.VectorInt();
            const benzene_with_charged_group = JSON.stringify({
                root: {nodes: [{$ref: "mol0"}]},
                mol0: {
                    type: "molecule",
                    atoms: [
                        {label: "C", location: [0, 0, 0]},
                        {label: "C", location: [-1, 0, 0]},
                        {label: "C", location: [-1.5, -0.866, 0]},
                        {label: "C", location: [-1, -1.732, 0]},
                        {label: "C", location: [0, -1.732, 0]},
                        {label: "C", location: [0.5, -0.866, 0]}
                    ],
                    bonds: [
                        {type: 4, atoms: [0, 1]},
                        {type: 4, atoms: [1, 2]},
                        {type: 4, atoms: [2, 3]},
                        {type: 4, atoms: [3, 4]},
                        {type: 4, atoms: [4, 5]},
                        {type: 4, atoms: [5, 0]}
                    ],
                    attachmentGroups: [{id: "0", charge: -1, atoms: [0, 1, 2, 3, 4, 5]}]
                }
            });
            assert.throws(() => {
                indigo.localize(benzene_with_charged_group, "ket", options, selected)
            }, /Electron localisation is not possible for this structure\./);
            selected.delete();
            options.delete();
        });
    }

    // Convert
    {
        test("convert", "molfile2000", () => {
            let options = new indigo.MapStringString();
            options.set('molfile-saving-mode', '2000');
            const molfile_2000 = indigo.convert(mol_smiles, "molfile", options);
            assert(molfile_2000.indexOf("V3000") === -1);
            assert(molfile_2000.indexOf("V2000") !== -1);
            options.delete();
        });

        test("convert", "molfile3000", () => {
            let options = new indigo.MapStringString();
            options.set('molfile-saving-mode', '3000');
            const molfile_2000 = indigo.convert(mol_smiles, "molfile", options);
            assert(molfile_2000.indexOf("V3000") !== -1);
            assert(molfile_2000.indexOf("V2000") === -1);
            options.delete();
        });

        test("convert", "molfile3000_auto", () => {
            let options = new indigo.MapStringString();
            options.set('ignore-stereochemistry-errors', 'true');
            options.set('ignore-bad-valence', 'true');
            options.set('molfile-saving-mode', 'auto');
            const molfile_2000 = indigo.convert(`
  -INDIGO-12082220102D

  0  0  0  0  0  0  0  0  0  0  0 V3000
M  V30 BEGIN CTAB
M  V30 COUNTS 16 17 0 0 0
M  V30 BEGIN ATOM
M  V30 1 C 18.5771 -10.2084 0.0 0
M  V30 2 N 19.5168 -9.86641 0.0 0
M  V30 3 C 19.6905 -8.8816 0.0 0 CFG=2
M  V30 4 C 20.1905 -8.01558 0.0 0
M  V30 5 C 19.6905 -7.14955 0.0 0
M  V30 6 C 18.6905 -7.14955 0.0 0
M  V30 7 C 18.1905 -8.01558 0.0 0
M  V30 8 C 18.6905 -8.8816 0.0 0
M  V30 9 O 18.1905 -9.74763 0.0 0
M  V30 10 C 20.6302 -9.22362 0.0 0
M  V30 11 C 20.8038 -10.2084 0.0 0
M  V30 12 C 21.7435 -10.5504 0.0 0
M  V30 13 C 22.5095 -9.90766 0.0 0
M  V30 14 C 22.3359 -8.92285 0.0 0
M  V30 15 C 21.3962 -8.58083 0.0 0
M  V30 16 Cl 21.2225 -7.59603 0.0 0
M  V30 END ATOM
M  V30 BEGIN BOND
M  V30 1 1 1 2
M  V30 2 1 3 2 CFG=1
M  V30 3 1 3 4
M  V30 4 1 4 5
M  V30 5 1 5 6
M  V30 6 1 6 7
M  V30 7 1 7 8
M  V30 8 1 8 3
M  V30 9 2 8 9
M  V30 10 1 3 10
M  V30 11 2 10 11
M  V30 12 1 11 12
M  V30 13 2 12 13
M  V30 14 1 13 14
M  V30 15 2 14 15
M  V30 16 1 15 10
M  V30 17 1 15 16
M  V30 END BOND
M  V30 BEGIN COLLECTION
M  V30 MDLV30/STERAC1 ATOMS=(1 3)
M  V30 END COLLECTION
M  V30 END CTAB
M  END
`, "molfile", options);
            assert(molfile_2000.indexOf("V3000") !== -1);
            assert(molfile_2000.indexOf("V2000") === -1);
            options.delete();
        });

        test("convert", "rxnfile2000", () => {
            let options = new indigo.MapStringString();
            options.set('molfile-saving-mode', '2000');
            const rxnfile_2000 = indigo.convert(rxn_smiles, "rxnfile", options);
            assert(rxnfile_2000.indexOf("V3000") === -1);
            assert(rxnfile_2000.indexOf("V2000") !== -1);
            options.delete();
        });

        test("convert", "rxnfile3000", () => {
            let options = new indigo.MapStringString();
            options.set('molfile-saving-mode', '3000');
            const rxnfile_3000 = indigo.convert(rxn_smiles, "rxnfile", options);
            assert(rxnfile_3000.indexOf("V3000") !== -1);
            assert(rxnfile_3000.indexOf("V2000") === -1);
            options.delete();
        });

        test("convert", "smiles", () => {
            let options = new indigo.MapStringString();
            const smiles = indigo.convert(mol_smiles, "smiles", options);
            assert.equal(smiles, "C1C=CC=CC=1");
            options.delete();
        });

        test("convert", "rsmiles", () => {
            let options = new indigo.MapStringString();
            const rsmiles = indigo.convert(rxn_smiles, "smiles", options);
            assert.equal(rsmiles, "C1C=CC=CC=1.N>>C1N=CC=CC=1.[CH3-]");
            options.delete();
        });

        test("convert", "smarts", () => {
            let options = new indigo.MapStringString();
            const smarts = indigo.convert(qmol_smarts, "smarts", options);
            assert.equal(smarts, "[$([NX1-]=[NX2+]=[NX1-]),$([NX1]#[NX2+]-[NX1-2])]");
            options.delete();
        });

        test("convert", "cml", () => {
            let options = new indigo.MapStringString();
            const cml = indigo.convert(mol_smiles, "cml", options);
            assert(cml.indexOf("<cml>") !== -1);
            assert(cml.indexOf("<molecule>") !== -1);
            options.delete();
        });

        test("convert", "rcml", () => {
            let options = new indigo.MapStringString();
            const rcml = indigo.convert(rxn_smiles, "cml", options);
            assert(rcml.indexOf("<cml>") !== -1);
            assert(rcml.indexOf("<reaction>") !== -1);
            options.delete();
        });

        test("convert", "inchi", () => {
            let options = new indigo.MapStringString();
            const inchi = indigo.convert(mol_smiles, "inchi", options);
            assert.equal(inchi, "InChI=1S/C6H6/c1-2-4-6-5-3-1/h1-6H");
            options.delete();
        });

        test("convert", "inchi-key", () => {
            let options = new indigo.MapStringString();
            const inchi = indigo.convert(mol_smiles, "inchi-key", options);
            assert.equal(inchi, "UHOVQNZJYSORNB-UHFFFAOYSA-N");
            options.delete();
        });

        test("convert", "inchi-aux", () => {
            let options = new indigo.MapStringString();
            const inchi_aux = indigo.convert(mol_smiles, "inchi-aux", options);
            assert.equal(inchi_aux, "InChI=1S/C6H6/c1-2-4-6-5-3-1/h1-6H\nAuxInfo=1/0/N:1,2,6,3,5,4/E:(1,2,3,4,5,6)/rA:6CCCCCC/rB:d1;s2;d3;s4;s1d5;/rC:;;;;;;");
            options.delete();
        });

        test("convert", "cdx_to_ket", () => {
            let options = new indigo.MapStringString();
            var fs = require('fs');
            const cdx_data = fs.readFileSync("test64.cdx");
            const ket = indigo.convert(cdx_data, "ket", options);
            const ket_data = fs.readFileSync("test64.ket").toString();
            // fs.writeFileSync("test64a1.ket", ket_data);
            assert.equal(ket, ket_data);
            options.delete();
        });

        test("convert", "output-content-type", () => {
            let options = new indigo.MapStringString();
            options.set("output-content-type", "application/json");
            const smiles = indigo.convert(mol_smiles, "smiles", options);
            assert.equal(smiles, '{"struct":"C1C=CC=CC=1","format":"smiles","original_format":"chemical/x-daylight-smiles"}');
            options.delete();
        });

        test("convert", "input-format-smarts-short", () => {
            let options = new indigo.MapStringString();
            options.set("output-content-type", "application/json");
            options.set("input-format", "smarts");
            const smiles = indigo.convert(mol_smiles, "smiles", options);
            assert.equal(smiles, '{"struct":"C1C=CC=CC=1","format":"smiles","original_format":"chemical/x-daylight-smarts"}');
            options.delete();
        });

        test("convert", "input-format-smarts-long", () => {
            let options = new indigo.MapStringString();
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-daylight-smarts");
            const smiles = indigo.convert(mol_smiles, "smiles", options);
            assert.equal(smiles, '{"struct":"C1C=CC=CC=1","format":"smiles","original_format":"chemical/x-daylight-smarts"}');
            options.delete();
        });

        test("convert", "rsmiles-app-json", () => {
            let options = new indigo.MapStringString();
            options.set("output-content-type", "application/json");
            const rsmiles = indigo.convert(rxn_smiles, "smiles", options);
            assert.equal(rsmiles, '{"struct":"C1C=CC=CC=1.N>>C1N=CC=CC=1.[CH3-]","format":"smiles","original_format":"chemical/x-daylight-smiles"}');
            options.delete();
        });

        test("convert", "rsmiles-input-format-smarts", () => {
            let options = new indigo.MapStringString();
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-daylight-smarts");
            const rsmiles = indigo.convert(rxn_smiles, "smiles", options);
            assert.equal(rsmiles, '{"struct":"C1C=CC=CC=1.N>>C1N=CC=CC=1.[CH3-]","format":"smiles","original_format":"chemical/x-daylight-smarts"}');
            options.delete();
        });
        test("convert", "pathway-smarts", () => {
            var fs = require('fs');
            const ket = fs.readFileSync("pathway_2642.ket");
            let options = new indigo.MapStringString();
            const smarts = indigo.convert(ket, "smarts", options);
            assert.equal(smarts, '[#6]1-[#6]-[#6]-[#6]-1.[#6]1-[#6]-[#6]-[#6]-[#6]-[#6]-[#6]-1>>[#6]1-[#6]-[#6]-1')
            options.delete();
        });
        test("convert", "daylight-smiles-via-options", () => {
            var fs = require('fs');
            const ket_3580 = fs.readFileSync("issue_3580.ket").toString();
            let options = new indigo.MapStringString();
            options.set("outputFormat", "chemical/x-daylight-smiles");
            const smiles = indigo.convert(ket_3580, "smiles", options);
            assert.equal(smiles.indexOf("|"), -1, "Daylight SMILES should not contain extended SMILES block (issue #3580)");
            options.delete();
        });
    }

    // valence-mode over the in-process WASM channel.
    //
    // Regression cover for issue #3823: the option had no impact on
    // fold/unfold hydrogens. It reached the Indigo session correctly —
    // indigoSetOptions filters against a deny-list that never contained it —
    // but MoleculeAutoLoader failed to forward it to MoleculeJsonLoader, so KET
    // input, which is what Ketcher actually sends, kept the BIOVIA-2009 model.
    //
    // api/c/tests/unit/tests/loader_options.cpp pins the same expectations at
    // the C-API level. These cases add what it cannot reach: the Emscripten
    // binding, its per-call IndigoSession and its option filter.
    {
        // Verbatim from the issue: a bare, neutral aluminium. Under
        // BIOVIA-2017 it is an intercepted metal, so unfolding adds no H.
        const bare_al_ket = JSON.stringify({
            root: { nodes: [{ $ref: "mol0" }] },
            mol0: { type: "molecule", atoms: [{ label: "Al", location: [0, 0, 0] }] }
        });

        const bare_al_molfile = "\n  Indigo  0000000002D\n\n"
            + "  1  0  0  0  0  0  0  0  0  0999 V2000\n"
            + "    0.0000    0.0000    0.0000 Al  0  0  0  0  0  0  0  0  0  0  0  0\n"
            + "M  END\n";

        function unfoldWithValenceMode(struct, mode) {
            let options = new indigo.MapStringString();
            options.set("valence-mode", mode);
            try {
                return indigo.convert_explicit_hydrogens(struct, "unfold", "smiles", options);
            } finally {
                options.delete();
            }
        }

        test("valence_mode", "metal_ket_biovia_2017_adds_no_hydrogens", () => {
            assert.equal(unfoldWithValenceMode(bare_al_ket, "biovia-2017"), "[Al]");
        });

        test("valence_mode", "metal_ket_biovia_2009_adds_hydrogens", () => {
            // Unfolding materialises implicit hydrogens as separate ATOMS, so
            // the SMILES is the expanded form, not the collapsed [AlH3].
            assert.equal(unfoldWithValenceMode(bare_al_ket, "biovia-2009"), "[Al]([H])([H])[H]");
        });

        test("valence_mode", "ket_and_molfile_agree", () => {
            // The defect was format-specific, so a single-format assertion
            // would have stayed green throughout.
            assert.equal(unfoldWithValenceMode(bare_al_molfile, "biovia-2017"), "[Al]");
            assert.equal(unfoldWithValenceMode(bare_al_molfile, "biovia-2009"), "[Al]([H])([H])[H]");
        });

        test("valence_mode", "default_is_biovia_2009", () => {
            // "default" is an alias for the legacy table, not "let Indigo choose".
            assert.equal(
                unfoldWithValenceMode(bare_al_ket, "default"),
                unfoldWithValenceMode(bare_al_ket, "biovia-2009"));
        });

        test("valence_mode", "saturated_metal_is_mode_independent", () => {
            // Negative control: a SATURATED metal, where interception gives
            // valence = conn and both models agree. This shape was originally
            // mistaken for "the option does nothing".
            const li_h_ket = JSON.stringify({
                root: { nodes: [{ $ref: "mol0" }] },
                mol0: {
                    type: "molecule",
                    atoms: [{ label: "Li", location: [0, 0, 0] }, { label: "H", location: [1.5, 0, 0] }],
                    bonds: [{ type: 1, atoms: [0, 1] }]
                }
            });
            assert.equal(
                unfoldWithValenceMode(li_h_ket, "biovia-2017"),
                unfoldWithValenceMode(li_h_ket, "biovia-2009"));
        });

        test("valence_mode", "invalid_value_is_rejected", () => {
            // The binding forwards unknown values verbatim; the C layer must
            // reject them rather than silently falling back to a default.
            assert.throws(() => unfoldWithValenceMode(bare_al_ket, "not-a-mode"));
        });
    }

    // Convert explicit hydrogens
    {
        test("convert_explicit_hydrogens", "auto", () => {
            let options = new indigo.MapStringString();
            options.set("output-content-type", "application/json");
            const unfold_smiles = indigo.convert_explicit_hydrogens("CC", "auto", "smiles", options);
            assert.equal(unfold_smiles, '{"struct":"C([H])([H])([H])C([H])([H])[H]","format":"smiles","original_format":"chemical/x-daylight-smiles"}');
            const fold_smiles = indigo.convert_explicit_hydrogens("C([H])([H])([H])C([H])([H])[H]", "auto", "smiles", options);
            assert.equal(fold_smiles, '{"struct":"CC","format":"smiles","original_format":"chemical/x-daylight-smiles"}');
            options.delete();
        });

        test("convert_explicit_hydrogens", "fold", () => {
            let options = new indigo.MapStringString();
            options.set("output-content-type", "application/json");
            const fold_smiles = indigo.convert_explicit_hydrogens("C([H])([H])([H])C([H])([H])[H]", "fold", "smiles", options);
            assert.equal(fold_smiles, '{"struct":"CC","format":"smiles","original_format":"chemical/x-daylight-smiles"}');
            options.delete();
        });

        test("convert_explicit_hydrogens", "unfold", () => {
            let options = new indigo.MapStringString();
            options.set("output-content-type", "application/json");
            const unfold_smiles = indigo.convert_explicit_hydrogens("CC", "unfold", "smiles", options);
            assert.equal(unfold_smiles, '{"struct":"C([H])([H])([H])C([H])([H])[H]","format":"smiles","original_format":"chemical/x-daylight-smiles"}');
            options.delete();
        });

        test("convert_explicit_hydrogens", "auto_with_single_h", () => {
            let options = new indigo.MapStringString();
            options.set("output-content-type", "application/json");
            const unfold_smiles = indigo.convert_explicit_hydrogens("CC.[HH]", "auto", "smiles", options);
            assert.equal(unfold_smiles, '{"struct":"C([H])([H])([H])C([H])([H])[H].[H][H]","format":"smiles","original_format":"chemical/x-daylight-smiles"}');
            const fold_smiles = indigo.convert_explicit_hydrogens("C([H])([H])([H])C([H])([H])[H].[H][H]", "auto", "smiles", options);
            assert.equal(fold_smiles, '{"struct":"CC.[HH]","format":"smiles","original_format":"chemical/x-daylight-smiles"}');
            options.delete();
        });

        test("convert_explicit_hydrogens", "auto_single_h", () => {
            let options = new indigo.MapStringString();
            options.set("output-content-type", "application/json");
            const unfold_smiles = indigo.convert_explicit_hydrogens("[HH]", "auto", "smiles", options);
            assert.equal(unfold_smiles, '{"struct":"[H][H]","format":"smiles","original_format":"chemical/x-daylight-smiles"}');
            const fold_smiles = indigo.convert_explicit_hydrogens("[H][H]", "auto", "smiles", options);
            assert.equal(fold_smiles, '{"struct":"[HH]","format":"smiles","original_format":"chemical/x-daylight-smiles"}');
            options.delete();
        });



    }

    // Dearomatize
    {
        test("dearomatize", "basic", () => {
            let options = new indigo.MapStringString();
            const dearomatized_smiles = indigo.convert(indigo.dearomatize(mol_smiles_aromatized, "molfile", options), "smiles", options);
            assert.equal(dearomatized_smiles, "C1C=CC=CC=1");
            options.delete();
        });

        test("dearomatize", "query_mol", () => {
            let options = new indigo.MapStringString();
            const dearomatized_smiles = indigo.convert(indigo.dearomatize(mol_smiles_aromatized, "molfile", options), "smiles", options);
            assert.equal(dearomatized_smiles, "C1C=CC=CC=1");
            options.delete();
        });
    }

    // Layout
    {
        test("layout", "basic", () => {
            let options = new indigo.MapStringString();
            assert(indigo.layout(mol_smiles, "molfile", options).indexOf("-1.0") !== -1);
            options.delete();
        });
    }

    {
        test("layout", "smiles-ket", () => {
            const input_str = "CCC";
            let options = new indigo.MapStringString();
            options.set('aromatize-skip-superatoms', 'true');
            options.set('dearomatize-on-load', 'false');
            options.set('gross-formula-add-rsites', 'true');
            options.set('ignore-no-chiral-flag', 'false');
            options.set('ignore-stereochemistry-errors', 'true');
            options.set('input-format', "chemical/x-unknown");
            options.set('mass-skip-error-on-pseudoatoms', 'false');
            options.set('output-content-type', "application/json");
            options.set('smart-layout', 'true');
            let ket = indigo.layout(input_str, "ket", options);
            options.delete();
            assert(true);
        });
    }

    // Render
    {
        test("render", "svg", () => {
            let options = new indigo.MapStringString();
            options.set("render-output-format", "svg");
            const svg = Buffer.from(indigo.render(mol_smiles, options), "base64").toString();
            assert(svg.indexOf("<svg") !== -1);
            options.delete();
        });

        test("render", "png", () => {
            let options = new indigo.MapStringString();
            options.set("render-output-format", "png");
            const png = Buffer.from(indigo.render(mol_smiles, options), "base64");
            assert(png[0] === 137);
            assert(png[1] === 80);
            assert(png[2] === 78);
            assert(png[3] === 71);
            assert(png[4] === 13);
            assert(png[5] === 10);
            assert(png[6] === 26);
            assert(png[7] === 10);
            options.delete();
        });

        test("render", "pdf", () => {
            let options = new indigo.MapStringString();
            options.set("render-output-format", "pdf");
            const pdf = Buffer.from(indigo.render(mol_smiles, options), "base64").toString();
            assert(pdf.indexOf("%PDF-") !== -1);
            options.delete();
        });

        // TODO: check if looksSame() works correctly for svg files
        // test("render", "utf8_svg", async () => {
        //     let options = new indigo.MapStringString();
        //     options.set("render-output-format", "svg");
        //     var fs = require('fs');
        //     const ket_data = fs.readFileSync("test_symbols_4_styles_2_sizes.ket");
        //     const svg = Buffer.from(indigo.render(ket_data, options), "base64");
        //     fs.writeFileSync("utf8_out.svg",svg);
        //     const {equal} = await looksSame('utf8_ref.svg', 'utf8_out.svg');
        //     assert(equal);
        //     options.delete();
        // });

        test("render", "utf8_png", async () => {
            let options = new indigo.MapStringString();
            options.set("render-output-format", "png");
            options.set("render-background-color", "1,1,1");
            var fs = require('fs');
            const ket_data = fs.readFileSync("test_symbols_4_styles_2_sizes.ket");
            const png = Buffer.from(indigo.render(ket_data, options), "base64");
            fs.writeFileSync("utf8_out.png", png);
            const { equal } = await looksSame('utf8_ref.png', 'utf8_out.png');
            assert(equal);
            options.delete();
        });

        test("render", "ketcher_elliptical_arrow", async () => {
            let options = new indigo.MapStringString();
            options.set("render-output-format", "png");
            options.set("render-background-color", "1,1,1");
            var fs = require('fs');
            const ket_data = fs.readFileSync("ketcher_elliptical_arrow.ket");
            const png = Buffer.from(indigo.render(ket_data, options), "base64");
            fs.writeFileSync("ketcher_elliptical_arrow_out.png", png);
            const { equal } = await looksSame('ketcher_elliptical_arrow_ref.png', 'ketcher_elliptical_arrow_out.png');
            assert(equal);
            options.delete();
        });

        test("render", "ketcher_text_panel_regular", async () => {
            let options = new indigo.MapStringString();
            options.set("render-output-format", "png");
            options.set("render-background-color", "1,1,1");
            var fs = require('fs');
            const ket_data = fs.readFileSync("ketcher_text_panel_test_regular.ket");
            const png = Buffer.from(indigo.render(ket_data, options), "base64");
            fs.writeFileSync("ketcher_text_panel_regular_out.png", png);
            const { equal } = await looksSame('ketcher_text_panel_regular_ref.png', 'ketcher_text_panel_regular_out.png');
            assert(equal);
            options.delete();
        });

        test("render", "ketcher_text_panel_bold", async () => {
            let options = new indigo.MapStringString();
            options.set("render-output-format", "png");
            options.set("render-background-color", "1,1,1");
            var fs = require('fs');
            const ket_data = fs.readFileSync("ketcher_text_panel_test_bold.ket");
            const png = Buffer.from(indigo.render(ket_data, options), "base64");
            fs.writeFileSync("ketcher_text_panel_bold_out.png", png);
            const { equal } = await looksSame('ketcher_text_panel_bold_ref.png', 'ketcher_text_panel_bold_out.png');
            assert(equal);
            options.delete();
        });

        test("render", "ketcher_text_panel_italic", async () => {
            let options = new indigo.MapStringString();
            options.set("render-output-format", "png");
            options.set("render-background-color", "1,1,1");
            var fs = require('fs');
            const ket_data = fs.readFileSync("ketcher_text_panel_test_italic.ket");
            const png = Buffer.from(indigo.render(ket_data, options), "base64");
            fs.writeFileSync("ketcher_text_panel_italic_out.png", png);
            const { equal } = await looksSame('ketcher_text_panel_italic_ref.png', 'ketcher_text_panel_italic_out.png');
            assert(equal);
            options.delete();
        });

        test("render", "ketcher_text_panel_bold_italic", async () => {
            let options = new indigo.MapStringString();
            options.set("render-output-format", "png");
            options.set("render-background-color", "1,1,1");
            var fs = require('fs');
            const ket_data = fs.readFileSync("ketcher_text_panel_test_bold_italic.ket");
            const png = Buffer.from(indigo.render(ket_data, options), "base64");
            fs.writeFileSync("ketcher_text_panel_bold_italic_out.png", png);
            const { equal } = await looksSame('ketcher_text_panel_bold_italic_ref.png', 'ketcher_text_panel_bold_italic_out.png');
            assert(equal);
            options.delete();
        });

        test("render", "custom_font", async () => {
            let options = new indigo.MapStringString();
            options.set("render-output-format", "png");
            options.set("render-background-color", "1,1,1");
            var fs = require('fs');
            const font_data = fs.readFileSync("fonts/Almendra-Regular.ttf").toString("base64");
            const fonts = JSON.stringify([{ name: "Almendra-Regular", data: font_data }]);
            options.set("render-fonts", fonts);
            const ket_data = fs.readFileSync("ketcher_custom_font_test.ket");
            const png = Buffer.from(indigo.render(ket_data, options), "base64");
            fs.writeFileSync("custom_font_out.png", png);
            const { equal } = await looksSame('custom_font_ref.png', 'custom_font_out.png');
            assert(equal);
            options.delete();
        });
    }

    // Throws
    {
        test("throws", "wrong_compound", () => {
            let options = new indigo.MapStringString();
            assert.throws(() => {
                indigo.convert("C1C2", "molfile", options);
            });
            options.delete();
        });

        test("throws", "wrong_format", () => {
            let options = new indigo.MapStringString();
            assert.throws(() => {
                indigo.convert(mol_smiles, "smils", options);
            });
            options.delete();
        });

        test("throws", "wrong_options", () => {
            let options = new indigo.MapStringString();
            options.set("bool", "1");
            assert.throws(() => {
                indigo.convert(mol_smiles, "smiles", options);
            });
            options.delete();
        });

        test("throws", "wrong_input_format_3220", () => {
            let options = new indigo.MapStringString();
            options.set("input-format", "chemical/x-mdl-molfile");
            assert.throws(() => {
                indigo.convert("sdfsdfsd", "ket", options);
            });
            options.delete();
        });

        test("throws", "wrong_selected", () => {
            let options = new indigo.MapStringString();
            const selected = [1, 2];
            assert.throws(() => {
                indigo.clean2d(mol_smiles, options, selected)
            });
            options.delete();
        });
    }

    // Version
    {
        test("version", "basic", () => {
            assert(indigo.version().indexOf("wasm") !== -1);
        });
    }

    // Version Info
    {
        test("versionInfo", "basic", () => {
            assert(indigo.versionInfo().indexOf("wasm") !== -1);
        });
    }

    // reactionComponents
    {
        test("reactionComponents", "basic", () => {
            let options = new indigo.MapStringString();
            assert.deepStrictEqual(JSON.parse(indigo.reactionComponents("C>O>N |$Carbon;Oxygen;Nitrogen$|", options)), {
                "reactants": ["C |$Carbon$|"],
                "catalysts": ["O |$Oxygen$|"],
                "products": ["N |$Nitrogen$|"]
            });
            options.delete();
        });
        test("reactionComponents", "complex_1", () => {
            let options = new indigo.MapStringString();
            assert.deepStrictEqual(JSON.parse(indigo.reactionComponents("[#6:1][C:2](=[O:3])[OH1:4].[C:5][N:6]>>[#6:1][C:2](=[O:3])[N:6][C:5] |$R1;;;OH;R2;NHR3;R1;;;NR3;R2$|", options)), {
                "reactants": ["CC([OH])=O |$R1;;OH;$|", "CN |$R2;NHR3$|"],
                "catalysts": [],
                "products": ["CC(NC)=O |$R1;;NR3;R2;$|"]
            });
            assert.deepStrictEqual(JSON.parse(indigo.reactionComponents("[#6:1][C:2](=[O:3])[OH1:4].[C:5][N:6]>>[#6:1][C:2](=[O:3])[N:6][C:5] |$R1;;;OH;R2;NHR3;R1;;;NR3;R2$|", options)), {
                "reactants": ["CC([OH])=O |$R1;;OH;$|", "CN |$R2;NHR3$|"],
                "catalysts": [],
                "products": ["CC(NC)=O |$R1;;NR3;R2;$|"]
            });
            options.delete();
        });
    }

    // RNA/DNA/PEPTIDE
    {
        test("PEPTIDE", "basic", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("monomerLibrary", monomersLib);
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-peptide-sequence");
            const peptide_seq_ref = "ACDEFGHIKLMNOPQRSRUVWY";
            const peptide_ket = indigo.convert(peptide_seq_ref, "ket", options);
            // fs.writeFileSync("peptide_ref.ket", peptide_ket);
            const peptide_ket_ref = fs.readFileSync("peptide_ref.ket");
            assert.equal(peptide_ket, peptide_ket_ref.toString());

            const peptide_seq = indigo.convert(peptide_seq_ref, "sequence", options);
            // fs.writeFileSync("peptide_ref.seq", peptide_seq);
            const peptide_seq_ref1 = fs.readFileSync("peptide_ref.seq");
            assert.equal(peptide_seq, peptide_seq_ref1.toString());
            options.delete();
            // test autodetect
            let ad_options = new indigo.MapStringString();
            ad_options.set("output-content-type", "application/json");
            ad_options.set("monomerLibrary", monomersLib);
            const res2 = indigo.convert(peptide_seq_ref, "ket", ad_options);
            assert.equal(res2, peptide_ket_ref.toString());
            ad_options.delete();
            const bug2816_seq = "ACDGHIKMNRSRUVWY";
            let ad2_options = new indigo.MapStringString();
            ad2_options.set("output-content-type", "application/json");
            ad2_options.set("monomerLibrary", monomersLib);
            ad2_options.set("sequence-type", "DNA");
            const res3 = indigo.convert(bug2816_seq, "ket", ad2_options);
            // fs.writeFileSync("peptide_2816_ref.ket", res3);
            const peptide_2816_ref = fs.readFileSync("peptide_2816_ref.ket");
            assert.equal(res3, peptide_2816_ref.toString());
            ad2_options.delete();
        });
    }

    {
        test("PEPTIDE-3-LETTER", "basic", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("monomerLibrary", monomersLib);
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-peptide-sequence-3-letter");
            const peptide_seq_ref = "AlaCysAspGluPheGlyHisIleLysLeuMetAsnPylProGlnArgSerArgSecValTrpTyr";
            const peptide_ket = JSON.parse(indigo.convert(peptide_seq_ref, "ket", options)).struct;
            // fs.writeFileSync("peptide_ref_3_letter.ket", peptide_ket);
            const peptide_ket_ref = fs.readFileSync("peptide_ref_3_letter.ket");
            assert.equal(peptide_ket, peptide_ket_ref.toString());

            options.set("input-format", "application/json");
            options.set("output-content-type", "chemical/x-peptide-sequence-3-letter");
            const peptide_seq = indigo.convert(peptide_ket_ref.toString(), "chemical/x-peptide-sequence-3-letter", options);
            assert.equal(peptide_seq, peptide_seq_ref);
            options.set("output-content-type", "peptide-sequence-3-letter");
            const peptide_seq1 = indigo.convert(peptide_ket_ref.toString(), "peptide-sequence-3-letter", options);
            assert.equal(peptide_seq1, peptide_seq_ref);
            options.delete();
            // test autodetect
            let ad_options = new indigo.MapStringString();
            ad_options.set("output-content-type", "application/json");
            ad_options.set("monomerLibrary", monomersLib);
            const res2 = JSON.parse(indigo.convert(peptide_seq_ref, "peptide-sequence-3-letter", ad_options)).struct;
            assert.equal(res2, peptide_seq_ref);
            ad_options.set("sequence-type", "PEPTIDE");
            const res3 = JSON.parse(indigo.convert(peptide_seq_ref, "peptide-sequence-3-letter", ad_options)).struct;
            assert.equal(res3, peptide_seq_ref);
            ad_options.delete();
        });
    }

    {
        test("RNA", "basic", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("monomerLibrary", monomersLib);
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-rna-sequence");
            const rna_seq_ref = "ACGTU";
            const rna_ket = indigo.convert(rna_seq_ref, "ket", options);
            // fs.writeFileSync("rna_ref.ket", rna_ket);
            const rna_ket_ref = fs.readFileSync("rna_ref.ket");
            assert.equal(rna_ket, rna_ket_ref.toString());

            const rna_seq = indigo.convert(rna_seq_ref, "sequence", options);
            // fs.writeFileSync("rna_ref.seq", rna_seq);
            const rna_seq_ref1 = fs.readFileSync("rna_ref.seq");
            assert.equal(rna_seq, rna_seq_ref1.toString());
            options.delete();
            // test autodetect
            let ad_options = new indigo.MapStringString();
            ad_options.set("output-content-type", "application/json");
            ad_options.set("monomerLibrary", monomersLib);
            ad_options.set("sequence-type", "RNA");
            const res2 = indigo.convert(rna_seq_ref, "sequence", ad_options);
            assert.equal(res2, rna_seq_ref1.toString());
            ad_options.delete();
            const bug2816_seq = "ACDGHKMNRSRUVWY";
            let ad2_options = new indigo.MapStringString();
            ad2_options.set("output-content-type", "application/json");
            ad2_options.set("monomerLibrary", monomersLib);
            ad2_options.set("sequence-type", "RNA");
            const res3 = indigo.convert(bug2816_seq, "ket", ad2_options);
            // fs.writeFileSync("rna_2816_ref.ket", res3);
            const rna_2816_ref = fs.readFileSync("rna_2816_ref.ket");
            assert.equal(res3, rna_2816_ref.toString());
            ad2_options.delete();
            const bug2832_seq = "NBDHKWY";
            let ad3_options = new indigo.MapStringString();
            ad3_options.set("output-content-type", "application/json");
            ad3_options.set("monomerLibrary", monomersLib);
            ad3_options.set("sequence-type", "RNA");
            const res4 = indigo.convert(bug2832_seq, "ket", ad3_options);
            // fs.writeFileSync("rna_2832_ref.ket", res4);
            const rna_2832_ref = fs.readFileSync("rna_2832_ref.ket");
            assert.equal(res4, rna_2832_ref.toString());
            ad3_options.delete();
        });

    }

    {
        test("DNA", "basic", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("monomerLibrary", monomersLib);
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-dna-sequence");
            const dna_seq_ref = "ACGTU";
            const dna_ket = indigo.convert(dna_seq_ref, "ket", options);
            // fs.writeFileSync("dna_ref.ket", dna_ket);
            const dna_ket_ref = fs.readFileSync("dna_ref.ket");
            assert.equal(dna_ket, dna_ket_ref.toString());

            const dna_seq = indigo.convert(dna_seq_ref, "sequence", options);
            // fs.writeFileSync("dna_ref.seq", dna_seq);
            const dna_seq_ref1 = fs.readFileSync("dna_ref.seq");
            assert.equal(dna_seq, dna_seq_ref1.toString());
            options.delete();
            // test autodetect
            let ad_options = new indigo.MapStringString();
            ad_options.set("output-content-type", "application/json");
            ad_options.set("monomerLibrary", monomersLib);
            ad_options.set("sequence-type", "DNA");
            const res2 = indigo.convert(dna_seq_ref, "sequence", ad_options);
            assert.equal(res2, dna_seq_ref1.toString());
            ad_options.delete();
            const bug2816_seq = "ACDGHKMNRSRUVWY";
            let ad2_options = new indigo.MapStringString();
            ad2_options.set("output-content-type", "application/json");
            ad2_options.set("monomerLibrary", monomersLib);
            ad2_options.set("sequence-type", "DNA");
            const res3 = indigo.convert(bug2816_seq, "ket", ad2_options);
            // fs.writeFileSync("dna_2816_ref.ket", res3);
            const dna_2816_ref = fs.readFileSync("dna_2816_ref.ket");
            assert.equal(res3, dna_2816_ref.toString());
            ad2_options.delete();
        });

    }

    {
        test("PEPTIDE-FASTA", "basic", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("monomerLibrary", monomersLib);
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-peptide-fasta");
            const fasta = fs.readFileSync("test_peptide.fasta");
            const peptide_ket = indigo.convert(fasta, "ket", options);
            const peptide_fasta = indigo.convert(fasta, "fasta", options);

            // fs.writeFileSync("test_peptide_ref.ket", peptide_ket);
            // fs.writeFileSync("test_peptide_ref.fasta", peptide_fasta);

            const peptide_ket_ref = fs.readFileSync("test_peptide_ref.ket");
            const peptide_fasta_ref = fs.readFileSync("test_peptide_ref.fasta");

            assert.equal(peptide_ket, peptide_ket_ref.toString());
            assert.equal(peptide_fasta, peptide_fasta_ref.toString());

            options.delete();
            //test autodetection
            let options2 = new indigo.MapStringString();
            options2.set("monomerLibrary", monomersLib);
            options2.set("output-content-type", "application/json");
            const peptide_ket2 = indigo.convert(fasta, "ket", options2);
            assert.equal(peptide_ket, peptide_ket_ref.toString());
        });
    }

    {
        test("RNA-FASTA", "basic", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("monomerLibrary", monomersLib);
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-rna-fasta");
            const fasta = fs.readFileSync("test_rna.fasta");
            const rna_ket = indigo.convert(fasta, "ket", options);
            const rna_fasta = indigo.convert(fasta, "fasta", options);

            // fs.writeFileSync("test_rna_ref.ket", rna_ket);
            // fs.writeFileSync("test_rna_ref.fasta", rna_fasta);

            const rna_ket_ref = fs.readFileSync("test_rna_ref.ket");
            const rna_fasta_ref = fs.readFileSync("test_rna_ref.fasta");

            assert.equal(rna_ket, rna_ket_ref.toString());
            assert.equal(rna_fasta, rna_fasta_ref.toString());

            options.delete();
            //test autodetection
            let options2 = new indigo.MapStringString();
            options2.set("monomerLibrary", monomersLib);
            options2.set("output-content-type", "application/json");
            options2.set("sequence-type", "RNA");
            const rna_ket2 = indigo.convert(fasta, "ket", options2);
            assert.equal(rna_ket2, rna_ket_ref.toString());
        });
    }

    {
        test("DNA-FASTA", "basic", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("monomerLibrary", monomersLib);
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-dna-fasta");
            const fasta = fs.readFileSync("test_dna.fasta");
            const dna_ket = indigo.convert(fasta, "ket", options);
            const dna_fasta = indigo.convert(fasta, "fasta", options);

            // fs.writeFileSync("test_dna_ref.ket", dna_ket);
            // fs.writeFileSync("test_dna_ref.fasta", dna_fasta);

            const dna_ket_ref = fs.readFileSync("test_dna_ref.ket");
            const dna_fasta_ref = fs.readFileSync("test_dna_ref.fasta");

            assert.equal(dna_ket, dna_ket_ref.toString());
            assert.equal(dna_fasta, dna_fasta_ref.toString());

            options.delete();
            //test autodetection
            let options2 = new indigo.MapStringString();
            options2.set("monomerLibrary", monomersLib);
            options2.set("output-content-type", "application/json");
            options2.set("sequence-type", "DNA");
            const dna_ket2 = indigo.convert(fasta, "ket", options2);
            assert.equal(dna_ket2, dna_ket_ref.toString());
        });
    }

    {
        test("IDT", "basic", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-idt");
            options.set("monomerLibrary", monomersLib);
            const idt = "/5Phos/mA*mGC/i2MOErA//3Phos/";
            var startTestTime = process.hrtime();
            const res1 = indigo.convert(idt, "ket", options);
            const elapsedSeconds = parseHrtimeToSeconds(process.hrtime(startTestTime));
            assert.equal(elapsedSeconds < 2, true);
            const res = indigo.convert(idt, "ket", options); // convert second time to check issue with wrong library reload
            const res_ket = JSON.parse(res).struct;
            // fs.writeFileSync("idt_maxmgc.ket", res_ket);
            const res_ket_ref = fs.readFileSync("idt_maxmgc.ket");
            assert.equal(res_ket, res_ket_ref.toString().trim());
            let save_options = new indigo.MapStringString();
            save_options.set("output-content-type", "application/json");
            save_options.set("input-format", "chemical/x-indigo-ket");
            save_options.set("monomerLibrary", monomersLib);
            const res_idt = JSON.parse(indigo.convert(res_ket, "idt", save_options)).struct;
            assert.equal(idt, res_idt);
            options.delete();
            save_options.delete();
            // check autodetect
            let ad_options = new indigo.MapStringString();
            ad_options.set("output-content-type", "application/json");
            ad_options.set("monomerLibrary", monomersLib);
            const res2 = indigo.convert(idt, "ket", ad_options);
            const res2_ket = JSON.parse(res2).struct;
            assert.equal(res2_ket, res_ket_ref.toString().trim());
            ad_options.delete()
        });
    }

    {
        test("HELM", "basic", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            // test autodetect
            options.set("output-content-type", "application/json");
            options.set("monomerLibrary", monomersLib);
            const helm = "RNA1{P.[mR](A)[sP].[mR](G)P.[dR](C)P.[MOE](A)P.P}$$$$V2.0";
            const res = indigo.convert(helm, "ket", options);
            const res_ket = JSON.parse(res).struct;
            // fs.writeFileSync("helm_maxmgc.ket", res_ket);
            const res_ket_ref = fs.readFileSync("helm_maxmgc.ket");
            assert.equal(res_ket, res_ket_ref.toString().trim());
            options.delete();
        });
    }

    {
        test("BILN", "basic", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-biln");
            options.set("monomerLibrary", monomersLib);
            const biln = "A-K";
            const res = indigo.convert(biln, "ket", options);
            const res_ket = JSON.parse(res).struct;
            // round-trip: KET -> BILN
            let save_options = new indigo.MapStringString();
            save_options.set("output-content-type", "application/json");
            save_options.set("input-format", "chemical/x-indigo-ket");
            save_options.set("monomerLibrary", monomersLib);
            const res_biln = JSON.parse(indigo.convert(res_ket, "biln", save_options)).struct;
            assert.equal(res_biln, biln);
            // round-trip: KET -> HELM
            const res_helm = JSON.parse(indigo.convert(res_ket, "helm", save_options)).struct;
            assert.equal(res_helm, "PEPTIDE1{A.K}$$$$V2.0");
            options.delete();
            save_options.delete();
        });
    }

    {
        test("BILN", "underscore_alias", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-biln");
            options.set("monomerLibrary", monomersLib);
            const biln = "A-1Nal-Cys_Bn-C";
            const res = indigo.convert(biln, "helm", options);
            const res_helm = JSON.parse(res).struct;
            assert.equal(res_helm, "PEPTIDE1{A.[1Nal].[Cys_Bn].C}$$$$V2.0");
            options.delete();
        });
    }

    {
        test("BILN", "bracketed_alias", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-biln");
            options.set("monomerLibrary", monomersLib);
            const biln = "A-[D-1Nal]-[Cys_Bn]-[C]";
            const res = indigo.convert(biln, "helm", options);
            const res_helm = JSON.parse(res).struct;
            assert.equal(res_helm, "PEPTIDE1{A.[D-1Nal].[Cys_Bn].C}$$$$V2.0");
            options.delete();
        });
    }

    {
        test("BILN", "cycle_canonical", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-biln");
            options.set("monomerLibrary", monomersLib);
            const biln = "D(1,2)-C-A-E(1,1)";
            const ket = JSON.parse(indigo.convert(biln, "ket", options)).struct;
            let save_options = new indigo.MapStringString();
            save_options.set("output-content-type", "application/json");
            save_options.set("input-format", "chemical/x-indigo-ket");
            save_options.set("monomerLibrary", monomersLib);
            const res_biln = JSON.parse(indigo.convert(ket, "biln", save_options)).struct;
            assert.equal(res_biln, "A(1,1)-C-D-E(1,2)");
            options.delete();
            save_options.delete();
        });
    }

    {
        test("BILN", "nonbackbone_bond_order", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-biln");
            options.set("monomerLibrary", monomersLib);
            const biln = "A-[Test-6-Ch](1,4)(2,3)-C.D(2,1).E(1,2)";
            const ket = JSON.parse(indigo.convert(biln, "ket", options)).struct;
            let save_options = new indigo.MapStringString();
            save_options.set("output-content-type", "application/json");
            save_options.set("input-format", "chemical/x-indigo-ket");
            save_options.set("monomerLibrary", monomersLib);
            const res_biln = JSON.parse(indigo.convert(ket, "biln", save_options)).struct;
            assert.equal(res_biln, "A-[Test-6-Ch](1,3)(2,4)-C.D(1,1).E(2,2)");
            options.delete();
            save_options.delete();
        });
    }

    {
        test("BILN", "cycle_with_extra_bond_order", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-biln");
            options.set("monomerLibrary", monomersLib);
            const biln = "C(1,1)(2,3)-C-C(2,3)-C(1,2)";
            const ket = JSON.parse(indigo.convert(biln, "ket", options)).struct;
            let save_options = new indigo.MapStringString();
            save_options.set("output-content-type", "application/json");
            save_options.set("input-format", "chemical/x-indigo-ket");
            save_options.set("monomerLibrary", monomersLib);
            const res_biln = JSON.parse(indigo.convert(ket, "biln", save_options)).struct;
            assert.equal(res_biln, "C(1,1)-C(2,3)-C-C(1,2)(2,3)");
            options.delete();
            save_options.delete();
        });
    }

    {
        test("BILN", "valid_large_bond_ids", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-biln");
            options.set("monomerLibrary", monomersLib);
            const biln = "A-C(7563,3)-D(3,3)-E.F-G-H(7563,3)-I-K(3,3)";
            const ket = JSON.parse(indigo.convert(biln, "ket", options)).struct;
            let save_options = new indigo.MapStringString();
            save_options.set("output-content-type", "application/json");
            save_options.set("input-format", "chemical/x-indigo-ket");
            save_options.set("monomerLibrary", monomersLib);
            const res_biln = JSON.parse(indigo.convert(ket, "biln", save_options)).struct;
            assert.equal(res_biln, "F-G-H(1,3)-I-K(2,3).A-C(1,3)-D(2,3)-E");
            options.delete();
            save_options.delete();
        });
    }

    {
        test("BILN", "mid_chain_chem", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-biln");
            options.set("monomerLibrary", monomersLib);
            const biln = "A-PEG2-A";
            const ket = JSON.parse(indigo.convert(biln, "ket", options)).struct;
            let save_options = new indigo.MapStringString();
            save_options.set("output-content-type", "application/json");
            save_options.set("input-format", "chemical/x-indigo-ket");
            save_options.set("monomerLibrary", monomersLib);
            const res_biln = JSON.parse(indigo.convert(ket, "biln", save_options)).struct;
            assert.equal(res_biln, biln);
            options.delete();
            save_options.delete();
        });
    }

    {
        test("BILN", "multi_chain_chem_cross_link", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-biln");
            options.set("monomerLibrary", monomersLib);
            const biln = "A-PEG2-C(1,3).D-PEG2-E(1,3)";
            const ket = JSON.parse(indigo.convert(biln, "ket", options)).struct;
            let save_options = new indigo.MapStringString();
            save_options.set("output-content-type", "application/json");
            save_options.set("input-format", "chemical/x-indigo-ket");
            save_options.set("monomerLibrary", monomersLib);
            const res_biln = JSON.parse(indigo.convert(ket, "biln", save_options)).struct;
            assert.equal(res_biln, biln);
            options.delete();
            save_options.delete();
        });
    }

    {
        test("BILN", "custom_chem_without_biln_code_error", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-helm");
            options.set("monomerLibrary", monomersLib);
            const ket = JSON.parse(indigo.convert("CHEM1{[qweqwe]}$$$$V2.0", "ket", options)).struct;
            let save_options = new indigo.MapStringString();
            save_options.set("output-content-type", "application/json");
            save_options.set("input-format", "chemical/x-indigo-ket");
            save_options.set("monomerLibrary", monomersLib);
            assert.throws(() => {
                indigo.convert(ket, "biln", save_options);
            }, /Only amino acids and CHEMs with BILN codes/);
            options.delete();
            save_options.delete();
        });
    }

    {
        test("BILN", "chem_with_biln_code", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-helm");
            options.set("monomerLibrary", monomersLib);
            const res = indigo.convert("CHEM1{[PEG-2]}$$$$V2.0", "biln", options);
            const res_biln = JSON.parse(res).struct;
            assert.equal(res_biln, "PEG2");
            options.delete();
        });
    }

    {
        test("BILN", "helm_alias_to_biln_alias", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-helm");
            options.set("monomerLibrary", monomersLib);
            const res = indigo.convert("PEPTIDE1{[Cys_SEt]}$$$$V2.0", "biln", options);
            const res_biln = JSON.parse(res).struct;
            assert.equal(res_biln, "Edc");
            options.delete();
        });
    }

    {
        test("BILN", "terminal_alias_cross_links", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-biln");
            options.set("monomerLibrary", monomersLib);
            const biln = "ac(1,2).A-K(1,3)";
            const res = indigo.convert(biln, "helm", options);
            const res_helm = JSON.parse(res).struct;
            assert.equal(res_helm, "PEPTIDE1{[ac]}|PEPTIDE2{A.K}$PEPTIDE1,PEPTIDE2,1:R2-2:R3$$$V2.0");
            options.delete();
        });
    }

    {
        test("BILN", "terminal_alias_invalid_attachment", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-biln");
            options.set("monomerLibrary", monomersLib);
            assert.throws(() => {
                indigo.convert("Ac(1,1).K(1,3)", "ket", options);
            }, /The string cannot be interpreted as a valid BILN string/);
            options.delete();
        });
    }

    {
        test("BILN", "cross_links", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-biln");
            options.set("monomerLibrary", monomersLib);
            const biln = "A-C(1,3)-A.C(1,3)";
            const res = indigo.convert(biln, "helm", options);
            const res_helm = JSON.parse(res).struct;
            assert.equal(res_helm, "PEPTIDE1{A.C.A}|PEPTIDE2{C}$PEPTIDE1,PEPTIDE2,2:R3-1:R3$$$V2.0");
            options.delete();
        });
    }

    {
        test("BILN", "equal_chain_topology_order", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-biln");
            options.set("monomerLibrary", monomersLib);
            const biln = "C(1,1).C(1,3)";
            const ket = JSON.parse(indigo.convert(biln, "ket", options)).struct;
            let save_options = new indigo.MapStringString();
            save_options.set("output-content-type", "application/json");
            save_options.set("input-format", "chemical/x-indigo-ket");
            save_options.set("monomerLibrary", monomersLib);
            const res_biln = JSON.parse(indigo.convert(ket, "biln", save_options)).struct;
            assert.equal(res_biln, biln);
            options.delete();
            save_options.delete();
        });
    }

    {
        test("AxoLabs", "basic", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-axo-labs");
            options.set("monomerLibrary", monomersLib);
            const axoLabs = "5'-dI(5MdC)AmA(NHC6)GmTm-3'";
            const res = indigo.convert(axoLabs, "ket", options);
            const res_ket = JSON.parse(res).struct;
            // fs.writeFileSync("AxoLabs_chem.ket", res_ket);
            const res_ket_ref = fs.readFileSync("AxoLabs_chem.ket");
            assert.equal(res_ket, res_ket_ref.toString().trim());
            // 4113 ket to axolabs with input-format "chemical/x-indigo-ket"
            let save_options = new indigo.MapStringString();
            save_options.set("output-content-type", "application/json");
            save_options.set("input-format", "chemical/x-indigo-ket");
            save_options.set("monomerLibrary", monomersLib);
            const res_axoLabs = JSON.parse(indigo.convert(res_ket, "axo-labs", save_options)).struct;
            assert.equal(res_axoLabs, axoLabs);
            options.delete();
            save_options.delete();
        });
    }

    {
        test("AxoLabs", "autodetect", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            // test autodetect
            options.set("output-content-type", "application/json");
            options.set("monomerLibrary", monomersLib);
            const axoLabs = "5'-dI(5MdC)AmA(NHC6)GmTm-3'";
            const res = indigo.convert(axoLabs, "ket", options);
            const res_ket = JSON.parse(res).struct;
            // fs.writeFileSync("AxoLabs_chem.ket", res_ket);
            const res_ket_ref = fs.readFileSync("AxoLabs_chem.ket");
            assert.equal(res_ket, res_ket_ref.toString().trim());
            options.delete();
        });
    }

    {
        test("Input format", "no autoload", () => {
            var fs = require('fs');
            let options = new indigo.MapStringString();
            const monomersLib = fs.readFileSync("monomer_library.ket");
            options.set("output-content-type", "application/json");
            options.set("input-format", "chemical/x-helm");
            options.set("monomerLibrary", monomersLib);
            let got_exception = false;
            try {
                // try load sequence as helm, exception should be generated
                const res = indigo.convert("ACGT", "ket", options);
            } catch (e) {
                got_exception = true;
                assert.match(e, /Unknown polymer type 'ACGT'/);
            }
            assert.ok(got_exception);
            options.delete();
        });
    }

    {
        test("layout", "pathway", () => {
            var fs = require('fs');
            const pathway = fs.readFileSync("pathway.ket");
            let options = new indigo.MapStringString();
            options.set('aromatize-skip-superatoms', 'true');
            options.set('dearomatize-on-load', 'false');
            options.set('gross-formula-add-rsites', 'true');
            options.set('ignore-no-chiral-flag', 'false');
            options.set('ignore-stereochemistry-errors', 'true');
            options.set('input-format', "chemical/x-unknown");
            options.set('mass-skip-error-on-pseudoatoms', 'false');
            options.set('output-content-type', "application/json");
            options.set('smart-layout', 'true');
            let ket = JSON.parse(indigo.layout(pathway, "ket", options)).struct;
            // fs.writeFileSync("pathway_layout.ket", ket);
            const ket_ref = fs.readFileSync("pathway_layout.ket");
            assert.equal(ket, ket_ref.toString().trim());
            options.delete();
            assert(true);
        });
    }

    {
        test("macroprops", "double_dna", () => {
            var fs = require('fs');
            const double_dna = fs.readFileSync("props_double_dna.ket");
            let options = new indigo.MapStringString();
            options.set('json-saving-pretty', 'true');
            options.set('nac', '0.2');
            let json = JSON.parse(indigo.calculateMacroProperties(double_dna, options)).properties;
            // fs.writeFileSync("props_double_dna.json", json);
            const json_ref = fs.readFileSync("props_double_dna.json");
            assert.equal(json, json_ref.toString().trim());
            options.delete();
            assert(true);
        });
    }

    {
        test("macroprops", "peptides_micro", () => {
            var fs = require('fs');
            const peptides_micro = fs.readFileSync("props_peptides_micro.ket");
            let options = new indigo.MapStringString();
            options.set('json-saving-pretty', 'true');
            options.set('nac', '0.2');
            let json = JSON.parse(indigo.calculateMacroProperties(peptides_micro, options)).properties;
            // fs.writeFileSync("props_peptides_micro.json", json);
            const json_ref = fs.readFileSync("props_peptides_micro.json");
            assert.equal(json, json_ref.toString().trim());
            options.delete();
            assert(true);
        });
    }

    {
        test("macroprops", "peptides", () => {
            var fs = require('fs');
            const peptides = fs.readFileSync("props_peptides.ket");
            let options = new indigo.MapStringString();
            options.set('json-saving-pretty', 'true');
            options.set('nac', '0.2');
            let json = JSON.parse(indigo.calculateMacroProperties(peptides, options)).properties;
            // fs.writeFileSync("props_peptides.json", json);
            const json_ref = fs.readFileSync("props_peptides.json");
            assert.equal(json, json_ref.toString().trim());
            options.delete();
            assert(true);
        });
    }

    {
        test("macroprops", "chems", () => {
            var fs = require('fs');
            const chems = fs.readFileSync("props_chems.ket");
            let options = new indigo.MapStringString();
            options.set('json-saving-pretty', 'true');
            options.set('nac', '0.2');
            let json = JSON.parse(indigo.calculateMacroProperties(chems, options)).properties;
            // fs.writeFileSync("props_chems.json", json);
            const json_ref = fs.readFileSync("props_chems.json");
            assert.equal(json, json_ref.toString().trim());
            options.delete();
            assert(true);
        });
    }

    {
        test("reaction to sdf", "pathway", () => {
            var fs = require('fs');
            const ket = fs.readFileSync("pathway.ket");
            let options = new indigo.MapStringString();
            options.set('molfile-saving-skip-date', 'true')
            let sdf = indigo.convert(ket, "sdf", options);
            // fs.writeFileSync("pathway.sdf", sdf);
            const sdf_ref = fs.readFileSync("pathway.sdf");
            assert.equal(sdf, sdf_ref.toString());
            options.delete();
            assert(true);
        });
    }

    {
        test("rgroup molecule to sdf", "1256", () => {
            var fs = require('fs');
            const ket = fs.readFileSync("1256-ketR20-from2815.ket");
            let options = new indigo.MapStringString();
            options.set('molfile-saving-skip-date', 'true');
            options.set('ignore-stereochemistry-errors', 'true');
            const sdf = indigo.convert(ket, "sdf", options);
            assert.ok(sdf.length > 0, "SDF must not be empty for a free R-group");
            assert.ok(sdf.includes("$RGP"), "SDF must contain the R-group (RGP) block");
            // Lossless: the R-group survives an SDF -> KET -> SDF round-trip.
            const ket_back = indigo.convert(sdf, "ket", options);
            const sdf2 = indigo.convert(ket_back, "sdf", options);
            assert.ok(sdf2.includes("$RGP"), "R-group must survive the round-trip");
            options.delete();
            assert(true);
        });
    }

    {
        test("calculate pka", "PKa", () => {
            let options = new indigo.MapStringString();
            let pka = indigo.pka('C([C@@H](C(=O)O)N)S', options);
            assert.equal(pka.toString(), '8.493334');
            options.delete();
            assert(true);
        });
    }

    {
        test("calculate pka values", "PKa", () => {
            let options = new indigo.MapStringString();
            let pka = indigo.pkaValues('C([C@@H](C(=O)O)N)S', options);
            assert.equal(pka.toString(), '2.390000,8.493334,9.530001');
            options.delete();
            assert(true);
        });
    }

    {
        test("calculate LogP", "LogP", () => {
            let options = new indigo.MapStringString();
            let pka = indigo.logp('C([C@@H](C(=O)O)N)S', options);
            assert.equal(pka.toString(), '-0.671900');
            options.delete();
            assert(true);
        });
    }

    {
        test("molar refractivity", "molarRefractivity", () => {
            let options = new indigo.MapStringString();
            let pka = indigo.molarRefractivity('C([C@@H](C(=O)O)N)S', options);
            assert.equal(pka.toString(), '29.464200');
            options.delete();
            assert(true);
        });
    }

    {
        test("expand_monomer", "no_selection", () => {
            var fs = require('fs');
            const ket = fs.readFileSync("expand_no_selection.ket");
            let options = new indigo.MapStringString();
            options.set('json-use-native-precision', 'true')
            options.set('json-saving-pretty', 'true');
            let expanded = indigo.expand(ket, "ket", options);
            // fs.writeFileSync("expanded_no_selection.ket", expanded);
            const expanded_ref = fs.readFileSync("expanded_no_selection.ket");
            assert.equal(expanded, expanded_ref.toString());
            options.delete();
            assert(true);
        });
    }

    {
        test("expand_monomer", "selection", () => {
            var fs = require('fs');
            const ket = fs.readFileSync("expand_selection.ket");
            let options = new indigo.MapStringString();
            options.set('json-use-native-precision', 'true')
            options.set('json-saving-pretty', 'true');
            let expanded = indigo.expand(ket, "ket", options);
            // fs.writeFileSync("expanded_selection.ket", expanded);
            const expanded_ref = fs.readFileSync("expanded_selection.ket");
            assert.equal(expanded, expanded_ref.toString());
            options.delete();
            assert(true);
        });
    }

    {
        test("monomer_library", "aminoacid", () => {
            var fs = require('fs');
            const lib_sdf = fs.readFileSync("lib_alanine.sdf");
            let options = new indigo.MapStringString();
            options.set('json-use-native-precision', 'true')
            options.set('json-saving-pretty', 'true');
            options.set('input-format', 'monomer-library');
            options.set('output-content-type', 'chemical/monomer-library');
            let lib_ket = indigo.convert(lib_sdf, "monomer-library", options);
            // fs.writeFileSync("lib_alanine.ket", lib_ket);
            const lib_ket_ref = fs.readFileSync("lib_alanine.ket");
            assert.equal(lib_ket, lib_ket_ref.toString());
            options.delete();
            assert(true);
        });
    }

    {
        test("monomer_library", "phosphate", () => {
            var fs = require('fs');
            const lib_sdf = fs.readFileSync("lib_phos.sdf");
            let options = new indigo.MapStringString();
            options.set('json-use-native-precision', 'true')
            options.set('json-saving-pretty', 'true');
            options.set('input-format', 'monomer-library');
            options.set('output-content-type', 'chemical/monomer-library');
            let lib_ket = indigo.convert(lib_sdf, "monomer-library", options);
            // fs.writeFileSync("lib_phos.ket", lib_ket);
            const lib_ket_ref = fs.readFileSync("lib_phos.ket");
            assert.equal(lib_ket, lib_ket_ref.toString());
            options.delete();
            assert(true);
        });
    }

    {
        test("monomer_library", "rna", () => {
            var fs = require('fs');
            const lib_sdf = fs.readFileSync("lib_rna_preset_g.sdf");
            let options = new indigo.MapStringString();
            options.set('json-use-native-precision', 'true')
            options.set('json-saving-pretty', 'true');
            options.set('input-format', 'monomer-library');
            options.set('output-content-type', 'chemical/x-monomer-library');
            let lib_ket = indigo.convert(lib_sdf, "monomer-library", options);
            // fs.writeFileSync("lib_rna_preset_g.ket", lib_ket);
            const lib_ket_ref = fs.readFileSync("lib_rna_preset_g.ket");
            assert.equal(lib_ket, lib_ket_ref.toString());
            options.delete();
            assert(true);
        });
    }

    {
        test("monomer_library", "rna_test", () => {
            var fs = require('fs');
            const lib_sdf = fs.readFileSync("lib_test.sdf");
            let options = new indigo.MapStringString();
            options.set('json-use-native-precision', 'true')
            options.set('json-saving-pretty', 'true');
            options.set('input-format', 'monomer-library');
            options.set('output-content-type', 'chemical/x-monomer-library');
            options.set('ignore-stereochemistry-errors', 'true');
            let lib_ket = indigo.convert(lib_sdf, "monomer-library", options);
            // fs.writeFileSync("lib_test.ket", lib_ket);
            const lib_ket_ref = fs.readFileSync("lib_test.ket");
            assert.equal(lib_ket, lib_ket_ref.toString());
            options.delete();
            assert(true);
        });
    }

    {
        test("monomer_library_ket", "aminoacid", () => {
            var fs = require('fs');
            const lib_ket = fs.readFileSync("lib_alanine.ket");
            let options = new indigo.MapStringString();
            options.set('molfile-saving-skip-date', 'true');
            options.set('input-format', 'monomer-library');
            options.set('output-content-type', 'chemical/monomer-library');
            options.set('monomer-library-saving-mode', 'sdf');
            let lib_sdf = indigo.convert(lib_ket, "monomer-library", options);
            // fs.writeFileSync("lib_alanine_ref.sdf", lib_sdf);
            const lib_sdf_ref = fs.readFileSync("lib_alanine_ref.sdf");
            assert.equal(lib_sdf, lib_sdf_ref.toString());
            options.delete();
            assert(true);
        });
    }

    {
        test("monomer_library_ket", "phosphate", () => {
            var fs = require('fs');
            const lib_ket = fs.readFileSync("lib_phos.ket");
            let options = new indigo.MapStringString();
            options.set('molfile-saving-skip-date', 'true');
            options.set('input-format', 'monomer-library');
            options.set('output-content-type', 'chemical/monomer-library');
            options.set('monomer-library-saving-mode', 'sdf');
            let lib_sdf = indigo.convert(lib_ket, "monomer-library", options);
            // fs.writeFileSync("lib_phos_ref.sdf", lib_sdf);
            const lib_sdf_ref = fs.readFileSync("lib_phos_ref.sdf");
            assert.equal(lib_sdf, lib_sdf_ref.toString());
            options.delete();
            assert(true);
        });
    }

    {
        test("monomer_library_ket", "rna", () => {
            var fs = require('fs');
            const lib_ket = fs.readFileSync("lib_rna_preset_g.ket");
            let options = new indigo.MapStringString();
            options.set('molfile-saving-skip-date', 'true');
            options.set('input-format', 'monomer-library');
            options.set('output-content-type', 'chemical/x-monomer-library');
            options.set('monomer-library-saving-mode', 'sdf');
            let lib_sdf = indigo.convert(lib_ket, "monomer-library", options);
            // fs.writeFileSync("lib_rna_preset_g_ref.sdf", lib_sdf);
            const lib_sdf_ref = fs.readFileSync("lib_rna_preset_g_ref.sdf");
            assert.equal(lib_sdf, lib_sdf_ref.toString());
            options.delete();
            assert(true);
        });
    }


    {
        test("reaction", "rgroup", () => {
            var fs = require('fs');
            const ket = fs.readFileSync("reaction-rgroup.ket");
            let options = new indigo.MapStringString();
            const values = JSON.parse(indigo.check(mol_smiles, "", options));
            assert.equal(values.coord, 'Structure has no atoms coordinates');
            options.delete();
        });
    }

    // Layout performance test for large peptide
    {
        test("layout", "big_peptide_performance", () => {
            var fs = require('fs');
            const smiles = fs.readFileSync("big_peptide.smi").toString().trim();
            let options = new indigo.MapStringString();
            const startTime = process.hrtime();
            const result = indigo.layout(smiles, "ket", options);
            const elapsed = process.hrtime(startTime);
            const elapsedSeconds = (elapsed[0] + elapsed[1] / 1e9).toFixed(3);
            console.log(`    Layout of big peptide took ${elapsedSeconds}s`);
            assert(result.length > 0, "Layout result should not be empty");
            assert(parseFloat(elapsedSeconds) < 30, `Layout took too long: ${elapsedSeconds}s (limit: 30s)`);
            options.delete();
        });
    }

    // Run tests
    run();
});
