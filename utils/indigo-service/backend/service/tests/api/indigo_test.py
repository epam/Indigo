#!/usr/bin/env python3
# -*- coding: utf-8 -*-
import base64
import json
import os
import unittest

import requests


def joinPathPy(args, file_py):
    return os.path.normpath(
        os.path.abspath(
            os.path.join(os.path.abspath(os.path.dirname(file_py)), args)
        )
    ).replace("\\", "/")


# @unittest.skip("Skip libraries test case")
class IndigoTestCase(unittest.TestCase):
    def setUp(self):
        service_url = "http://localhost/v2"
        if (
            "INDIGO_SERVICE_URL" in os.environ
            and len(os.environ["INDIGO_SERVICE_URL"]) > 0
        ):
            service_url = os.environ["INDIGO_SERVICE_URL"]

        self.url_prefix = "{}/indigo".format(service_url)

    def tearDown(self):
        pass

    @staticmethod
    def get_headers(d):
        headers = {
            "Content-Type": "application/json",
            "Accept": "application/json",
        }
        data = json.dumps(d)
        return headers, data

    formats = (
        "chemical/x-mdl-molfile",
        "chemical/x-daylight-smiles",
        "chemical/x-cml",
        "chemical/x-inchi",
    )

    aromatized_mols = {
        "chemical/x-mdl-molfile": (
            """
  -INDIGO-01000000002D

  6  6  0  0  0  0  0  0  0  0999 V2000
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  4  0  0  0  0
  2  3  4  0  0  0  0
  3  4  4  0  0  0  0
  4  5  4  0  0  0  0
  5  6  4  0  0  0  0
  6  1  4  0  0  0  0
M  END
""",
            """
  -INDIGO-07261614562D

  6  6  0  0  0  0  0  0  0  0999 V2000
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  4  0  0  0  0
  1  3  4  0  0  0  0
  2  4  4  0  0  0  0
  3  5  4  0  0  0  0
  4  6  4  0  0  0  0
  5  6  4  0  0  0  0
M  END
""",
        ),
        "chemical/x-daylight-smiles": ("c1ccccc1",),
        "chemical/x-cml": (
            """<?xml version="1.0" ?>
<cml>
    <molecule title="">
        <atomArray>
            <atom id="a0" elementType="C" />
            <atom id="a1" elementType="C" />
            <atom id="a2" elementType="C" />
            <atom id="a3" elementType="C" />
            <atom id="a4" elementType="C" />
            <atom id="a5" elementType="C" />
        </atomArray>
        <bondArray>
            <bond atomRefs2="a0 a1" order="A" />
            <bond atomRefs2="a1 a2" order="A" />
            <bond atomRefs2="a2 a3" order="A" />
            <bond atomRefs2="a3 a4" order="A" />
            <bond atomRefs2="a4 a5" order="A" />
            <bond atomRefs2="a5 a0" order="A" />
        </bondArray>
    </molecule>
</cml>
""",
            """<?xml version="1.0" ?>
<cml>
    <molecule>
        <atomArray>
            <atom id="a0" elementType="C" />
            <atom id="a1" elementType="C" />
            <atom id="a2" elementType="C" />
            <atom id="a3" elementType="C" />
            <atom id="a4" elementType="C" />
            <atom id="a5" elementType="C" />
        </atomArray>
        <bondArray>
            <bond atomRefs2="a0 a1" order="A" />
            <bond atomRefs2="a1 a2" order="A" />
            <bond atomRefs2="a2 a3" order="A" />
            <bond atomRefs2="a3 a4" order="A" />
            <bond atomRefs2="a4 a5" order="A" />
            <bond atomRefs2="a5 a0" order="A" />
        </bondArray>
    </molecule>
</cml>
""",
            """<?xml version="1.0" ?>
<cml>
    <molecule>
        <atomArray>
            <atom id="a0" elementType="C" />
            <atom id="a1" elementType="C" />
            <atom id="a2" elementType="C" />
            <atom id="a3" elementType="C" />
            <atom id="a4" elementType="C" />
            <atom id="a5" elementType="C" />
        </atomArray>
        <bondArray>
            <bond atomRefs2="a0 a1" order="A" />
            <bond atomRefs2="a0 a2" order="A" />
            <bond atomRefs2="a1 a3" order="A" />
            <bond atomRefs2="a2 a4" order="A" />
            <bond atomRefs2="a3 a5" order="A" />
            <bond atomRefs2="a4 a5" order="A" />
        </bondArray>
    </molecule>
</cml>
""",
        ),
        "chemical/x-inchi": ("InChI=1S/C6H6/c1-2-4-6-5-3-1/h1-6H",),
    }

    dearomatized_mols = {
        "chemical/x-mdl-molfile": (
            """
  -INDIGO-01000000002D

  6  6  0  0  0  0  0  0  0  0999 V2000
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  2  0  0  0  0
  2  3  1  0  0  0  0
  3  4  2  0  0  0  0
  4  5  1  0  0  0  0
  5  6  2  0  0  0  0
  6  1  1  0  0  0  0
M  END
""",
            """
  -INDIGO-07261614382D

  6  6  0  0  0  0  0  0  0  0999 V2000
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0  0  0  0
  2  3  2  0  0  0  0
  3  4  1  0  0  0  0
  4  5  2  0  0  0  0
  5  6  1  0  0  0  0
  6  1  2  0  0  0  0
M  END
""",
            """
  -INDIGO-07261614432D

  6  6  0  0  0  0  0  0  0  0999 V2000
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  2  0  0  0  0
  1  3  1  0  0  0  0
  2  4  1  0  0  0  0
  3  5  2  0  0  0  0
  4  6  2  0  0  0  0
  5  6  1  0  0  0  0
M  END
""",
        ),
        "chemical/x-daylight-smiles": ("C1C=CC=CC=1", "C1=CC=CC=C1"),
        "chemical/x-cml": (
            """<?xml version="1.0" ?>
<cml>
    <molecule title="">
        <atomArray>
            <atom id="a0" elementType="C" />
            <atom id="a1" elementType="C" />
            <atom id="a2" elementType="C" />
            <atom id="a3" elementType="C" />
            <atom id="a4" elementType="C" />
            <atom id="a5" elementType="C" />
        </atomArray>
        <bondArray>
            <bond atomRefs2="a0 a1" order="2" />
            <bond atomRefs2="a1 a2" order="1" />
            <bond atomRefs2="a2 a3" order="2" />
            <bond atomRefs2="a3 a4" order="1" />
            <bond atomRefs2="a4 a5" order="2" />
            <bond atomRefs2="a5 a0" order="1" />
        </bondArray>
    </molecule>
</cml>
""",
            """<?xml version="1.0" ?>
<cml>
    <molecule>
        <atomArray>
            <atom id="a0" elementType="C" />
            <atom id="a1" elementType="C" />
            <atom id="a2" elementType="C" />
            <atom id="a3" elementType="C" />
            <atom id="a4" elementType="C" />
            <atom id="a5" elementType="C" />
        </atomArray>
        <bondArray>
            <bond atomRefs2="a0 a1" order="1" />
            <bond atomRefs2="a1 a2" order="2" />
            <bond atomRefs2="a2 a3" order="1" />
            <bond atomRefs2="a3 a4" order="2" />
            <bond atomRefs2="a4 a5" order="1" />
            <bond atomRefs2="a5 a0" order="2" />
        </bondArray>
    </molecule>
</cml>
""",
            """<?xml version="1.0" ?>
<cml>
    <molecule>
        <atomArray>
            <atom id="a0" elementType="C" />
            <atom id="a1" elementType="C" />
            <atom id="a2" elementType="C" />
            <atom id="a3" elementType="C" />
            <atom id="a4" elementType="C" />
            <atom id="a5" elementType="C" />
        </atomArray>
        <bondArray>
            <bond atomRefs2="a0 a1" order="2" />
            <bond atomRefs2="a0 a2" order="1" />
            <bond atomRefs2="a1 a3" order="1" />
            <bond atomRefs2="a2 a4" order="2" />
            <bond atomRefs2="a3 a5" order="2" />
            <bond atomRefs2="a4 a5" order="1" />
        </bondArray>
    </molecule>
</cml>
""",
            """<?xml version="1.0" ?>
<cml>
    <molecule>
        <atomArray>
            <atom id="a0" elementType="C" />
            <atom id="a1" elementType="C" />
            <atom id="a2" elementType="C" />
            <atom id="a3" elementType="C" />
            <atom id="a4" elementType="C" />
            <atom id="a5" elementType="C" />
        </atomArray>
        <bondArray>
            <bond atomRefs2="a0 a1" order="2" />
            <bond atomRefs2="a1 a2" order="1" />
            <bond atomRefs2="a2 a3" order="2" />
            <bond atomRefs2="a3 a4" order="1" />
            <bond atomRefs2="a4 a5" order="2" />
            <bond atomRefs2="a5 a0" order="1" />
        </bondArray>
    </molecule>
</cml>
""",
        ),
        "chemical/x-inchi": ("InChI=1S/C6H6/c1-2-4-6-5-3-1/h1-6H",),
    }

    def test_info(self):
        headers, data = self.get_headers({})
        result = requests.get(
            self.url_prefix + "/info", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertIn("Indigo", result_data)

    def test_aromatize_correct(self):
        formats = (
            "chemical/x-mdl-molfile",
            "chemical/x-daylight-smiles",
            "chemical/x-inchi",
        )
        for input_format in formats:
            for output_format in formats:
                result = requests.post(
                    self.url_prefix + "/aromatize",
                    headers={
                        "Content-Type": input_format,
                        "Accept": output_format,
                    },
                    data=self.dearomatized_mols[input_format][0],
                )
                self.assertEqual(200, result.status_code)
                self.assertEqual(output_format, result.headers["Content-Type"])
                if output_format in (
                    "chemical/x-mdl-molfile",
                    "chemical/x-mdl-rxnfile",
                ):  # Skip Molfile date
                    self.assertIn(
                        "\n".join(result.text.splitlines()[2:]).strip(),
                        [
                            "\n".join(m.splitlines()[2:]).strip()
                            for m in self.aromatized_mols[output_format]
                        ],
                    )
                else:
                    self.assertIn(
                        result.text, self.aromatized_mols[output_format]
                    )

    def test_aromatize_selected(self):
        headers, data = self.get_headers(
            {
                "struct": "C1C=CC=CC=1.C1C=CC=CC=1",
                "output_format": "chemical/x-daylight-smiles",
                "selected": [0, 1, 2, 3, 4, 5],
            }
        )
        result = requests.post(
            self.url_prefix + "/aromatize", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("c1ccccc1.c1ccccc1", result_data["struct"])

    def test_aromatize_selected_2(self):
        headers, data = self.get_headers(
            {
                "struct": "\n\
  Ketcher 10071619282D 1   1.00000     0.00000     0\n\
\n\
 13 13  0     0  0            999 V2000\n\
    0.0000    0.8660    0.0000 N   0  0  0  0  0  0  0  0  0  0  0  0\n\
    0.9996    0.8661    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0\n\
    1.4996    1.7321    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0\n\
    2.4996    1.7322    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0\n\
    2.9997    0.8661    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0\n\
    2.4997    0.0001    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0\n\
    1.4997    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0\n\
    5.8651    2.0001    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0\n\
    4.9990    1.5001    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0\n\
    4.9990    0.5001    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0\n\
    5.8650    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0\n\
    6.7311    0.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0\n\
    6.7311    1.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0\n\
  1  2  1  0     0  0\n\
  2  3  4  0     0  0\n\
  3  4  4  0     0  0\n\
  4  5  4  0     0  0\n\
  5  6  4  0     0  0\n\
  6  7  4  0     0  0\n\
  7  2  4  0     0  0\n\
  8  9  2  0     0  0\n\
  9 10  1  0     0  0\n\
 10 11  2  0     0  0\n\
 11 12  1  0     0  0\n\
 12 13  2  0     0  0\n\
 13  8  1  0     0  0\n\
M  END\n",
                "selected": [7, 8, 9, 10, 11, 12],
                "output_format": "chemical/x-daylight-smiles",
                "options": {
                    "smart-layout": True,
                    "ignore-stereochemistry-errors": True,
                },
            }
        )
        result = requests.post(
            self.url_prefix + "/aromatize", headers=headers, data=data
        )
        result_data = json.loads(result.text)
        self.assertEqual(200, result.status_code)
        self.assertEqual("Nc1ccccc1.c1ccccc1", result_data["struct"])

    def test_smiles_wrong(self):
        result = requests.post(
            self.url_prefix + "/aromatize",
            headers={
                "Content-Type": "chemical/x-daylight-smiles",
                "Accept": "chemical/x-daylight-smiles",
            },
            data="c1ccccc2",
        )
        self.assertEqual(400, result.status_code)

    def test_wrong_input_format_3220(self):
        result = requests.post(
            self.url_prefix + "/convert",
            headers={
                "Content-Type": "chemical/x-mdl-molfile",
                "Accept": "chemical/x-indigo-ket",
            },
            data="sdfsdfsdf",
        )
        self.assertEqual(400, result.status_code)
        # Error message comes from the molfile parser directly
        self.assertTrue(len(result.text) > 0)

    def test_headers_is_rxn(self):
        result = requests.post(
            self.url_prefix + "/aromatize",
            headers={"Content-Type": "chemical/x-daylight-smiles"},
            data="CC",
        )
        self.assertEqual(200, result.status_code)
        self.assertEqual(
            "chemical/x-mdl-molfile", result.headers["Content-Type"]
        )
        result = requests.post(
            self.url_prefix + "/aromatize",
            headers={"Content-Type": "chemical/x-daylight-smiles"},
            data="CC>>CC",
        )
        self.assertEqual(200, result.status_code)
        self.assertEqual(
            "chemical/x-mdl-rxnfile", result.headers["Content-Type"]
        )

    def test_headers_wrong(self):
        # Missing both Content-Type and Accept headers
        result = requests.post(
            self.url_prefix + "/aromatize", headers={}, data="c1ccccc1"
        )
        self.assertEqual(200, result.status_code)
        # self.assertIn("'input_format': ['Not a valid choice.']", result.text)
        # Missing Accept header
        result = requests.post(
            self.url_prefix + "/aromatize",
            headers={"Content-Type": "chemical/x-daylight-smiles"},
            data="c1ccccc1",
        )
        self.assertEqual(200, result.status_code)
        # Wrong Content-Type header
        result = requests.post(
            self.url_prefix + "/aromatize",
            headers={
                "Content-Type": "chemical/x-daylight-smiles1",
                "Accept": "chemical/x-daylight-smiles",
            },
            data="c1ccccc1",
        )
        self.assertEqual(400, result.status_code)
        formats = "chemical/x-mdl-rxnfile, chemical/x-mdl-molfile, chemical/x-indigo-ket, \
chemical/x-daylight-smiles, chemical/x-cml, chemical/x-inchi, chemical/x-inchi-key, \
chemical/x-iupac, chemical/x-daylight-smarts, chemical/x-inchi-aux, chemical/x-chemaxon-cxsmiles, \
chemical/x-cdxml, chemical/x-cdx, chemical/x-sdf, chemical/x-rdf, chemical/x-peptide-sequence, \
chemical/x-peptide-sequence-3-letter, chemical/x-rna-sequence, chemical/x-dna-sequence, chemical/x-sequence, \
chemical/x-peptide-fasta, chemical/x-rna-fasta, chemical/x-dna-fasta, chemical/x-fasta, \
chemical/x-idt, chemical/x-helm, chemical/x-biln, chemical/x-monomer-library, chemical/x-axo-labs."
        expected_text = (
            "ValidationError: {'input_format': ['Must be one of: %s']}"
            % formats
        )
        self.assertEqual(
            expected_text,
            result.text,
        )
        # Wrong Accept header
        result = requests.post(
            self.url_prefix + "/aromatize",
            headers={
                "Content-Type": "chemical/x-daylight-smiles",
                "Accept": "chemical/x-daylight-smiles2",
            },
            data="c1ccccc1",
        )
        self.assertEqual(400, result.status_code)
        expected_text = (
            "ValidationError: {'output_format': ['Must be one of: %s']}"
            % formats
        )
        self.assertEqual(
            expected_text,
            result.text,
        )

    def test_dearomatize_correct(self):
        formats = (
            "chemical/x-mdl-molfile",
            "chemical/x-daylight-smiles",
            "chemical/x-inchi",
        )
        for input_format in formats:
            for output_format in formats:
                result = requests.post(
                    self.url_prefix + "/dearomatize",
                    headers={
                        "Content-Type": input_format,
                        "Accept": output_format,
                    },
                    data=self.aromatized_mols[input_format][0],
                )
                self.assertEqual(200, result.status_code)
                self.assertEqual(output_format, result.headers["Content-Type"])
                if output_format in (
                    "chemical/x-mdl-molfile",
                    "chemical/x-mdl-rxnfile",
                ):  # Skip Molfile date
                    self.assertIn(
                        "\n".join(result.text.splitlines()[2:]),
                        [
                            "\n".join(m.splitlines()[2:])
                            for m in self.dearomatized_mols[output_format]
                        ],
                    )
                else:
                    self.assertIn(
                        result.text, self.dearomatized_mols[output_format]
                    )

    def test_dearomatize_selected(self):
        headers, data = self.get_headers(
            {
                "struct": "c1ccccc1.c1ccccc1",
                "output_format": "chemical/x-daylight-smiles",
                "selected": [0, 1, 2, 3, 4, 5],
            }
        )
        result = requests.post(
            self.url_prefix + "/dearomatize", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("C1C=CC=CC=1.C1C=CC=CC=1", result_data["struct"])

    def test_dearomatize_query_molecule(self):
        headers, data = self.get_headers(
            {
                "struct": "c1ccccc1.c1ccccc1",
                "input_format": "chemical/x-daylight-smiles",
                "output_format": "chemical/x-daylight-smiles",
            }
        )
        result = requests.post(
            self.url_prefix + "/dearomatize", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("C1C=CC=CC=1.C1C=CC=CC=1", result_data["struct"])

    def test_convert_large_cdx(self):
        ref_path = joinPathPy("ref/", __file__)
        with open(ref_path + "/large.cdx.base64") as f:
            cdx = f.read()
        cdx = "base64::" + cdx
        headers, data = self.get_headers(
            {
                "struct": cdx,
                "output_format": "chemical/x-indigo-ket",
                "options": {
                    "input-format": "chemical/x-unknown",
                    "aromatize-skip-superatoms": True,
                    "dearomatize-on-load": False,
                    "gross-formula-add-rsites": True,
                    "ignore-no-chiral-flag": True,
                    "ignore-stereochemistry-errors": True,
                    "mass-skip-error-on-pseudoatoms": False,
                    "smart-layout": True,
                },
            }
        )
        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        # print(result.text)

    def test_convert_correct(self):
        formats = (
            "chemical/x-mdl-molfile",
            "chemical/x-daylight-smiles",
            "chemical/x-inchi",
        )
        # Test for POST request
        for input_format in formats:
            for output_format in formats:
                result = requests.post(
                    self.url_prefix + "/convert",
                    headers={
                        "Content-Type": input_format,
                        "Accept": output_format,
                    },
                    data=self.dearomatized_mols[input_format][0],
                )
                self.assertEqual(200, result.status_code)
                self.assertEqual(output_format, result.headers["Content-Type"])
                if output_format in (
                    "chemical/x-mdl-molfile",
                    "chemical/x-mdl-rxnfile",
                ):  # Skip Molfile date
                    self.assertIn(
                        "\n".join(result.text.splitlines()[2:]),
                        [
                            "\n".join(m.splitlines()[2:])
                            for m in self.dearomatized_mols[output_format]
                        ],
                    )
                else:
                    self.assertIn(
                        result.text, self.dearomatized_mols[output_format]
                    )

            # for output_format in formats:
            #     # Test for GET request
            #     result = requests.get(
            #         self.url_prefix + "/convert",
            #         params={
            #             "struct": self.dearomatized_mols[input_format][0],
            #             "output_format": output_format,
            #         },
            #     )
            #     self.assertEqual(200, result.status_code)
            #     if output_format in (
            #         "chemical/x-mdl-molfile",
            #         "chemical/x-mdl-rxnfile",
            #     ):  # Skip Molfile date
            #         self.assertIn(
            #             "\n".join(result.text.splitlines()[2:]),
            #             [
            #                 "\n".join(m.splitlines()[2:])
            #                 for m in self.dearomatized_mols[output_format]
            #             ],
            #         )
            #     else:
            #         self.assertIn(
            #             result.text, self.dearomatized_mols[output_format]
            #         )

    def test_convert_canonical_smiles(self):
        headers, data = self.get_headers(
            {
                "struct": "C1=CC=CC=C1O",
                "output_format": "chemical/x-daylight-smiles",
            }
        )
        result_standard = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        headers, data = self.get_headers(
            {
                "struct": "C1=CC=CC=C1O",
                "output_format": "chemical/x-daylight-smiles",
                "options": {"smiles": "canonical"},
            }
        )
        result_canonical = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        self.assertNotEqual(
            json.loads(result_canonical.text)["struct"],
            json.loads(result_standard.text)["struct"],
        )

    def test_convert_smarts(self):
        smarts = [
            "O-[*]-C(-F)(-F)-F",
            "[#6,H]",
            "[H,H]",
            "[F,Cl,Br,I,N&+,$([OH]-*=[!#6]),+;*]",
        ]
        results = []
        # results_get = []
        for mol in smarts:
            params = {
                "struct": mol,
                "input_format": "chemical/x-daylight-smarts",
                "output_format": "chemical/x-daylight-smarts",
            }
            headers, data = self.get_headers(params)
            result = requests.post(
                self.url_prefix + "/convert", headers=headers, data=data
            )
            self.assertEqual(200, result.status_code)
            result_data = json.loads(result.text)
            results.append(result_data["struct"])

            # result = requests.get(self.url_prefix + "/convert", params=params)
            # self.assertEqual(200, result.status_code)
            # results_get.append(result.text)

        self.assertEqual(smarts, results)
        # self.assertEqual(smarts, results_get)
        with open(
            os.path.join(
                joinPathPy("structures/", __file__), "pathway_2642.ket"
            ),
            "r",
        ) as file:
            pw_ket = file.read()
            params = {
                "struct": pw_ket,
                "output_format": "chemical/x-daylight-smarts",
            }
            headers, data = self.get_headers(params)
            result = requests.post(
                self.url_prefix + "/convert", headers=headers, data=data
            )
            self.assertEqual(200, result.status_code)
            result_data = json.loads(result.text)
            self.assertEqual(
                result_data["struct"],
                "[#6]1-[#6]-[#6]-[#6]-1.[#6]1-[#6]-[#6]-[#6]-[#6]-[#6]-[#6]-1>>[#6]1-[#6]-[#6]-1",
            )

    def test_convert_name_to_structure(self):
        names = [
            "methane",
            "ethane",
            "propane",
            "butane",
            "ethene",
            "propene",
            "butene",
            "ethyne",
            "propyne",
            "butyne",
            "oct-3-ene",
            "oct-5,3-diene",
            "oct-3-yne",
            "oct-3,5-diyne",
            "3-ethyl-octane",
            "3,5-diethyl-octane",
            "3-methyl-5-ethyl-octane",
            "3-(2,4-dimethyl-pentyl)-octane",
            "3-methyl-5-ethyl-octane",
            "3-(2,4-dimethyl-pentyl)-octane",
            "cyclooctane",
            "cyclooctene",
            "cyclooctyne",
            "3-methyl-5-ethyl-cyclooctane",
            "cyclotetradecane",
            "cyclododeca-1,3,5,7,9,11-hexaene",
        ]
        smiles = [
            "C",
            "CC",
            "CCC",
            "CCCC",
            "C=C",
            "C=CC",
            "C=CCC",
            "C#C",
            "C#CC",
            "C#CCC",
            "CCC=CCCCC",
            "CCC=CC=CCC",
            "CCC#CCCCC",
            "CCC#CC#CCC",
            "CCC(CCCCC)CC",
            "CCC(CC(CCC)CC)CC",
            "CCC(CC(CCC)CC)C",
            "CCC(CCCCC)CC(CC(C)C)C",
            "CCC(CC(CCC)CC)C",
            "CCC(CCCCC)CC(CC(C)C)C",
            "C1CCCCCCC1",
            "C1CCCCCCC=1",
            "C1CCCCCCC#1",
            "C1CCCC(CC)CC(C)C1",
            "C1CCCCCCCCCCCCC1",
            "C1C=CC=CC=CC=CC=CC=1",
        ]
        results = []
        # results_get = []
        for name in names:
            params = {
                "struct": name,
                "input_format": "chemical/x-iupac",
                "output_format": "chemical/x-daylight-smiles",
            }

            # POST
            headers, data = self.get_headers(params)
            result = requests.post(
                self.url_prefix + "/convert", headers=headers, data=data
            )
            self.assertEqual(200, result.status_code)
            result_data = json.loads(result.text)
            results.append(result_data["struct"])

            # GET
            # result = requests.get(self.url_prefix + "/convert", params=params)
            # results_get.append(result.text)
        self.assertEqual(smiles, results)
        # self.assertEqual(smiles, results_get)

    def test_convert_utf8(self):
        text = """
  Ketcher 02051318482D 1   1.00000     0.00000     0

  5  4  0     0  0            999 V2000
   -4.1250   -8.1000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -3.2590   -8.6000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -2.3929   -8.1000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -1.5269   -8.6000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -0.6609   -8.1000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  2  3  1  0     0  0
  3  4  1  0     0  0
  4  5  1  0     0  0
M  STY  1   1 DAT
M  SLB  1   1   1
M  SAL   1  2   4   5
M  SDT   1 single-name                    F
M  SDD   1     1.6314   -1.1000    DR    ALL  1      1
M  SED   1 single-value-бензол
M  END
"""

        answ = """$MDL  REV  1
$MOL
$HDR



$END HDR
$CTAB
 15 14  0     0  0            999 V2000
    6.6250   -7.3500    0.0000 R#  0  0  0  0  0  0  0  0  0  0  0  0
    7.4910   -7.8500    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.3571   -7.3500    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    9.2231   -7.8500    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   10.0891   -7.3500    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   10.9551   -7.8500    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.8212   -7.3500    0.0000 C   0  0  0  4  0  0  0  0  0  0  0  0
   12.6872   -7.8500    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   13.5532   -7.3500    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   14.4192   -7.8500    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   15.2853   -7.3500    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   16.1513   -7.8500    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  1
   17.0173   -7.3500    0.0000 C   0  0  0  0  0  0  0  0  0  0  1  0
   17.8833   -7.8500    0.0000 L   0  0  0  0  0  0  0  0  0  0  0  0
   15.2853   -6.3500    0.0000 L   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  2  3  1  0     0  0
  3  4  1  0     0  0
  4  5  1  0     0  1
  5  6  1  0     0  0
  6  7  1  0     1  0
  7  8  1  0     0  0
  8  9  1  0     2  0
  9 10  1  0     0  0
 10 11  1  0     0  0
 11 12  1  0     0  0
 12 13  1  0     0  0
 13 14  1  0     0  0
 11 15  1  0     0  0
M  RGP  1   1   1
M  RBC  1   5  -2
M  SUB  1   9  -2
M  UNS  1   3   1
M  ALS  14  3 F B   Si  As
M  ALS  15  3 T N   P   As
M  END
$END CTAB
$RGP
  1
$CTAB
  6  6  0     0  0            999 V2000
    7.9000  -10.9000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.7660  -11.4000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.7660  -12.4000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.9000  -12.9000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.0340  -12.4000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.0340  -11.4000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  2  3  2  0     0  0
  3  4  1  0     0  0
  4  5  2  0     0  0
  5  6  1  0     0  0
  6  1  2  0     0  0
M  END
$END CTAB
$END RGP
$END MOL
"""

        # POST
        result = requests.post(
            self.url_prefix + "/convert",
            headers={
                "Content-Type": "chemical/x-mdl-molfile",
                "Accept": "chemical/x-cml",
            },
            data=text.encode("utf-8"),
        )
        self.assertEqual(200, result.status_code)
        result = requests.post(
            self.url_prefix + "/convert",
            headers={
                "Content-Type": "chemical/x-mdl-molfile",
                "Accept": "chemical/x-cml",
            },
            data=answ,
        )
        self.assertEqual(200, result.status_code)

        # GET
        # result = requests.get(
        #     self.url_prefix + "/convert",
        #     params={"struct": text.encode("utf-8")},
        # )
        # self.assertEqual(200, result.status_code)
        # result = requests.get(
        #     self.url_prefix + "/convert", params={"struct": answ}
        # )
        # self.assertEqual(200, result.status_code)

    def test_layout_ccc(self):
        headers, data = self.get_headers(
            {
                "struct": "CCC",
                "output_format": "chemical/x-indigo-ket",
                "options": {
                    "input-format": "chemical/x-unknown",
                    "aromatize-skip-superatoms": True,
                    "dearomatize-on-load": False,
                    "gross-formula-add-rsites": True,
                    "ignore-no-chiral-flag": True,
                    "ignore-stereochemistry-errors": True,
                    "mass-skip-error-on-pseudoatoms": False,
                    "smart-layout": True,
                },
            }
        )
        result = requests.post(
            self.url_prefix + "/layout", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)

    def test_layout(self):
        result = requests.post(
            self.url_prefix + "/layout",
            headers={
                "Content-Type": "chemical/x-daylight-smiles",
                "Accept": "chemical/x-mdl-molfile",
            },
            data="C1=CC=CC=C1",
        )
        self.assertEqual(200, result.status_code)
        self.assertEqual(
            """
  6  6  0  0  0  0  0  0  0  0999 V2000
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -0.8660   -0.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -0.8660   -1.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000   -2.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.8660   -1.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.8660   -0.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  2  0  0  0  0
  2  3  1  0  0  0  0
  3  4  2  0  0  0  0
  4  5  1  0  0  0  0
  5  6  2  0  0  0  0
  6  1  1  0  0  0  0
M  END""",
            "\n".join(result.text.splitlines()[2:]),
        )

    def test_layout_selective(self):
        headers, data = self.get_headers(
            {
                "struct": "CCC",
                "output_format": "chemical/x-mdl-molfile",
                "selected": [1, 2],
            }
        )
        result = requests.post(
            self.url_prefix + "/layout", headers=headers, data=data
        )
        result_data = json.loads(result.text)
        self.assertEqual(200, result.status_code)
        self.assertEqual(
            """
  3  2  0  0  0  0  0  0  0  0999 V2000
   -0.8660    0.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.8660    0.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0  0  0  0
  2  3  1  0  0  0  0
M  END""",
            "\n".join(result_data["struct"].splitlines()[2:]),
        )

    def test_layout_selective_reaction(self):
        headers, data = self.get_headers(
            {
                "struct": """$RXN

 -INDIGO- 0100000000

  2  1  0
$MOL

  -INDIGO-01000000002D

  6  6  0     0  0            999 V2000
    0.5450    0.6292    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0001    0.3146    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000   -0.3146    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.5449   -0.6292    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    1.0898   -0.3146    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    1.0898    0.3146    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  2  3  2  0     0  0
  3  4  1  0     0  0
  4  5  2  0     0  0
  5  6  1  0     0  0
  6  1  2  0     0  0
M  END
$MOL

  -INDIGO-01000000002D

 12 13  0     0  0            999 V2000
    3.0898   -0.0001    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    3.7135    1.0801    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    4.9608    1.0803    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    5.5845    0.0001    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    4.9609   -1.0803    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    1.3636   -3.8303    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.8313    0.0001    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.3519    0.9017    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.3931    0.9017    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.9137    0.0001    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   12.0931   -4.9516    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.3519   -0.9016    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  2  3  2  0     0  0
  3  4  1  0     0  0
  4  5  2  0     0  0
  5  6  1  0     0  0
  6  1  2  0     0  0
  4  7  1  0     0  0
  7  8  1  0     0  0
  8  9  2  0     0  0
  9 10  1  0     0  0
 10 11  2  0     0  0
 11 12  1  0     0  0
 12  7  2  0     0  0
M  END
$MOL

  -INDIGO-01000000002D

  6  6  0     0  0            999 V2000
   16.4754    0.9017    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   15.4343    0.9017    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   14.9137    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   15.4343   -0.9017    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   16.4754   -0.9017    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   16.9960    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  2  3  2  0     0  0
  3  4  1  0     0  0
  4  5  2  0     0  0
  5  6  1  0     0  0
  6  1  2  0     0  0
M  END
""",
                "selected": [5, 6],
                "output_format": "chemical/x-mdl-rxnfile",
                "options": {
                    "molfile-saving-skip-date": "1",
                    "molfile-saving-mode": "2000",
                },
            }
        )
        result = requests.post(
            self.url_prefix + "/layout", headers=headers, data=data
        )
        result_data = json.loads(result.text)
        # print(result_data["struct"])
        self.assertEqual(200, result.status_code)
        self.assertEqual(
            """$RXN

 -INDIGO- 0100000000

  2  1
$MOL

  -INDIGO-01000000002D

  6  6  0  0  0  0  0  0  0  0999 V2000
    1.3660    1.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.5000    0.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.5000   -0.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    1.3660   -1.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    2.2321   -0.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    2.2321    0.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0  0  0  0
  2  3  2  0  0  0  0
  3  4  1  0  0  0  0
  4  5  2  0  0  0  0
  5  6  1  0  0  0  0
  6  1  2  0  0  0  0
M  END
$MOL

  -INDIGO-01000000002D

 12 13  0  0  0  0  0  0  0  0999 V2000
    4.7321    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    5.2321    0.8660    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.2321    0.8660    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.7321    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.2321   -0.8660    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    5.2321   -0.8660    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.7321    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.2321    0.8660    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    9.2321    0.8660    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    9.7321    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    9.2321   -0.8660    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.2321   -0.8660    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0  0  0  0
  2  3  2  0  0  0  0
  3  4  1  0  0  0  0
  4  5  2  0  0  0  0
  5  6  1  0  0  0  0
  6  1  2  0  0  0  0
  4  7  1  0  0  0  0
  7  8  1  0  0  0  0
  8  9  2  0  0  0  0
  9 10  1  0  0  0  0
 10 11  2  0  0  0  0
 11 12  1  0  0  0  0
 12  7  2  0  0  0  0
M  END
$MOL

  -INDIGO-01000000002D

  6  6  0  0  0  0  0  0  0  0999 V2000
   13.5981    1.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   12.7321    0.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   12.7321   -0.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   13.5981   -1.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   14.4641   -0.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   14.4641    0.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0  0  0  0
  2  3  2  0  0  0  0
  3  4  1  0  0  0  0
  4  5  2  0  0  0  0
  5  6  1  0  0  0  0
  6  1  2  0  0  0  0
M  END
""",
            result_data["struct"],
        )

    def test_clean(self):
        result = requests.post(
            self.url_prefix + "/clean",
            headers={
                "Content-Type": "chemical/x-daylight-smiles",
                "Accept": "chemical/x-mdl-molfile",
            },
            data="C1=CC=CC=C1",
        )
        self.assertEqual(200, result.status_code)
        self.assertEqual(
            """
  6  6  0  0  0  0  0  0  0  0999 V2000
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  2  0  0  0  0
  2  3  1  0  0  0  0
  3  4  2  0  0  0  0
  4  5  1  0  0  0  0
  5  6  2  0  0  0  0
  6  1  1  0  0  0  0
M  END""",
            "\n".join(result.text.splitlines()[2:]),
        )

    cyclopentadienide_in_group = json.dumps(
        {
            "root": {"nodes": [{"$ref": "mol0"}]},
            "mol0": {
                "type": "molecule",
                "atoms": [
                    {"label": "C", "location": [0, 0, 0], "charge": -1},
                    {"label": "C", "location": [-1, 0, 0]},
                    {"label": "C", "location": [-1.309, -0.951, 0]},
                    {"label": "C", "location": [-0.5, -1.539, 0]},
                    {"label": "C", "location": [0.309, -0.951, 0]},
                ],
                "bonds": [
                    {"type": 1, "atoms": [0, 1]},
                    {"type": 2, "atoms": [1, 2]},
                    {"type": 1, "atoms": [2, 3]},
                    {"type": 2, "atoms": [3, 4]},
                    {"type": 1, "atoms": [4, 0]},
                ],
                "attachmentGroups": [{"id": "0", "atoms": [0, 1, 2, 3, 4]}],
            },
        }
    )

    def post_ket(self, operation, struct, selected=None):
        request = {"struct": struct, "output_format": "chemical/x-indigo-ket"}
        if selected is not None:
            request["selected"] = selected
        headers, data = self.get_headers(request)
        return requests.post(
            self.url_prefix + "/" + operation, headers=headers, data=data
        )

    def test_delocalize_and_localize(self):
        result = self.post_ket("delocalize", self.cyclopentadienide_in_group)
        self.assertEqual(200, result.status_code)
        delocalised = json.loads(result.text)["struct"]
        group = json.loads(delocalised)["mol0"]["attachmentGroups"][0]
        self.assertEqual(-1, group["charge"])

        result = self.post_ket("localize", delocalised)
        self.assertEqual(200, result.status_code)
        localised = json.loads(json.loads(result.text)["struct"])["mol0"]
        self.assertNotIn("charge", localised["attachmentGroups"][0])
        self.assertEqual(
            1, len([a for a in localised["atoms"] if a.get("charge") == -1])
        )

    def test_delocalize_selected(self):
        result = self.post_ket(
            "delocalize", self.cyclopentadienide_in_group, [0, 1, 2]
        )
        self.assertEqual(200, result.status_code)
        untouched = json.loads(json.loads(result.text)["struct"])["mol0"]
        self.assertNotIn("charge", untouched["attachmentGroups"][0])
        self.assertEqual(-1, untouched["atoms"][0]["charge"])

    def ring_at(self, x, y=0, selected=False):
        ring = json.loads(self.cyclopentadienide_in_group)["mol0"]
        for atom in ring["atoms"]:
            atom["location"][0] += x
            atom["location"][1] += y
            if selected:
                atom["selected"] = True
        return ring

    def delocalized_rings(self, struct, selected):
        """The x of every ring of the answer whose group took the charge"""
        result = self.post_ket("delocalize", json.dumps(struct), selected)
        self.assertEqual(200, result.status_code)
        answer = json.loads(json.loads(result.text)["struct"])
        return sorted(
            round(mol["atoms"][0]["location"][0])
            for name, mol in answer.items()
            if name.startswith("mol")
            and mol["attachmentGroups"][0].get("charge") == -1
        )

    def test_delocalize_ring_selected_in_ketcher(self):
        first = self.ring_at(0)
        # A methyl added to the first ring after the second one was drawn:
        # Ketcher numbers it last and writes it as the sixth atom of mol0, so
        # its list does not name the atoms of the second ring here.
        first["atoms"].append({"label": "C", "location": [-1.5, 0.866, 0]})
        first["bonds"].append({"type": 1, "atoms": [1, 5]})
        struct = {
            "root": {"nodes": [{"$ref": "mol0"}, {"$ref": "mol1"}]},
            "mol0": first,
            "mol1": self.ring_at(5, selected=True),
        }
        self.assertEqual([5], self.delocalized_rings(struct, [5, 6, 7, 8, 9]))

    def test_delocalize_product_selected(self):
        reactant_x, agent_x, product_x = -8, 0, 8
        arrow_ends = [{"x": -4, "y": 0, "z": 0}, {"x": 4, "y": 0, "z": 0}]
        struct = {
            "root": {
                "nodes": [
                    {"$ref": "mol0"},
                    {"$ref": "mol1"},
                    {"$ref": "mol2"},
                    {
                        "type": "arrow",
                        "data": {"mode": "open-angle", "pos": arrow_ends},
                    },
                ]
            },
            "mol0": self.ring_at(reactant_x),
            "mol1": self.ring_at(product_x, selected=True),
            "mol2": self.ring_at(agent_x, 3),
        }
        # The product is the second molecule of the KET ...
        self.assertEqual(
            [product_x], self.delocalized_rings(struct, [5, 6, 7, 8, 9])
        )
        # ... and the third one of the reaction, whose order a list without
        # the marks follows.
        struct["mol1"] = self.ring_at(product_x)
        self.assertEqual(
            [product_x], self.delocalized_rings(struct, [10, 11, 12, 13, 14])
        )

    def test_localize_error(self):
        # Benzene with -1 on its attachment group has no Lewis structure.
        benzene_in_charged_group = json.dumps(
            {
                "root": {"nodes": [{"$ref": "mol0"}]},
                "mol0": {
                    "type": "molecule",
                    "atoms": [
                        {"label": "C", "location": [0, 0, 0]},
                        {"label": "C", "location": [-1, 0, 0]},
                        {"label": "C", "location": [-1.5, -0.866, 0]},
                        {"label": "C", "location": [-1, -1.732, 0]},
                        {"label": "C", "location": [0, -1.732, 0]},
                        {"label": "C", "location": [0.5, -0.866, 0]},
                    ],
                    "bonds": [
                        {"type": 4, "atoms": [i, (i + 1) % 6]}
                        for i in range(6)
                    ],
                    "attachmentGroups": [
                        {"id": "0", "charge": -1, "atoms": [0, 1, 2, 3, 4, 5]}
                    ],
                },
            }
        )
        result = self.post_ket("localize", benzene_in_charged_group)
        self.assertEqual(400, result.status_code)
        self.assertIn(
            "Electron localisation is not possible for this structure.",
            json.loads(result.text)["error"],
        )

    def test_automap_no_header(self):
        result = requests.post(
            self.url_prefix + "/automap",
            headers={
                "Content-Type": "chemical/x-daylight-smiles",
                "Accept": "chemical/x-daylight-smiles",
            },
            data="C>>C",
        )
        self.assertEqual(200, result.status_code)
        self.assertEqual("[CH4:1]>>[CH4:1]", result.text)

    def test_automap_correct_header(self):
        result = requests.post(
            self.url_prefix + "/automap",
            headers={
                "Content-Type": "chemical/x-daylight-smiles",
                "Accept": "chemical/x-daylight-smiles",
            },
            data="C>>C",
        )
        self.assertEqual(200, result.status_code)
        self.assertEqual("[CH4:1]>>[CH4:1]", result.text)
        headers, data = self.get_headers(
            {
                "struct": "C>>C",
                "output_format": "chemical/x-daylight-smiles",
                "mode": "discard",
            }
        )
        result = requests.post(
            self.url_prefix + "/automap", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("[CH4:1]>>[CH4:1]", result_data["struct"])
        headers, data = self.get_headers(
            {
                "struct": "C>>C",
                "output_format": "chemical/x-daylight-smiles",
                "mode": "keep",
            }
        )
        result = requests.post(
            self.url_prefix + "/automap", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("[CH4:1]>>[CH4:1]", result_data["struct"])
        headers, data = self.get_headers(
            {
                "struct": "C>>C",
                "output_format": "chemical/x-daylight-smiles",
                "mode": "alter",
            }
        )
        result = requests.post(
            self.url_prefix + "/automap", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("[CH4:1]>>[CH4:1]", result_data["struct"])
        headers, data = self.get_headers(
            {
                "struct": "C>>C",
                "output_format": "chemical/x-daylight-smiles",
                "mode": "clear",
            }
        )
        result = requests.post(
            self.url_prefix + "/automap", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("C>>C", result_data["struct"])

    def test_automap_wrong_header(self):
        headers, data = self.get_headers(
            {
                "struct": "C>>C",
                "output_format": "chemical/x-daylight-smiles",
                "mode": "wrong_mode",
            }
        )
        result = requests.post(
            self.url_prefix + "/automap", headers=headers, data=data
        )
        self.assertEqual(400, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "Must be one of: discard, alter, clear, keep.",
            "".join(result_data["error"]["mode"]),
        )

    def test_automap_wrong_reaction(self):
        headers, data = self.get_headers(
            {
                "struct": "C>C",
                "output_format": "chemical/x-daylight-smiles",
                "mode": "discard",
            }
        )
        result = requests.post(
            self.url_prefix + "/automap", headers=headers, data=data
        )
        self.assertEqual(400, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "struct data not recognized as molecule, query, reaction or reaction query",
            result_data["error"],
        )

    def test_automap_molecule_instead_of_reaction(self):
        headers, data = self.get_headers(
            {
                "struct": "C",
                "output_format": "chemical/x-daylight-smiles",
                "mode": "discard",
            }
        )
        result = requests.post(
            self.url_prefix + "/automap", headers=headers, data=data
        )
        self.assertEqual(400, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "IndigoException: core: <molecule> is not a base reaction",
            result_data["error"],
        )

    def test_calculate_cip_correct(self):
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher 07261618302D 1   1.00000     0.00000     0

 12 12  0     0  0            999 V2000
    9.3770  -13.9546    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   10.2427  -13.4548    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   10.2427  -12.4552    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.1091  -13.9546    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.9749  -13.4548    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.9749  -12.4552    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.1091  -11.9546    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.1091  -14.9550    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.9749  -15.4548    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
   10.2427  -11.4546    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.1091  -10.9548    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
    9.2427  -12.4552    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  2  0     0  0
  2  3  1  0     0  0
  3 10  1  1     0  0
  3  7  1  0     0  0
  7 11  1  6     0  0
  2  4  1  0     0  0
  4  5  2  0     0  0
  5  6  1  0     0  0
  6  7  1  0     0  0
  4  8  1  0     0  0
  8  9  1  0     0  0
  3 12  1  0     0  0
M  END
""",
                "input_format": "chemical/x-mdl-molfile",
                "output_format": "chemical/x-mdl-molfile",
                "options": {"molfile-saving-mode": "2000"},
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate_cip",
            headers=headers,
            data=data,
        )
        self.assertEqual(200, result.status_code)
        res = json.loads(result.text)
        # print(res["struct"])
        self.assertEqual(
            """
 12 12  0  0  0  0  0  0  0  0999 V2000
    9.3770  -13.9546    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   10.2427  -13.4548    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   10.2427  -12.4552    0.0000 C   0  0  2  0  0  0  0  0  0  0  0  0
   11.1091  -13.9546    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.9749  -13.4548    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.9749  -12.4552    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.1091  -11.9546    0.0000 C   0  0  1  0  0  0  0  0  0  0  0  0
   11.1091  -14.9550    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.9749  -15.4548    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
   10.2427  -11.4546    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.1091  -10.9548    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
    9.2427  -12.4552    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  2  0  0  0  0
  2  3  1  0  0  0  0
  3 10  1  1  0  0  0
  3  7  1  0  0  0  0
  7 11  1  6  0  0  0
  2  4  1  0  0  0  0
  4  5  2  0  0  0  0
  5  6  1  0  0  0  0
  6  7  1  0  0  0  0
  4  8  1  0  0  0  0
  8  9  1  0  0  0  0
  3 12  1  0  0  0  0
M  STY  2   1 DAT   2 DAT
M  SLB  2   1   1   2   2
M  SAL   1  1   3
M  SDT   1 INDIGO_CIP_DESC
M  SDD   1     0.0000    0.0000    DR    ALL  1       1
M  SED   1 (s)
M  SAL   2  1   7
M  SDT   2 INDIGO_CIP_DESC
M  SDD   2     0.0000    0.0000    DR    ALL  1       1
M  SED   2 (R)
M  END""",
            "\n".join([s.rstrip() for s in res["struct"].splitlines()[2:]]),
        )

    def test_render(self):
        result = requests.post(
            self.url_prefix + "/render",
            headers={
                "Content-Type": "chemical/x-daylight-smiles",
                "Accept": "image/svg+xml",
            },
            data="C",
        )
        self.assertEqual(200, result.status_code)
        self.assertEqual("image/svg+xml", result.headers["Content-Type"])
        headers, data = self.get_headers({"struct": "C"})
        result = requests.post(
            self.url_prefix + "/render", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        self.assertEqual("image/svg+xml", result.headers["Content-Type"])
        headers, data = self.get_headers(
            {"struct": "C", "output_format": "application/pdf"}
        )
        result = requests.post(
            self.url_prefix + "/render", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        self.assertEqual("application/pdf", result.headers["Content-Type"])
        headers, data = self.get_headers(
            {"struct": "C", "output_format": "image/png"}
        )
        result = requests.post(
            self.url_prefix + "/render", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        self.assertEqual("image/png", result.headers["Content-Type"])

        # GET
        # data = {"struct": "c1ccccc1", "output_format": "image/png"}
        # result = requests.get(self.url_prefix + "/render", params=data)
        # self.assertEqual(200, result.status_code)

        # data = {"struct": "c1ccccc1", "output_format": "image/svg+xml"}
        # result = requests.get(self.url_prefix + "/render", params=data)
        # self.assertEqual(200, result.status_code)

        # data = {"struct": "c1ccccc1", "output_format": "application/pdf"}
        # result = requests.get(self.url_prefix + "/render", params=data)
        # self.assertEqual(200, result.status_code)

    def test_render_with_render_fonts_option(self):
        headers, data = self.get_headers(
            {
                "struct": "C",
                "output_format": "image/svg+xml",
                "options": {"render-fonts": "[]"},
            }
        )
        result = requests.post(
            self.url_prefix + "/render", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        self.assertEqual("image/svg+xml", result.headers["Content-Type"])
        self.assertIn(b"<svg", result.content)

    def test_render_with_custom_font(self):
        font_path = os.path.join(
            joinPathPy("fonts/", __file__), "Almendra-Regular.ttf"
        )
        with open(font_path, "rb") as font_file:
            font_data = base64.b64encode(font_file.read()).decode("ascii")
        fonts = json.dumps([{"name": "Almendra-Regular", "data": font_data}])

        headers, data = self.get_headers(
            {
                "struct": "C",
                "output_format": "image/svg+xml",
                "options": {"render-fonts": fonts},
            }
        )
        result = requests.post(
            self.url_prefix + "/render", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        self.assertEqual("image/svg+xml", result.headers["Content-Type"])
        self.assertIn(b"<svg", result.content)

    def test_renderhighlight(self):
        params = {"struct": "C1=CC=CC=C1", "query": "C"}
        headers, data = self.get_headers(params)
        # POST
        result = requests.post(
            self.url_prefix + "/render", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        self.assertEqual("image/svg+xml", result.headers["Content-Type"])
        # GET
        # result = requests.get(self.url_prefix + "/render", params=params)
        # self.assertEqual(200, result.status_code)

    def test_render_exceptions(self):
        # either query or structure should be present
        headers, data = self.get_headers({})
        result = requests.post(
            self.url_prefix + "/render", headers=headers, data=data
        )
        self.assertEqual(400, result.status_code)
        result_data = json.loads(result.text)
        self.assertIn("_schema", result_data["error"])
        # GET
        # result = requests.get(self.url_prefix + "/render", params={})
        # self.assertEqual(400, result.status_code)
        # render format is wrong
        headers, data = self.get_headers(
            {"struct": "C", "output_format": "foo"}
        )
        result = requests.post(
            self.url_prefix + "/render", headers=headers, data=data
        )
        self.assertEqual(400, result.status_code)
        result_data = json.loads(result.text)
        self.assertIn("output_format", result_data["error"])
        # GET
        # result = requests.get(
        #     self.url_prefix + "/render",
        #     params={"struct": "C", "output_format": "foo"},
        # )
        # self.assertEqual(400, result.status_code)

    def test_render_coloring(self):
        headers, data = self.get_headers(
            {
                "struct": "NO.PF",
                "output_format": "chemical/x-indigo-ket",
            }
        )
        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        ket = json.loads(result.text)["struct"]
        ref_path = joinPathPy("ref/", __file__)
        headers, data = self.get_headers(
            {
                "output_format": "image/png",
                "options": {
                    "render-coloring": False,
                },
                "struct": ket,
            }
        )
        result = requests.post(
            self.url_prefix + "/render",
            headers=headers,
            data=data,
        )
        fname = "render-coloring-false.png"
        with open(os.path.join(ref_path, fname), "wb") as file:
            file.write(result.content)
        with open(os.path.join(ref_path, fname), "rb") as file:
            ref = file.read()
            self.assertEqual(result.content, ref)
        headers, data = self.get_headers(
            {
                "output_format": "image/png",
                "options": {
                    "render-coloring": True,
                },
                "struct": ket,
            }
        )
        result = requests.post(
            self.url_prefix + "/render",
            headers=headers,
            data=data,
        )
        fname = "render-coloring-true.png"
        with open(os.path.join(ref_path, fname), "wb") as file:
            file.write(result.content)
        with open(os.path.join(ref_path, fname), "rb") as file:
            ref = file.read()
            self.assertEqual(result.content, ref)

    def test_json_aromatize_correct(self):
        formats = (
            "chemical/x-mdl-molfile",
            "chemical/x-daylight-smiles",
            "chemical/x-inchi",
        )
        for input_format in formats:
            for output_format in formats:
                headers, data = self.get_headers(
                    {
                        "struct": self.dearomatized_mols[input_format][0],
                        "input_format": input_format,
                        "output_format": output_format,
                    }
                )
                result = requests.post(
                    self.url_prefix + "/aromatize", headers=headers, data=data
                )
                self.assertEqual(200, result.status_code)
                result_data = json.loads(result.text)
                result_struct = result_data["struct"]
                result_format = result_data["format"]
                self.assertEqual(result_format, output_format)
                if output_format in (
                    "chemical/x-mdl-molfile",
                    "chemical/x-mdl-rxnfile",
                ):  # Skip Molfile date
                    self.assertIn(
                        "\n".join(result_struct.splitlines()[2:]).strip(),
                        [
                            "\n".join(m.splitlines()[2:]).strip()
                            for m in self.aromatized_mols[output_format]
                        ],
                    )
                else:
                    self.assertIn(
                        result_struct, self.aromatized_mols[output_format]
                    )

    def test_check(self):
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher 08121615592D 1   1.00000     0.00000     0

 13 12  0     0  0            999 V2000
   22.2500  -10.8750    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   23.2500  -10.8750    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   21.7500  -10.0090    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   21.7500  -11.7410    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   21.2500  -10.8750    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   22.7500  -10.0090    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   22.7500  -11.7410    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   23.1160  -10.3750    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   23.1160  -11.3750    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   21.3840  -11.3750    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   21.3840  -10.3750    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   22.2500   -9.8750    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   22.2500  -11.8750    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  1  3  1  0     0  0
  1  4  1  0     0  0
  1  5  1  0     0  0
  1  6  1  0     0  0
  1  7  1  0     0  0
  1  8  1  0     0  0
  1  9  1  0     0  0
  1 10  1  0     0  0
  1 11  1  0     0  0
  1 12  1  0     0  0
  1 13  1  0     0  0
M  END

"""
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = result.text
        self.assertEqual(
            '{"valence":"Structure contains atoms with unusual valence: (0)"}',
            result_data,
        )

    def test_check_isotope(self):
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher  7232618 42D 1   1.00000     0.00000     0

  3  3  0  0  0  0  0  0  0  0999 V2000
    8.9744   -8.3325    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    9.9756   -8.3325    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    9.4751   -7.4675    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  2  3  1  0     0  0
  3  1  1  0     0  0
M  ISO  2   1   7   2  24
M  END

""",
                "types": ["isotopes"],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = result.text
        self.assertEqual(
            '{"isotopes":"Structure contains atoms with impossible isotopic number: (0,1)"}',
            result_data,
        )

    def test_check_overlap(self):
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher 08221617222D 1   1.00000     0.00000     0

  6  6  0     0  0            999 V2000
    2.5908  -10.5562    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    3.4568  -11.0562    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    3.4568  -12.0563    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    2.5908  -12.5563    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    1.7248  -11.0563    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    1.7248  -11.0562    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  2  3  2  0     0  0
  3  4  1  0     0  0
  4  5  2  0     0  0
  5  6  1  0     0  0
  6  1  2  0     0  0
M  END

""",
                "types": ["overlapping_atoms"],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "Structure contains overlapping atoms: (4,5)",
            result_data["overlapping_atoms"],
        )

    def test_check_stereo(self):
        # up
        headers, data = self.get_headers(
            {
                "struct": """
  -INDIGO-10201021542D

 10 11  0  0  0  0  0  0  0  0999 V2000
   10.2958   -8.7041    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.9326   -8.7062    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   12.9333   -7.9249    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   12.9500   -9.5749    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    9.2625   -7.8874    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    9.2625   -9.6499    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   13.5541   -7.1333    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   13.5750  -10.3708    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.2625   -6.9041    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.4708  -10.7124    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  4  2  1  0  0  0  0
  5  1  1  0  0  0  0
  6  1  1  0  0  0  0
  3  4  1  0  0  0  0
  5  6  1  0  0  0  0
  7  3  1  1  0  0  0
  4  8  1  1  0  0  0
  5  9  1  1  0  0  0
 10  6  1  1  0  0  0
  1  2  2  0  0  0  0
  3  2  1  0  0  0  0
M  END

""",
                "types": [
                    "stereo",
                ],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "Structure contains stereocenters with undefined stereo configuration: (2,5)",
            result_data["stereo"],
        )
        # cis
        headers, data = self.get_headers(
            {
                "struct": r"F/C=C\F",
                "types": [
                    "stereo",
                ],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual({}, result_data)
        # trans
        headers, data = self.get_headers(
            {
                "struct": "F/C=C/F",
                "types": [
                    "stereo",
                ],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual({}, result_data)
        # normal
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher 10171617062D 1   1.00000     0.00000     0

  6  6  0     0  0            999 V2000
   20.5253   -4.7001    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   21.3913   -5.2001    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   21.3913   -6.2001    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   20.5253   -6.7001    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   19.6593   -6.2001    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   19.6593   -5.2001    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  5  6  2  0     0  0
  2  3  1  0     0  0
  3  4  2  0     0  0
  4  5  1  0     0  0
  6  1  1  0     0  0
  1  2  2  0     0  0
M  END
""",
                "types": [
                    "stereo",
                ],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual({}, result_data)

    def test_check_query(self):
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher 09201617322D 1   1.00000     0.00000     0

 27 27  0     0  0            999 V2000
    5.4529   -1.9710    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.4249   -4.3553    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.5034   -8.4509    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.8029  -12.0523    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    3.6382   -2.9124    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    2.7353   -2.5317    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    1.9475   -2.9655    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    1.7705   -4.0012    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.8167   -4.4748    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    5.5503   -3.0363    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    5.5503   -3.9835    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.3559   -5.5946    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    5.5503   -6.2408    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    5.5326   -7.2234    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    4.5478   -7.7943    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    1.7527   -6.2231    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    1.8944   -7.2234    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    2.7707   -7.6925    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    3.6737   -7.3119    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    4.8333   -8.7637    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    5.8778   -9.0646    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.1346  -10.0650    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.1968  -10.4102    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.4623  -11.3929    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.3425   -4.6034    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    4.5399   -2.4419    0.0000 C   0  0  0  0  0  3  0  0  0  0  0  0
    0.9503   -5.7709    0.0000 Q   0  0  0  0  0  0  0  0  0  0  0  0
  5  6  1  0     0  0
  6  7  2  0     0  0
  7  8  1  0     0  0
  8  9  2  0     0  0
  2  9  1  0     0  0
 10 11  2  0     0  0
 12 13  1  0     0  0
 13 14  2  0     0  0
 14 15  1  0     0  0
 16 17  1  0     0  0
 17 18  2  0     0  0
 18 19  1  0     0  0
 15 19  2  0     0  0
 15 20  1  0     0  0
 20 21  1  0     0  0
  3 21  1  0     0  0
 21 22  1  0     0  0
 22 23  1  0     0  0
 23 24  1  0     0  0
  4 24  1  0     0  0
 11 25  1  0     0  0
 12 25  2  0     0  0
  1 26  1  0     0  0
  5 26  2  0     0  0
 10 26  1  0     0  0
  9 27  1  0     0  0
 16 27  2  0     0  0
M  END
""",
                "types": [
                    "valence",
                    "ambiguous_h",
                    "query",
                    "pseudoatoms",
                    "radicals",
                    "stereo",
                    "overlapping_atoms",
                    "overlapping_bonds",
                    "3d",
                    "sgroups",
                    "v3000",
                    "rgroups",
                ],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "Structure contains query features, so valency could not be checked",
            result_data["valence"],
        )
        self.assertEqual(
            "Structure contains query features, so ambiguous H could not be checked",
            result_data["ambiguous_h"],
        )
        self.assertEqual(
            "Structure contains query features", result_data["query"]
        )

    def test_check_pseudoatom(self):
        headers, data = self.get_headers(
            {
                "struct": """
  Marvin  02121015302D

  9  9  0  0  0  0            999 V2000
   -1.8857    2.4750    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -2.6002    2.0625    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -2.6002    1.2375    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -1.8857    0.8250    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -1.1712    1.2375    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -1.1712    2.0625    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -3.3147    2.4750    0.0000 Psd 0  0  0  0  0  0  0  0  0  0  0  0
   -0.4568    2.4750    0.0000 Pol 0  0  0  0  0  0  0  0  0  0  0  0
   -1.8857   -0.0000    0.0000 N   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0  0  0  0
  1  6  2  0  0  0  0
  2  3  2  0  0  0  0
  3  4  1  0  0  0  0
  4  5  2  0  0  0  0
  5  6  1  0  0  0  0
  2  7  1  0  0  0  0
  6  8  1  0  0  0  0
  4  9  1  0  0  0  0
M  END
""",
                "types": [
                    "valence",
                    "ambiguous_h",
                    "query",
                    "pseudoatoms",
                    "radicals",
                    "stereo",
                    "overlapping_atoms",
                    "overlapping_bonds",
                    "3d",
                    "sgroups",
                    "v3000",
                    "rgroups",
                ],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "Structure contains pseudoatoms, so radicals could not be checked",
            result_data["radicals"],
        )
        self.assertEqual(
            "Structure contains pseudoatoms: (6,7)", result_data["pseudoatoms"]
        )

    def test_check_empty(self):
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher 09221617072D 1   1.00000     0.00000     0

  0  0  0     0  0            999 V2000
M  END
""",
                "types": [
                    "valence",
                    "ambiguous_h",
                    "query",
                    "pseudoatoms",
                    "radicals",
                    "stereo",
                    "overlapping_atoms",
                    "overlapping_bonds",
                    "3d",
                    "sgroups",
                    "v3000",
                    "rgroups",
                ],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual({}, result_data)

    def test_check_overlapping_bonds(self):
        # intersecting bonds
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher 09271616302D 1   1.00000     0.00000     0

  4  2  0     0  0            999 V2000
   -0.3081   -0.0005    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.6917   -0.0225    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.1818   -0.5124    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.2038    0.4874    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  3  4  1  0     0  0
M  END
""",
                "types": ["overlapping_bonds"],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "Structure contains overlapping bonds.: (0,1)",
            result_data["overlapping_bonds"],
        )
        # two bonds from one atom:
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher 09271617112D 1   1.00000     0.00000     0

  3  2  0     0  0            999 V2000
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   -0.8660    0.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.8660    0.5000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  1  3  1  0     0  0
M  END
""",
                "types": ["overlapping_bonds"],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual({}, result_data)
        # bonds on the same line
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher 09271617122D 1   1.00000     0.00000     0

  4  2  0     0  0            999 V2000
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    1.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    3.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    4.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  3  4  1  0     0  0
M  END
""",
                "types": ["overlapping_bonds"],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual({}, result_data)
        # parallel bonds
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher 09271617122D 1   1.00000     0.00000     0

  4  2  0     0  0            999 V2000
    0.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    1.0000    0.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    0.0000    1.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    1.0000    1.0000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  3  4  1  0     0  0
M  END
""",
                "types": ["overlapping_bonds"],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual({}, result_data)

    def test_check_reaction_queries(self):
        headers, data = self.get_headers(
            {
                "struct": """$RXN



  2  2  0
$MOL

  Ketcher 10051614552D 1   1.00000     0.00000     0

  1  0  0     0  0            999 V2000
   15.8500   -8.0750    0.0000 Q   0  0  0  0  0  0  0  0  0  0  0  0
M  END
$MOL

  Ketcher 10051614552D 1   1.00000     0.00000     0

  1  0  0     0  0            999 V2000
   18.1250   -8.1750    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
M  END
$MOL

  Ketcher 10051614552D 1   1.00000     0.00000     0

  1  0  0     0  0            999 V2000
   23.0750   -8.0250    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
M  END
$MOL

  Ketcher 10051614552D 1   1.00000     0.00000     0

  1  0  0     0  0            999 V2000
   26.1250   -7.9750    0.0000 Q   0  0  0  0  0  0  0  0  0  0  0  0
M  END
""",
                "types": ["query", "valence"],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            {
                "": "Reaction component check result, Structure contains query features, so valency could not be checked, Structure contains query features",
            },
            result_data,
        )

    def test_check_atoms(self):
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher 10311615312D 1   1.00000     0.00000     0

  2  0  0     0  0            999 V2000
    0.0000    0.0000    0.0000 N   0  0  0  0  0  0  0  0  0  0  0  0
    1.0000    0.0000    0.0000 N   0  0  0  0  0  0  0  0  0  0  0  0
M  END
"""
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual({}, result_data)

    # TODO: Add validation checks for /check

    def test_json_calculate(self):
        headers, data = self.get_headers(
            {"struct": "C", "properties": ("molecular-weight", "gross")}
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("C H4", result_data["gross"])
        self.assertGreater(17, float(result_data["molecular-weight"]))
        self.assertLess(16, float(result_data["molecular-weight"]))

    def test_calculate(self):
        headers, data = self.get_headers({"struct": "C"})
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        # result = requests.post(
        #     self.url_prefix + "/calculate",
        #     headers={
        #         "Content-Type": "chemical/x-daylight-smiles"
        #     },
        #     data="C",
        # )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("16.0429997", result_data["molecular-weight"])

    def test_calculate_components_mol(self):
        headers, data = self.get_headers(
            {
                "struct": "C.CC",
                "properties": (
                    "molecular-weight",
                    "gross",
                    "mass-composition",
                ),
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "16.0429997; 30.0699995", result_data["molecular-weight"]
        )
        self.assertEqual("C H4; C2 H6", result_data["gross"])
        self.assertEqual(
            "C 74.87 H 25.13; C 79.89 H 20.11", result_data["mass-composition"]
        )

    def test_calculate_polymer(self):
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher 11071615122D 1   1.00000     0.00000     0

  7  6  0     0  0            999 V2000
    6.8750   -6.1000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.7410   -6.6000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.6071   -6.1000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    9.4731   -6.6000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   10.3391   -6.1000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.2051   -6.6000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   12.0712   -6.1000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  2  3  1  0     0  0
  3  4  1  0     0  0
  4  5  1  0     0  0
  5  6  1  0     0  0
  6  7  1  0     0  0
M  STY  1   1 SRU
M  SLB  1   1   1
M  SCN  1   1 HT
M  SMT   1 n
M  SAL   1  1   3
M  SBL   1  2   2   3
M  SDI   1  4    8.1740   -7.1000    8.1740   -5.6000
M  SDI   1  4    9.0401   -5.6000    9.0401   -7.1000
M  STY  1   2 SRU
M  SLB  1   2   2
M  SCN  1   2 HT
M  SMT   2 kk
M  SAL   2  2   4   5
M  SBL   2  2   3   5
M  SDI   2  4    9.0401   -7.1000    9.0401   -5.6000
M  SDI   2  4   10.7721   -5.6000   10.7721   -7.1000
M  END
""",
                "properties": (
                    "molecular-weight",
                    "gross",
                    "mass-composition",
                ),
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "calculation error: Cannot calculate mass for structure with repeating units",
            result_data["molecular-weight"],
        )
        self.assertEqual("C4 H10(C H2)n(C2 H4)kk", result_data["gross"])
        self.assertEqual(
            "calculation error: Cannot calculate mass for structure with repeating units",
            result_data["mass-composition"],
        )

    def test_calculate_components_rxn(self):
        headers, data = self.get_headers(
            {
                "struct": """$RXN



  1  1  0
$MOL

  Ketcher 10271616252D 1   1.00000     0.00000     0

  3  1  0     0  0            999 V2000
    7.8420   -6.5250    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.7080   -6.0250    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    5.5500   -6.3250    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
M  END
$MOL

  Ketcher 10271616252D 1   1.00000     0.00000     0

  3  1  0     0  0            999 V2000
   19.9670   -6.1000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   20.8330   -5.6000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   24.9250   -5.6250    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
M  END
""",
                "properties": (
                    "molecular-weight",
                    "gross",
                    "mass-composition",
                ),
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "[30.0699995; 16.0429997] > [30.0699995; 16.0429997]",
            result_data["molecular-weight"],
        )
        self.assertEqual("[C2 H6; C H4] > [C2 H6; C H4]", result_data["gross"])
        self.assertEqual(
            "[C 79.89 H 20.11; C 74.87 H 25.13] > [C 79.89 H 20.11; C 74.87 H 25.13]",
            result_data["mass-composition"],
        )

    def test_calculate_rxn(self):
        headers, data = self.get_headers(
            {
                "struct": "C.CC>>CC.C",
                "properties": (
                    "molecular-weight",
                    "gross",
                    "mass-composition",
                    "most-abundant-mass",
                    "monoisotopic-mass",
                ),
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "[16.0429997] + [30.0699995] > [30.0699995] + [16.0429997]",
            result_data["molecular-weight"],
        )
        self.assertEqual(
            "[16.0313001] + [30.0469501] > [30.0469501] + [16.0313001]",
            result_data["most-abundant-mass"],
        )
        self.assertEqual(
            "[16.0313001] + [30.0469501] > [30.0469501] + [16.0313001]",
            result_data["monoisotopic-mass"],
        )
        self.assertEqual(
            "[C H4] + [C2 H6] > [C2 H6] + [C H4]", result_data["gross"]
        )
        self.assertEqual(
            "[C 74.87 H 25.13] + [C 79.89 H 20.11] > [C 79.89 H 20.11] + [C 74.87 H 25.13]",
            result_data["mass-composition"],
        )

    def test_calculate_undefined_reaction(self):
        with open(
            os.path.join(
                joinPathPy("structures/", __file__), "undefined_2897.ket"
            ),
            "r",
        ) as file:
            r_struct = file.read()

            headers, data = self.get_headers(
                {
                    "struct": r_struct,
                    "properties": (
                        "molecular-weight",
                        "gross",
                        "mass-composition",
                        "most-abundant-mass",
                        "monoisotopic-mass",
                    ),
                }
            )
            result_json = requests.post(
                self.url_prefix + "/calculate", headers=headers, data=data
            )
            self.assertEqual(200, result_json.status_code)
            file_name = os.path.join(
                joinPathPy("ref/", __file__), "undefined_2897_calc.json"
            )
            # write references
            with open(file_name, "w") as file:
                file.write(result_json.text)

            # check
            with open(file_name, "r") as file:
                ref_json = file.read()
                self.assertEqual(result_json.text, ref_json)

    def test_calculate_selected(self):
        ketdata = """{"root":{"nodes":[{"$ref":"mol0"}],"connections":[],"templates":[]},
"mol0":{"type":"molecule","atoms":[{"label":"C","location":[9,7,0],"selected":true},{"label":"C","location":[9,6,0]}],"bonds":[{"type":1,"atoms":[0,1]}]}}"""
        headers, data = self.get_headers(
            {
                "struct": ketdata,
                "input_format": "chemical/x-indigo-ket",
                "selected": [],
                "properties": (
                    "molecular-weight",
                    "gross",
                    "mass-composition",
                ),
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("15.0349997", result_data["molecular-weight"])
        self.assertEqual("C H3", result_data["gross"])
        self.assertEqual("C 79.89 H 20.11", result_data["mass-composition"])

    def test_calculate_selected_benzene(self):
        ketdata = """{"root":{"nodes":[{"$ref":"mol0"}],"connections":[],"templates":[]},
"mol0":{"type":"molecule","atoms":[{"label":"C","location":[8,7,0],"selected":true},{"label":"N","location":[7,7,0]},{"label":"C","location":[8,6,0],"selected":true},
{"label":"C","location":[9,6,0],"selected":true},{"label":"C","location":[10,7,0],"selected":true},{"label":"C","location":[9,8,0],"selected":true},{"label":"C","location":[8,8,0],"selected":true}],
"bonds":[{"type":1,"atoms":[0,1]},{"type":2,"atoms":[0,2]},{"type":1,"atoms":[2,3]},{"type":2,"atoms":[3,4]},{"type":1,"atoms":[4,5]},{"type":2,"atoms":[5,6]},{"type":1,"atoms":[6,0]}]}}"""
        headers, data = self.get_headers(
            {
                "struct": ketdata,
                "selected": [],
                "properties": [
                    "molecular-weight",
                    "most-abundant-mass",
                    "monoisotopic-mass",
                    "gross",
                    "mass-composition",
                ],
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("C6 H5", result_data["gross"])
        self.assertEqual("77.1059982", result_data["molecular-weight"])
        self.assertEqual("C 93.46 H 6.54", result_data["mass-composition"])

    def test_calculate_empty(self):
        headers, data = self.get_headers(
            {
                "struct": """{"root":{"nodes":[],"connections":[],"templates":[]}}""",
                "properties": [
                    "molecular-weight",
                    "most-abundant-mass",
                    "monoisotopic-mass",
                    "gross",
                    "mass-composition",
                ],
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("", result_data["gross"])
        self.assertEqual("", result_data["molecular-weight"])
        self.assertEqual("", result_data["most-abundant-mass"])
        self.assertEqual("", result_data["monoisotopic-mass"])
        self.assertEqual("", result_data["mass-composition"])

    def test_calculate_selected_benzene_2(self):
        headers, data = self.get_headers(
            {
                "struct": """{"root":{"nodes":[{"$ref":"mol0"}],"connections":[],"templates":[]},"mol0":{"type":"molecule","atoms":[
{"label":"C","location":[0,1,0],"selected":true},{"label":"C","location":[1,2,0]},{"label":"C","location":[2,2,0]},
{"label":"C","location":[3,1,0]},{"label":"C","location":[2,0,0]},{"label":"C","location":[1,0,0]}],
"bonds":[{"type":2,"atoms":[0,1]},{"type":1,"atoms":[1,2]},{"type":2,"atoms":[2,3]},{"type":1,"atoms":[3,4]},{"type":2,"atoms":[4,5]},{"type":1,"atoms":[5,0]}]}}""",
                "properties": [
                    "molecular-weight",
                    "most-abundant-mass",
                    "monoisotopic-mass",
                    "gross",
                    "mass-composition",
                ],
                "selected": [],
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("C H", result_data["gross"])
        self.assertEqual("13.0189997", result_data["molecular-weight"])
        self.assertEqual("13.007825", result_data["most-abundant-mass"])
        self.assertEqual("13.007825", result_data["monoisotopic-mass"])
        self.assertEqual("C 92.26 H 7.74", result_data["mass-composition"])

    def test_calculate_query_mol(self):
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher 11081614202D 1   1.00000     0.00000     0

  3  2  0     0  0            999 V2000
    6.4500   -4.5500    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.4500   -4.5500    0.0000 Q   0  0  0  0  0  0  0  0  0  0  0  0
    7.9500   -5.4160    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  8  0     0  0
  2  3  1  0     0  0
M  END
""",
                "properties": [
                    "molecular-weight",
                    "most-abundant-mass",
                    "monoisotopic-mass",
                    "gross",
                    "mass-composition",
                ],
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("C2 H3", result_data["gross"])
        self.assertEqual("27.0459994", result_data["molecular-weight"])
        self.assertEqual("27.0454744", result_data["most-abundant-mass"])
        self.assertEqual("27.0454744", result_data["monoisotopic-mass"])
        self.assertEqual("C 88.82 H 11.18", result_data["mass-composition"])

    def test_calculate_query_mol_selected(self):
        mol = """{"root":{"nodes":[{"$ref":"mol0"}],"connections":[],"templates":[]},"mol0":{"type":"molecule","atoms":[
{"label":"C","location":[0,0,0],"selected":true},{"label":"Q","location":[1,0,0]},{"label":"C","location":[2,0,0]}],"bonds":[{"type":8,"atoms":[0,1]},{"type":1,"atoms":[1,2]}]}}"""
        headers, data = self.get_headers(
            {
                "struct": mol,
                "properties": [
                    "molecular-weight",
                    "most-abundant-mass",
                    "monoisotopic-mass",
                    "gross",
                    "mass-composition",
                ],
                "selected": [],
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("C", result_data["gross"])
        self.assertEqual("12.0109997", result_data["molecular-weight"])
        self.assertEqual("12.0109997", result_data["most-abundant-mass"])
        self.assertEqual("12.0109997", result_data["monoisotopic-mass"])
        self.assertEqual("C 100.00", result_data["mass-composition"])

        mol = """{"root":{"nodes":[{"$ref":"mol0"}],"connections":[],"templates":[]},"mol0":{"type":"molecule","atoms":[
{"label":"C","location":[0,0,0]},{"label":"Q","location":[1,0,0]},{"label":"C","location":[2,0,0],"selected":true}],"bonds":[{"type":8,"atoms":[0,1]},{"type":1,"atoms":[1,2]}]}}"""
        headers, data = self.get_headers(
            {
                "struct": mol,
                "properties": [
                    "molecular-weight",
                    "most-abundant-mass",
                    "monoisotopic-mass",
                    "gross",
                    "mass-composition",
                ],
                "selected": [],
                "options": {
                    "molfile-saving-add-mrv-sma": False,
                },
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("C H3", result_data["gross"])
        self.assertEqual("15.0349997", result_data["molecular-weight"])
        self.assertEqual("15.0344747", result_data["most-abundant-mass"])
        self.assertEqual("15.0344747", result_data["monoisotopic-mass"])
        self.assertEqual("C 79.89 H 20.11", result_data["mass-composition"])

    def test_calculate_query_rxn(self):
        headers, data = self.get_headers(
            {
                "struct": """$RXN



  1  1  0
$MOL

  Ketcher 11081614262D 1   1.00000     0.00000     0

  3  2  0     0  0            999 V2000
    6.4500   -4.5500    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.4500   -4.5500    0.0000 Q   0  0  0  0  0  0  0  0  0  0  0  0
    7.9500   -5.4160    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  8  0     0  0
  2  3  1  0     0  0
M  END
$MOL

  Ketcher 11081614262D 1   1.00000     0.00000     0

  3  2  0     0  0            999 V2000
   13.1000   -4.4920    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
   14.1000   -4.4920    0.0000 N   0  0  0  0  0  0  0  0  0  0  0  0
   14.6000   -5.3580    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  2  3  1  0     0  0
M  END

""",
                "properties": [
                    "molecular-weight",
                    "most-abundant-mass",
                    "monoisotopic-mass",
                    "gross",
                    "mass-composition",
                ],
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("[C2 H3] > [C2 H7 N]", result_data["gross"])
        self.assertEqual(
            "[27.0459994] > [45.0849994]", result_data["molecular-weight"]
        )
        self.assertEqual(
            "[27.0454744] > [45.0837744]", result_data["most-abundant-mass"]
        )
        self.assertEqual(
            "[27.0454744] > [45.0837744]", result_data["monoisotopic-mass"]
        )
        self.assertEqual(
            "[C 88.82 H 11.18] > [C 53.28 H 15.65 N 31.07]",
            result_data["mass-composition"],
        )

    def test_calculate_query_rxn_selected(self):
        rxn = """{"root":{"nodes":[{"$ref":"mol0"},{"$ref":"mol1"},
{"type":"arrow","data":{"mode":"open-angle","pos":[{"x":4,"y":3,"z":0},{"x":8,"y":3,"z":0}]}}],"connections":[],"templates":[]},
"mol0":{"type":"molecule","atoms":[{"label":"C","location":[2,4,0],"selected":true},{"label":"C","location":[2,3,0]},{"label":"C","location":[3,4,0]}],"bonds":[{"type":1,"atoms":[1,2]},{"type":8,"atoms":[0,1]}]},
"mol1":{"type":"molecule","atoms":[{"label":"C","location":[9,4,0]},{"label":"N","location":[10,3,0]},{"label":"C","location":[11,4,0]},{"label":"C","location":[12,3,0]}],"bonds":[{"type":1,"atoms":[0,1]},{"type":1,"atoms":[1,2]},{"type":1,"atoms":[2,3]}]}}"""
        headers, data = self.get_headers(
            {
                "struct": rxn,
                "properties": [
                    "molecular-weight",
                    "most-abundant-mass",
                    "monoisotopic-mass",
                    "gross",
                    "mass-composition",
                ],
                "selected": [],
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "[C] > ",
            result_data["gross"],
        )
        self.assertEqual(
            "[12.0109997] > ",
            result_data["molecular-weight"],
        )
        self.assertEqual(
            "[12.0109997] > ",
            result_data["most-abundant-mass"],
        )
        self.assertEqual(
            "[12.0109997] > ",
            result_data["monoisotopic-mass"],
        )
        self.assertEqual(
            "[C 100.00] > ",
            result_data["mass-composition"],
        )
        rxn = """{"root":{"nodes":[{"$ref":"mol0"},{"$ref":"mol1"},
{"type":"arrow","data":{"mode":"open-angle","pos":[{"x":4,"y":3,"z":0},{"x":8,"y":3,"z":0}]}}],"connections":[],"templates":[]},
"mol0":{"type":"molecule","atoms":[{"label":"C","location":[2,4,0]},{"label":"C","location":[2,3,0]},{"label":"C","location":[3,4,0],"selected":true}],"bonds":[{"type":1,"atoms":[1,2]},{"type":8,"atoms":[0,1]}]},
"mol1":{"type":"molecule","atoms":[{"label":"C","location":[9,4,0]},{"label":"N","location":[10,3,0]},{"label":"C","location":[11,4,0]},{"label":"C","location":[12,3,0]}],"bonds":[{"type":1,"atoms":[0,1]},{"type":1,"atoms":[1,2]},{"type":1,"atoms":[2,3]}]}}"""
        headers, data = self.get_headers(
            {
                "struct": rxn,
                "properties": [
                    "molecular-weight",
                    "most-abundant-mass",
                    "monoisotopic-mass",
                    "gross",
                    "mass-composition",
                ],
                "selected": [
                    2,
                ],
                "options": {
                    "molfile-saving-add-mrv-sma": False,
                },
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("[C H3] > ", result_data["gross"])
        self.assertEqual("[15.0349997] > ", result_data["molecular-weight"])
        self.assertEqual("[15.0344747] > ", result_data["most-abundant-mass"])
        self.assertEqual("[15.0344747] > ", result_data["monoisotopic-mass"])
        self.assertEqual(
            "[C 79.89 H 20.11] > ", result_data["mass-composition"]
        )
        rxn = """{"root":{"nodes":[{"$ref":"mol0"},{"$ref":"mol1"},
{"type":"arrow","data":{"mode":"open-angle","pos":[{"x":4,"y":3,"z":0},{"x":8,"y":3,"z":0}]}}],"connections":[],"templates":[]},
"mol0":{"type":"molecule","atoms":[{"label":"C","location":[2,4,0]},{"label":"C","location":[2,3,0]},{"label":"C","location":[3,4,0],"selected":true}],"bonds":[{"type":1,"atoms":[1,2]},{"type":8,"atoms":[0,1]}]},
"mol1":{"type":"molecule","atoms":[{"label":"C","location":[9,4,0],"selected":true},{"label":"N","location":[10,3,0],"selected":true},{"label":"C","location":[11,4,0],"selected":true},{"label":"C","location":[12,3,0]}],"bonds":[{"type":1,"atoms":[0,1]},{"type":1,"atoms":[1,2]},{"type":1,"atoms":[2,3]}]}}"""
        headers, data = self.get_headers(
            {
                "struct": rxn,
                "properties": [
                    "molecular-weight",
                    "most-abundant-mass",
                    "monoisotopic-mass",
                    "gross",
                    "mass-composition",
                ],
                "selected": [],
                "options": {
                    "molfile-saving-add-mrv-sma": False,
                },
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("[C H3] > [C2 H6 N]", result_data["gross"])
        self.assertEqual(
            "[15.0349997] > [44.0769994]", result_data["molecular-weight"]
        )
        self.assertEqual(
            "[15.0344747] > [44.0759494]", result_data["most-abundant-mass"]
        )
        self.assertEqual(
            "[15.0344747] > [44.0759494]", result_data["monoisotopic-mass"]
        )
        self.assertEqual(
            "[C 79.89 H 20.11] > [C 54.50 H 13.72 N 31.78]",
            result_data["mass-composition"],
        )

    def test_calculate_selected_components_mol(self):
        headers, data = self.get_headers(
            {
                "struct": """{"root":{"nodes":[{"$ref":"mol0"},{"$ref":"mol1"}],"connections":[],"templates":[]},
"mol0":{"type":"molecule","atoms":[{"label":"C","location":[5,8,0],"selected":true},{"label":"C","location":[6,8,0]}],"bonds":[{"type":1,"atoms":[0,1]}]},
"mol1":{"type":"molecule","atoms":[{"label":"C","location":[9,8,0],"selected":true},{"label":"C","location":[10,8,0],"selected":true}],"bonds":[{"type":1,"atoms":[0,1]}]}}""",
                "input_format": "chemical/x-indigo-ket",
                "properties": (
                    "molecular-weight",
                    "gross",
                    "mass-composition",
                ),
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "15.0349997; 30.0699995", result_data["molecular-weight"]
        )
        self.assertEqual("C H3; C2 H6", result_data["gross"])
        self.assertEqual(
            "C 79.89 H 20.11; C 79.89 H 20.11", result_data["mass-composition"]
        )

    def test_calculate_selected_components_rxn(self):
        headers, data = self.get_headers(
            {
                "struct": """{"root":{"nodes":[{"$ref":"mol0"},{"$ref":"mol1"},{"$ref":"mol2"},
{"type":"arrow","data":{"mode":"open-angle","pos":[{"x":7,"y":8,"z":0},{"x":8,"y":8,"z":0}]}},
{"type":"plus","location":[11,8,0],"prop":{}}],"connections":[],"templates":[]},
"mol0":{"type":"molecule","atoms":[{"label":"C","location":[5,8,0],"selected":true},{"label":"C","location":[6,8,0]}],"bonds":[{"type":1,"atoms":[0,1]}]},
"mol1":{"type":"molecule","atoms":[{"label":"C","location":[9,8,0],"selected":true},{"label":"C","location":[10,8,0],"selected":true}],"bonds":[{"type":1,"atoms":[0,1]}]},
"mol2":{"type":"molecule","atoms":[{"label":"C","location":[12,8,0]},{"label":"C","location":[13,8,0]}],"bonds":[{"type":1,"atoms":[0,1]}]}}""",
                "input_format": "chemical/x-indigo-ket",
                "selected": [],
                "properties": (
                    "molecular-weight",
                    "gross",
                    "mass-composition",
                ),
            }
        )
        result = requests.post(
            self.url_prefix + "/calculate", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "[15.0349997] > [30.0699995]", result_data["molecular-weight"]
        )
        self.assertEqual("[C H3] > [C2 H6]", result_data["gross"])
        self.assertEqual(
            "[C 79.89 H 20.11] > [C 79.89 H 20.11]",
            result_data["mass-composition"],
        )

    def test_convert_inchi_aux(self):
        params = {
            "struct": "c1ccccc1",
            "output_format": "chemical/x-inchi-aux",
        }
        headers, data = self.get_headers(params)
        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_data = json.loads(result.text)
        self.assertEqual("chemical/x-inchi-aux", result_data["format"])
        self.assertIn("AuxInfo=", result_data["struct"])

        # result = requests.get(self.url_prefix + "/convert", params=params)
        # self.assertIn("AuxInfo=", result.text)

    def test_convert_chemaxon_smiles(self):
        params = {
            "struct": "CC[*]",
            "output_format": "chemical/x-chemaxon-cxsmiles",
        }
        headers, data = self.get_headers(params)
        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_data = json.loads(result.text)
        self.assertEqual("chemical/x-chemaxon-cxsmiles", result_data["format"])
        self.assertEqual("CC%91.[*]%91", result_data["struct"])

        # result = requests.get(self.url_prefix + "/convert", params=params)
        # self.assertEqual("CC%91.[*]%91", result.text)

    def test_convert_daylight_smiles(self):
        """Issue #3580: daylight SMILES must not contain extended SMILES block"""
        ket_path = os.path.join(
            joinPathPy("structures/", __file__), "issue_3580.ket"
        )
        with open(ket_path, "r") as f:
            ket_3580 = f.read()
        params = {
            "struct": ket_3580,
            "output_format": "chemical/x-daylight-smiles",
        }
        headers, data = self.get_headers(params)
        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_data = json.loads(result.text)
        self.assertEqual(200, result.status_code)
        self.assertEqual("chemical/x-daylight-smiles", result_data["format"])
        self.assertNotIn(
            "|",
            result_data["struct"],
            "Daylight SMILES should not contain extended SMILES block",
        )

    # TODO: Add validation checks for /calculate

    def test_stereo(self):
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher 03071819152D 1   1.00000     0.00000     0

  7  6  0     0  0            999 V2000
    7.2750   -2.8750    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.5338   -3.8409    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.4997   -4.0997    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.9997   -4.9658    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    9.9997   -4.9658    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.6678   -4.3409    0.0000 O   0  0  0  0  0  0  0  0  0  0  0  0
    8.3998   -3.3409    0.0000 N   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  2  3  1  0     0  0
  3  4  1  0     0  0
  4  5  1  0     0  0
  2  6  1  0     0  0
  2  7  1  0     0  0
M  END

    """,
                "types": ["query", "stereo"],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        result_data = json.loads(result.text)
        self.assertEqual(
            "Structure contains stereocenters with undefined stereo configuration: (1)",
            result_data["stereo"],
        )
        headers, data = self.get_headers(
            {
                "struct": """
Ketcher 03071820162D 1   1.00000     0.00000     0

  7  7  0     0  0            999 V2000
    6.1956   -7.4385    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    5.5784   -6.6550    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    5.8007   -5.6826    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.6960   -5.2488    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.2021   -7.4385    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.6025   -5.6819    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    7.8249   -6.6550    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  6  7  1  1     0  0
  5  7  1  1     0  0
  1  5  1  1     0  0
  4  6  1  1     0  0
  3  4  1  1     0  0
  2  3  1  1     0  0
  1  2  1  1     0  0
M  END
""",
                "types": ["query", "stereo"],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        result_data = json.loads(result.text)
        self.assertEqual({}, result_data)

    def test_chiral(self):
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher 12021612452D 1   1.00000     0.00000     0

 45 42  0     0  0            999 V2000
    7.3640   -2.5680    9.2346 Ca  0  0  0  0  0  0  0  0  0  0  0  0
    8.0647   -3.0537   10.1222 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.6967   -2.3175   10.8796 C   0  0  0  0  0  0  0  0  0  0  0  0
    9.3974   -2.8034   11.7673 Nb  0  0  0  0  0  0  0  0  0  0  0  0
   10.0293   -2.0671   12.5246 C   0  0  0  0  0  0  0  0  0  0  0  0
   10.7301   -2.5529   13.4123 Se  0  0  0  0  0  0  0  0  0  0  0  0
   11.3620   -1.8167   14.1698 C   0  0  0  0  0  0  0  0  0  0  0  0
   12.0628   -2.3024   15.0573 Ge  0  0  0  0  0  0  0  0  0  0  0  0
   12.6946   -1.5662   15.8148 C   0  0  0  0  0  0  0  0  0  0  0  0
   13.3954   -2.0521   16.7023 C   0  0  0  0  0  0  0  0  0  0  0  0
   14.0273   -1.3158   17.4598 C   0  0  0  0  0  0  0  0  0  0  0  0
   14.7281   -1.8016   18.3475 C   0  0  0  0  0  0  0  0  0  0  0  0
   15.3600   -1.0654   19.1048 S   0  0  0  0  0  0  0  0  0  0  0  0
   16.0608   -1.5511   19.9924 C   0  0  0  0  0  0  0  0  0  0  0  0
   16.6927   -0.8149   20.7499 C   0  0  0  0  0  0  0  0  0  0  0  0
   17.3934   -1.3007   21.6375 C   0  0  0  0  0  0  0  0  0  0  0  0
   18.0254   -0.5645   22.3948 Ca  0  0  0  0  0  0  0  0  0  0  0  0
   17.4624   -2.5227   21.7677 F   0  0  0  0  0  0  0  0  0  0  0  0
   16.1296   -2.7732   20.1226 F   0  0  0  0  0  0  0  0  0  0  0  0
   14.7970   -3.0235   18.4776 F   0  0  0  0  0  0  0  0  0  0  0  0
   13.9584   -0.0938   17.3296 Cl  0  0  0  0  0  0  0  0  0  0  0  0
   12.6258   -0.3443   15.6845 Cl  0  0  0  0  0  0  0  0  0  0  0  0
   11.2932   -0.5947   14.0395 Cl  0  0  0  0  0  0  0  0  0  0  0  0
    9.9604   -0.8451   12.3944 Cl  0  0  0  0  0  0  0  0  0  0  0  0
   15.0153   -6.2242   18.8656 Ca  0  0  0  0  0  0  0  0  0  0  0  0
   15.7847   -6.0797   19.8155 O   0  0  0  0  0  0  0  0  0  0  0  0
    6.7015  -10.4726    8.7015 Se  0  0  0  0  0  0  0  0  0  0  0  0
    7.4024  -10.9583    9.5891 C   0  0  0  0  0  0  0  0  0  0  0  0
    8.0343  -10.2221   10.3467 Ge  0  0  0  0  0  0  0  0  0  0  0  0
    8.7351  -10.7079   11.2342 C   0  0  0  0  0  0  0  0  0  0  0  0
    9.3669   -9.9716   11.9915 As  0  0  0  0  0  0  0  0  0  0  0  0
   10.0677  -10.4574   12.8792 C   0  0  0  0  0  0  0  0  0  0  0  0
   10.6997   -9.7213   13.6367 C   0  0  0  0  0  0  0  0  0  0  0  0
   11.4004  -10.2070   14.5242 C   0  0  0  0  0  0  0  0  0  0  0  0
   12.0323   -9.4708   15.2817 Ge  0  0  0  0  0  0  0  0  0  0  0  0
   12.7330   -9.9566   16.1693 C   0  0  0  0  0  0  0  0  0  0  0  0
   13.3650   -9.2203   16.9267 Se  0  0  0  0  0  0  0  0  0  0  0  0
   14.0658   -9.7061   17.8144 Se  0  0  0  0  0  0  0  0  0  0  0  0
    9.3423  -10.9133   11.9955 Ge  0  0  0  0  0  0  0  0  0  0  0  0
   10.6307   -8.4993   13.5065 As  0  0  0  0  0  0  0  0  0  0  0  0
   12.9987  -11.0994   16.5408 Se  0  0  0  0  0  0  0  0  0  0  0  0
    7.4713  -12.1804    9.7193 Sb  0  0  0  0  0  0  0  0  0  0  0  0
    7.9654   -9.0001   10.2164 Sb  0  0  0  0  0  0  0  0  0  0  0  0
   11.4693  -11.4291   14.6545 Sb  0  0  0  0  0  0  0  0  0  0  0  0
   10.3334  -11.6004   13.2508 Sb  0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  2  3  1  0     0  0
  3  4  1  0     0  0
  4  5  1  0     0  0
  5  6  1  0     0  0
  6  7  1  0     0  0
  7  8  1  0     0  0
  8  9  1  0     0  0
  9 10  1  0     0  0
 10 11  1  0     0  0
 11 12  1  0     0  0
 12 13  1  0     0  0
 13 14  1  0     0  0
 14 15  1  0     0  0
 15 16  1  0     0  0
 16 17  1  0     0  0
 16 18  1  0     0  0
 14 19  1  0     0  0
 12 20  1  0     0  0
 11 21  1  0     0  0
  9 22  1  0     0  0
  7 23  1  0     0  0
  5 24  1  0     0  0
 25 26  2  0     0  0
 27 28  1  0     0  0
 28 29  1  0     0  0
 29 30  1  0     0  0
 30 31  1  0     0  0
 31 32  1  0     0  0
 32 33  1  0     0  0
 33 34  1  0     0  0
 34 35  1  0     0  0
 35 36  1  0     0  0
 36 37  1  0     0  0
 37 38  1  0     0  0
 32 39  1  0     0  0
 33 40  1  0     0  0
 36 41  1  0     0  0
 28 42  1  0     0  0
 29 43  1  0     0  0
 34 44  1  0     0  0
 32 45  1  0     0  0
M  CHG  2   1  -1  17  -1
M  END
""",
                "types": ["query", "chiral"],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        result_data = json.loads(result.text)
        self.assertEqual("Structure contains chirality", result_data["chiral"])
        headers, data = self.get_headers(
            {
                "struct": """
  Ketcher 03071819482D 1   1.00000     0.00000     0

  6  6  0     1  1            999 V2000
    5.1750   -4.7000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.0410   -5.2000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    6.0410   -6.2000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    5.1750   -6.7000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    4.3090   -6.2000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
    4.3090   -5.2000    0.0000 C   0  0  0  0  0  0  0  0  0  0  0  0
  1  2  1  0     0  0
  2  3  1  0     0  0
  3  4  1  0     0  0
  4  5  1  0     0  0
  5  6  1  0     0  0
  6  1  1  0     0  0
M  END

""",
                "types": ["query", "chiral"],
            }
        )
        result = requests.post(
            self.url_prefix + "/check", headers=headers, data=data
        )
        result_data = json.loads(result.text)
        self.assertEqual({}, result_data)

    def test_convert_cdxml(self):
        params = {
            "struct": "c1ccccc1",
            "output_format": "chemical/x-cdxml",
        }
        headers, data = self.get_headers(params)
        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_data = json.loads(result.text)
        self.assertEqual("chemical/x-cdxml", result_data["format"])
        self.assertIn("CDXML", result_data["struct"])

    def test_convert_explicit_hydrogens_auto(self):
        params = {
            "struct": "CC.[HH]",
            "mode": "auto",
            "output_format": "chemical/x-daylight-smiles",
            "input_format": "chemical/x-daylight-smiles",
        }
        headers, data = self.get_headers(params)
        result = requests.post(
            self.url_prefix + "/convert_explicit_hydrogens",
            headers=headers,
            data=data,
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "C([H])([H])([H])C([H])([H])[H].[H][H]", result_data["struct"]
        )
        params = {
            "struct": result_data["struct"],
            "output_format": "chemical/x-daylight-smiles",
            "input_format": "chemical/x-daylight-smiles",
        }
        headers, data = self.get_headers(params)
        result = requests.post(
            self.url_prefix + "/convert_explicit_hydrogens",
            headers=headers,
            data=data,
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("CC.[HH]", result_data["struct"])

    def test_convert_explicit_hydrogens_fold(self):
        params = {
            "struct": "C([H])([H])([H])C([H])([H])[H]",
            "mode": "fold",
            "output_format": "chemical/x-daylight-smiles",
            "input_format": "chemical/x-daylight-smiles",
        }
        headers, data = self.get_headers(params)
        result = requests.post(
            self.url_prefix + "/convert_explicit_hydrogens",
            headers=headers,
            data=data,
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("CC", result_data["struct"])

    def test_convert_explicit_hydrogens_unfold(self):
        params = {
            "struct": "CC",
            "mode": "unfold",
            "output_format": "chemical/x-daylight-smiles",
            "input_format": "chemical/x-daylight-smiles",
        }
        headers, data = self.get_headers(params)
        result = requests.post(
            self.url_prefix + "/convert_explicit_hydrogens",
            headers=headers,
            data=data,
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "C([H])([H])([H])C([H])([H])[H]", result_data["struct"]
        )

    def test_convert_explicit_hydrogens_auto_h(self):
        params = {
            "struct": "[HH]",
            "mode": "auto",
            "output_format": "chemical/x-daylight-smiles",
            "input_format": "chemical/x-daylight-smiles",
        }
        headers, data = self.get_headers(params)
        result = requests.post(
            self.url_prefix + "/convert_explicit_hydrogens",
            headers=headers,
            data=data,
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("[H][H]", result_data["struct"])
        params = {
            "struct": result_data["struct"],
            "output_format": "chemical/x-daylight-smiles",
            "input_format": "chemical/x-daylight-smiles",
        }
        headers, data = self.get_headers(params)
        result = requests.post(
            self.url_prefix + "/convert_explicit_hydrogens",
            headers=headers,
            data=data,
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("[HH]", result_data["struct"])

    # --- valence-mode over the /v2 channel -------------------------------
    #
    # Regression cover for issue #3823: `valence-mode` had no impact on
    # fold/unfold hydrogens. The option reached the Indigo session fine, but
    # MoleculeAutoLoader never forwarded it to MoleculeJsonLoader, so KET input
    # — Ketcher's native format — silently kept the BIOVIA-2009 model.
    #
    # Core behaviour is pinned per-format by
    # api/c/tests/unit/tests/loader_options.cpp; these cases cover what it
    # cannot reach: the HTTP layer and the fold/unfold operation on top of it.

    # Verbatim from the issue: a bare, neutral aluminium. Under BIOVIA-2017 it
    # is an intercepted metal, so unfolding adds no H.
    KET_BARE_AL = (
        '{"ket_version":"2.0.0","root":{"nodes":[{"$ref":"mol0"}],'
        '"connections":[],"templates":[]},"mol0":{"type":"molecule",'
        '"atoms":[{"label":"Al","location":[9.2,-6.35,0]}]}}'
    )

    # Lithium bonded to an explicit hydrogen. A SATURATED metal: interception
    # assigns valence = conn = 1 and the legacy ladder independently arrives at
    # valence 1 / hyd 0, so the two modes must agree. Kept as a negative control
    # because this shape was originally mistaken for "the option does nothing".
    KET_LI_H = (
        '{"root":{"nodes":[{"$ref":"mol0"}]},"mol0":{"type":"molecule",'
        '"atoms":[{"label":"Li","location":[0,0,0]},'
        '{"label":"H","location":[1.5,0,0]}],'
        '"bonds":[{"type":1,"atoms":[0,1]}]}}'
    )

    def _unfold_with_valence_mode(self, struct, mode, input_format):
        params = {
            "struct": struct,
            "mode": "unfold",
            "output_format": "chemical/x-daylight-smiles",
            "input_format": input_format,
            "options": {"valence-mode": mode},
        }
        headers, data = self.get_headers(params)
        result = requests.post(
            self.url_prefix + "/convert_explicit_hydrogens",
            headers=headers,
            data=data,
        )
        self.assertEqual(200, result.status_code, result.text)
        return json.loads(result.text)["struct"]

    def test_valence_mode_metal_ket_biovia_2017_adds_no_hydrogens(self):
        self.assertEqual(
            "[Al]",
            self._unfold_with_valence_mode(
                self.KET_BARE_AL, "biovia-2017", "chemical/x-indigo-ket"
            ),
        )

    def test_valence_mode_metal_ket_biovia_2009_adds_hydrogens(self):
        # Unfolding materialises implicit hydrogens as separate ATOMS, so the
        # SMILES is the expanded form, not the collapsed [AlH3].
        self.assertEqual(
            "[Al]([H])([H])[H]",
            self._unfold_with_valence_mode(
                self.KET_BARE_AL, "biovia-2009", "chemical/x-indigo-ket"
            ),
        )

    def test_valence_mode_default_matches_biovia_2009(self):
        # "default" is an alias for the legacy table, not "choose for me".
        self.assertEqual(
            self._unfold_with_valence_mode(
                self.KET_BARE_AL, "biovia-2009", "chemical/x-indigo-ket"
            ),
            self._unfold_with_valence_mode(
                self.KET_BARE_AL, "default", "chemical/x-indigo-ket"
            ),
        )

    def test_valence_mode_applies_to_molfile_and_ket_alike(self):
        # The defect was format-specific: molfile honoured the option while KET
        # ignored it. Asserting both against the same expectation is what makes
        # a per-format gap visible again.
        molfile = (
            "\n  Indigo  0000000002D\n\n"
            "  1  0  0  0  0  0  0  0  0  0999 V2000\n"
            "    0.0000    0.0000    0.0000 Al  0  0  0  0  0  0  0  0  0  0  0  0\n"
            "M  END\n"
        )
        for mode, expected in (
            ("biovia-2009", "[Al]([H])([H])[H]"),
            ("biovia-2017", "[Al]"),
        ):
            self.assertEqual(
                expected,
                self._unfold_with_valence_mode(
                    molfile, mode, "chemical/x-mdl-molfile"
                ),
                "molfile disagrees with the matrix for {}".format(mode),
            )
            self.assertEqual(
                expected,
                self._unfold_with_valence_mode(
                    self.KET_BARE_AL, mode, "chemical/x-indigo-ket"
                ),
                "KET disagrees with molfile for {}".format(mode),
            )

    def test_valence_mode_saturated_metal_is_mode_independent(self):
        # Negative control — see KET_LI_H above.
        self.assertEqual(
            self._unfold_with_valence_mode(
                self.KET_LI_H, "biovia-2009", "chemical/x-indigo-ket"
            ),
            self._unfold_with_valence_mode(
                self.KET_LI_H, "biovia-2017", "chemical/x-indigo-ket"
            ),
        )

    def test_convert_explicit_hydrogens_reaction(self):
        params = {
            "struct": "CC>>C",
            "mode": "auto",
            "output_format": "chemical/x-daylight-smiles",
            "input_format": "chemical/x-daylight-smiles",
        }
        headers, data = self.get_headers(params)
        result = requests.post(
            self.url_prefix + "/convert_explicit_hydrogens",
            headers=headers,
            data=data,
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual(
            "C([H])([H])([H])C([H])([H])[H]>>C([H])([H])([H])[H]",
            result_data["struct"],
        )
        params = {
            "struct": result_data["struct"],
            "output_format": "chemical/x-daylight-smiles",
            "input_format": "chemical/x-daylight-smiles",
        }
        headers, data = self.get_headers(params)
        result = requests.post(
            self.url_prefix + "/convert_explicit_hydrogens",
            headers=headers,
            data=data,
        )
        self.assertEqual(200, result.status_code)
        result_data = json.loads(result.text)
        self.assertEqual("CC>>C", result_data["struct"])

    def test_convert_sequences(self):
        lib_file = "monomer_library.ket"
        lib_path = os.path.join(joinPathPy("structures/", __file__), lib_file)
        with open(lib_path, "r") as file:
            monomer_library = file.read()

        monomer_struct = "ACGTU"

        headers, data = self.get_headers(
            {
                "struct": monomer_struct,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-rna-sequence",
                "output_format": "chemical/x-indigo-ket",
            }
        )
        result_rna = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        headers, data = self.get_headers(
            {
                "struct": monomer_struct,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-rna-sequence",
                "output_format": "chemical/x-sequence",
            }
        )

        result_rna_1 = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        self.assertEqual(
            json.loads(result_rna_1.text)["struct"], monomer_struct
        )

        # test autodetect RNA
        headers, data = self.get_headers(
            {
                "struct": monomer_struct,
                "options": {
                    "monomerLibrary": monomer_library,
                    "sequence-type": "RNA",
                },
                "output_format": "chemical/x-sequence",
            }
        )
        result_rna_ad = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        self.assertEqual(
            json.loads(result_rna_ad.text)["struct"], monomer_struct
        )

        headers, data = self.get_headers(
            {
                "struct": monomer_struct,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-dna-sequence",
                "output_format": "chemical/x-indigo-ket",
            }
        )
        result_dna = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        headers, data = self.get_headers(
            {
                "struct": monomer_struct,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-dna-sequence",
                "output_format": "chemical/x-sequence",
            }
        )
        result_dna_1 = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        self.assertEqual(
            json.loads(result_dna_1.text)["struct"], monomer_struct
        )

        # test autodetect DNA
        headers, data = self.get_headers(
            {
                "struct": monomer_struct,
                "options": {
                    "monomerLibrary": monomer_library,
                    "sequence-type": "DNA",
                },
                "output_format": "chemical/x-sequence",
            }
        )
        result_dna_ad = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        self.assertEqual(
            json.loads(result_dna_ad.text)["struct"], monomer_struct
        )

        headers, data = self.get_headers(
            {
                "struct": monomer_struct,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-peptide-sequence",
                "output_format": "chemical/x-indigo-ket",
            }
        )
        result_peptide = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        # test autodetect PEPTIDE
        headers, data = self.get_headers(
            {
                "struct": "QWERTYUIOPASDFGHKLCVNM",
                "options": {
                    "monomerLibrary": monomer_library,
                    "sequence-type": "DNA",
                },
                "output_format": "chemical/x-indigo-ket",
            }
        )
        result_peptide_ad_dna = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        headers, data = self.get_headers(
            {
                "struct": monomer_struct,
                "options": {
                    "monomerLibrary": monomer_library,
                },
                "output_format": "chemical/x-sequence",
            }
        )
        result_peptide_ad = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        self.assertEqual(
            json.loads(result_peptide_ad.text)["struct"], monomer_struct
        )

        peptide_3 = "AlaCysGlyThrSec"
        headers, data = self.get_headers(
            {
                "struct": peptide_3,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-peptide-sequence-3-letter",
                "output_format": "chemical/x-indigo-ket",
            }
        )
        result_ket_3 = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        # test autodetect PEPTIDE-3-LETTER
        headers, data = self.get_headers(
            {
                "struct": peptide_3,
                "options": {
                    "monomerLibrary": monomer_library,
                    "sequence-type": "PEPTIDE",
                },
                "output_format": "chemical/x-sequence",
            }
        )
        result_peptide_3_ad = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        self.assertEqual(
            json.loads(result_peptide_3_ad.text)["struct"], monomer_struct
        )

        headers, data = self.get_headers(
            {
                "struct": peptide_3,
                "options": {"monomerLibrary": monomer_library},
                "output_format": "chemical/x-sequence",
            }
        )
        result_peptide_3_ad_no_type = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        self.assertEqual(
            json.loads(result_peptide_3_ad_no_type.text)["struct"],
            monomer_struct,
        )

        headers, data = self.get_headers(
            {
                "struct": json.loads(result_ket_3.text)["struct"],
                "options": {"monomerLibrary": monomer_library},
                "output_format": "chemical/x-peptide-sequence-3-letter",
            }
        )
        result_peptide_3 = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        self.assertEqual(
            json.loads(result_peptide_3.text)["struct"], peptide_3
        )

        headers, data = self.get_headers(
            {
                "struct": "ACDEFGHIKLMNOPQRSRUVWY",
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-peptide-sequence",
                "output_format": "chemical/x-sequence",
            }
        )
        result_peptide_1 = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        self.assertEqual(
            json.loads(result_peptide_1.text)["struct"],
            "ACDEFGHIKLMNOPQRSRUVWY",
        )

        ref_path = joinPathPy("ref/", __file__)

        # with open(os.path.join(ref_path, "rna_ref") + ".ket", "w") as file:
        #     file.write(result_rna.text)
        # with open(os.path.join(ref_path, "dna_ref") + ".ket", "w") as file:
        #     file.write(result_dna.text)
        # with open(os.path.join(ref_path, "peptide_ref") + ".ket", "w") as file:
        #     file.write(result_peptide.text)
        # with open(
        #     os.path.join(ref_path, "peptide_ref_ad") + ".ket", "w"
        # ) as file:
        #     file.write(result_peptide_ad_dna.text)

        with open(os.path.join(ref_path, "rna_ref") + ".ket", "r") as file:
            rna_ref = file.read()
            self.assertEqual(result_rna.text, rna_ref)

        with open(os.path.join(ref_path, "dna_ref") + ".ket", "r") as file:
            dna_ref = file.read()
            self.assertEqual(result_dna.text, dna_ref)

        with open(os.path.join(ref_path, "peptide_ref") + ".ket", "r") as file:
            peptide_ref = file.read()
            self.assertEqual(result_peptide.text, peptide_ref)
            self.assertEqual(result_ket_3.text, peptide_ref)

        with open(
            os.path.join(ref_path, "peptide_ref_ad") + ".ket", "r"
        ) as file:
            peptide_ref = file.read()
            self.assertEqual(result_peptide_ad_dna.text, peptide_ref)

    def test_convert_fasta(self):
        ref_path = joinPathPy("ref/", __file__)
        struct_path = joinPathPy("structures/", __file__)

        # peptides
        with open(
            os.path.join(struct_path, "test_peptide") + ".fasta", "r"
        ) as file:
            peptide_fasta = file.read()

        lib_file = "monomer_library.ket"
        lib_path = os.path.join(joinPathPy("structures/", __file__), lib_file)
        with open(lib_path, "r") as file:
            monomer_library = file.read()

        headers, data = self.get_headers(
            {
                "struct": peptide_fasta,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-peptide-fasta",
                "output_format": "chemical/x-indigo-ket",
            }
        )

        result_peptide_ket = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        headers, data = self.get_headers(
            {
                "struct": peptide_fasta,
                "options": {"monomerLibrary": monomer_library},
                "output_format": "chemical/x-indigo-ket",
            }
        )

        result_peptide_ket_auto = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        headers, data = self.get_headers(
            {
                "struct": peptide_fasta,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-peptide-fasta",
                "output_format": "chemical/x-fasta",
            }
        )

        result_peptide_fasta = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        # write references
        # with open(
        #     os.path.join(ref_path, "peptide_fasta_ref") + ".fasta", "w"
        # ) as file:
        #     file.write(json.loads(result_peptide_fasta.text)["struct"])
        # with open(
        #     os.path.join(ref_path, "peptide_fasta_ref") + ".ket", "w"
        # ) as file:
        #     file.write(json.loads(result_peptide_ket.text)["struct"])

        # check
        with open(
            os.path.join(ref_path, "peptide_fasta_ref") + ".fasta", "r"
        ) as file:
            self.assertEqual(
                json.loads(result_peptide_fasta.text)["struct"], file.read()
            )

        with open(
            os.path.join(ref_path, "peptide_fasta_ref") + ".ket", "r"
        ) as file:
            peptide_fasta_ket_ref = file.read()
        self.assertEqual(
            json.loads(result_peptide_ket.text)["struct"],
            peptide_fasta_ket_ref,
        )
        self.assertEqual(
            json.loads(result_peptide_ket_auto.text)["struct"],
            peptide_fasta_ket_ref,
        )

        # RNA
        with open(
            os.path.join(struct_path, "test_rna") + ".fasta", "r"
        ) as file:
            rna_fasta = file.read()

        headers, data = self.get_headers(
            {
                "struct": rna_fasta,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-rna-fasta",
                "output_format": "chemical/x-indigo-ket",
            }
        )

        result_rna_ket = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        headers, data = self.get_headers(
            {
                "struct": rna_fasta,
                "options": {
                    "sequence-type": "RNA",
                    "monomerLibrary": monomer_library,
                },
                "output_format": "chemical/x-indigo-ket",
            }
        )

        result_rna_ket_auto = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        headers, data = self.get_headers(
            {
                "struct": rna_fasta,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-rna-fasta",
                "output_format": "chemical/x-fasta",
            }
        )

        result_rna_fasta = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        # write references
        # with open(
        #     os.path.join(ref_path, "rna_fasta_ref") + ".fasta", "w"
        # ) as file:
        #     file.write(json.loads(result_rna_fasta.text)["struct"])
        # with open(
        #     os.path.join(ref_path, "rna_fasta_ref") + ".ket", "w"
        # ) as file:
        #     file.write(json.loads(result_rna_ket.text)["struct"])

        # check
        with open(
            os.path.join(ref_path, "rna_fasta_ref") + ".fasta", "r"
        ) as file:
            self.assertEqual(
                json.loads(result_rna_fasta.text)["struct"], file.read()
            )

        with open(
            os.path.join(ref_path, "rna_fasta_ref") + ".ket", "r"
        ) as file:
            rna_ket_ref = file.read()
        self.assertEqual(
            json.loads(result_rna_ket.text)["struct"], rna_ket_ref
        )
        self.assertEqual(
            json.loads(result_rna_ket_auto.text)["struct"], rna_ket_ref
        )

        # DNA
        with open(
            os.path.join(struct_path, "test_dna") + ".fasta", "r"
        ) as file:
            dna_fasta = file.read()

        headers, data = self.get_headers(
            {
                "struct": dna_fasta,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-dna-fasta",
                "output_format": "chemical/x-indigo-ket",
            }
        )

        result_dna_ket = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        headers, data = self.get_headers(
            {
                "struct": dna_fasta,
                "options": {
                    "sequence-type": "DNA",
                    "monomerLibrary": monomer_library,
                },
                "output_format": "chemical/x-indigo-ket",
            }
        )

        result_dna_ket_auto = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        headers, data = self.get_headers(
            {
                "struct": dna_fasta,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-dna-fasta",
                "output_format": "chemical/x-fasta",
            }
        )

        result_dna_fasta = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )

        # write references
        # with open(
        #     os.path.join(ref_path, "dna_fasta_ref") + ".fasta", "w"
        # ) as file:
        #     file.write(json.loads(result_dna_fasta.text)["struct"])
        # with open(
        #     os.path.join(ref_path, "dna_fasta_ref") + ".ket", "w"
        # ) as file:
        #     file.write(json.loads(result_dna_ket.text)["struct"])

        # check
        with open(
            os.path.join(ref_path, "dna_fasta_ref") + ".fasta", "r"
        ) as file:
            self.assertEqual(
                json.loads(result_dna_fasta.text)["struct"], file.read()
            )

        with open(
            os.path.join(ref_path, "dna_fasta_ref") + ".ket", "r"
        ) as file:
            dna_ket_ref = file.read()
        self.assertEqual(
            json.loads(result_dna_ket.text)["struct"], dna_ket_ref
        )
        self.assertEqual(
            json.loads(result_dna_ket_auto.text)["struct"], dna_ket_ref
        )

    def test_convert_idt(self):
        fname = "idt_maxmgc"
        idt_prefix = os.path.join(joinPathPy("structures/", __file__), fname)

        lib_file = "monomer_library.ket"
        lib_path = os.path.join(joinPathPy("structures/", __file__), lib_file)
        with open(lib_path, "r") as file:
            monomer_library = file.read()

        # IDT to ket
        with open(idt_prefix + ".idt", "r") as file:
            idt = file.read()

        headers, data = self.get_headers(
            {
                "struct": idt,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-idt",
                "output_format": "chemical/x-indigo-ket",
            }
        )

        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_ket = json.loads(result.text)["struct"]

        ref_prefix = os.path.join(joinPathPy("ref/", __file__), fname)
        # write references
        # with open(ref_prefix + ".ket", "w") as file:
        #     file.write(result_ket)

        # check
        with open(ref_prefix + ".ket", "r") as file:
            ref_ket = file.read()
        self.assertEqual(result_ket, ref_ket)

        # check autodetect IDT
        headers, data = self.get_headers(
            {
                "struct": idt,
                "options": {"monomerLibrary": monomer_library},
                "output_format": "chemical/x-indigo-ket",
            }
        )
        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_ket = json.loads(result.text)["struct"]
        self.assertEqual(result_ket, ref_ket)

        # Ket to IDT
        headers, data = self.get_headers(
            {
                "struct": result_ket,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-indigo-ket",
                "output_format": "chemical/x-idt",
            }
        )

        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_idt = json.loads(result.text)["struct"]
        self.assertEqual(idt, result_idt)

    def test_convert_helm(self):
        fname = "helm_ambiguous"

        lib_file = "monomer_library.ket"
        lib_path = os.path.join(joinPathPy("structures/", __file__), lib_file)
        with open(lib_path, "r") as file:
            monomer_library = file.read()

        helm_struct = "PEPTIDE1{(D,N,I)}|PEPTIDE2{(D+N+I)}$$$$V2.0"
        # HELM to ket
        headers, data = self.get_headers(
            {
                "struct": helm_struct,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-helm",
                "output_format": "chemical/x-indigo-ket",
            }
        )

        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_ket = json.loads(result.text)["struct"]

        ref_prefix = os.path.join(joinPathPy("ref/", __file__), fname)
        # write references
        # with open(ref_prefix + ".ket", "w") as file:
        #     file.write(result_ket)

        # check
        with open(ref_prefix + ".ket", "r") as file:
            ref_ket = file.read()
        self.assertEqual(result_ket, ref_ket)

        # HELM autodetect
        headers, data = self.get_headers(
            {
                "struct": helm_struct,
                "options": {"monomerLibrary": monomer_library},
                "output_format": "chemical/x-indigo-ket",
            }
        )

        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_ket = json.loads(result.text)["struct"]
        self.assertEqual(result_ket, ref_ket)

        # Ket to HELM
        headers, data = self.get_headers(
            {
                "struct": result_ket,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-indigo-ket",
                "output_format": "chemical/x-helm",
            }
        )

        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_helm = json.loads(result.text)["struct"]
        self.assertEqual(helm_struct, result_helm)

    def test_convert_biln(self):
        lib_file = "monomer_library.ket"
        lib_path = os.path.join(joinPathPy("structures/", __file__), lib_file)
        with open(lib_path, "r") as file:
            monomer_library = file.read()

        biln_struct = "A-K"
        helm_ref = "PEPTIDE1{A.K}$$$$V2.0"

        # BILN to KET
        headers, data = self.get_headers(
            {
                "struct": biln_struct,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-biln",
                "output_format": "chemical/x-indigo-ket",
            }
        )
        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_ket = json.loads(result.text)["struct"]

        # KET to BILN
        headers, data = self.get_headers(
            {
                "struct": result_ket,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-indigo-ket",
                "output_format": "chemical/x-biln",
            }
        )
        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_biln = json.loads(result.text)["struct"]
        self.assertEqual(biln_struct, result_biln)

        # KET to HELM (verify via HELM round-trip)
        headers, data = self.get_headers(
            {
                "struct": result_ket,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-indigo-ket",
                "output_format": "chemical/x-helm",
            }
        )
        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_helm = json.loads(result.text)["struct"]
        self.assertEqual(helm_ref, result_helm)

        # BILN with terminal alias cross-link
        biln_cross = "ac(1,2).A-K(1,3)"
        helm_cross_ref = (
            "PEPTIDE1{[ac]}|PEPTIDE2{A.K}"
            "$PEPTIDE1,PEPTIDE2,1:R2-2:R3$$$V2.0"
        )
        headers, data = self.get_headers(
            {
                "struct": biln_cross,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-biln",
                "output_format": "chemical/x-helm",
            }
        )
        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_helm = json.loads(result.text)["struct"]
        self.assertEqual(helm_cross_ref, result_helm)

        # BILN with cross-links
        biln_cross = "A-C(1,3).C(1,3)"
        helm_cross_ref = (
            "PEPTIDE1{A.C}|PEPTIDE2{C}" "$PEPTIDE1,PEPTIDE2,2:R3-1:R3$$$V2.0"
        )
        headers, data = self.get_headers(
            {
                "struct": biln_cross,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-biln",
                "output_format": "chemical/x-helm",
            }
        )
        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        result_helm = json.loads(result.text)["struct"]
        self.assertEqual(helm_cross_ref, result_helm)

    def test_macro_props(self):
        structs_path = joinPathPy("structures/", __file__)
        file_path = os.path.join(structs_path, "props_double_dna.ket")
        with open(file_path, "r") as file:
            double_dna = file.read()

        headers, data = self.get_headers(
            {
                "struct": double_dna,
                "options": {"json-saving-pretty": True, "nac": "0.2"},
                "input_format": "chemical/x-indigo-ket",
            }
        )

        result = requests.post(
            self.url_prefix + "/calculateMacroProperties",
            headers=headers,
            data=data,
        )
        result_json = json.loads(result.text)["properties"]

        file_name = os.path.join(
            joinPathPy("ref/", __file__), "props_double_dna.json"
        )
        # write references
        # with open(file_name, "w") as file:
        #     file.write(result_json)

        # check
        with open(file_name, "r") as file:
            ref_json = file.read()
        self.assertEqual(result_json, ref_json)

    def test_2816(self):
        lib_file = "monomer_library.ket"
        lib_path = os.path.join(joinPathPy("structures/", __file__), lib_file)
        with open(lib_path, "r") as file:
            monomer_library = file.read()
        headers, data = self.get_headers(
            {
                "struct": "ACDGHKMNRSRUVWY",
                "options": {
                    "monomerLibrary": monomer_library,
                    "sequence-type": "RNA",
                    "json-use-native-precision": True,
                },
                "output_format": "chemical/x-indigo-ket",
            }
        )
        result_rna_2816 = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_json = json.loads(result_rna_2816.text)["struct"]

        file_name = os.path.join(joinPathPy("ref/", __file__), "2816_rna.ket")
        # write references
        # with open(file_name, "w") as file:
        #     file.write(result_json)
        with open(file_name, "r") as file:
            ref_json = file.read()

        # check
        self.assertEqual(result_json, ref_json)

        headers, data = self.get_headers(
            {
                "struct": "ACDGHKMNRSRUVWY",
                "options": {
                    "monomerLibrary": monomer_library,
                    "sequence-type": "DNA",
                    "json-use-native-precision": True,
                },
                "output_format": "chemical/x-indigo-ket",
            }
        )
        result_dna_2816 = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_json = json.loads(result_dna_2816.text)["struct"]

        file_name = os.path.join(joinPathPy("ref/", __file__), "2816_dna.ket")
        # write references
        # with open(file_name, "w") as file:
        #     file.write(result_json)
        with open(file_name, "r") as file:
            ref_json = file.read()

        # check
        self.assertEqual(result_json, ref_json)

        headers, data = self.get_headers(
            {
                "struct": "ACDGHIKMNRSRUVWY",
                "options": {
                    "monomerLibrary": monomer_library,
                    "sequence-type": "PEPTIDE",
                    "json-use-native-precision": True,
                },
                "output_format": "chemical/x-indigo-ket",
            }
        )
        result_peptide_2816 = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_json = json.loads(result_peptide_2816.text)["struct"]

        file_name = os.path.join(
            joinPathPy("ref/", __file__), "2816_peptide.ket"
        )
        # write references
        # with open(file_name, "w") as file:
        #     file.write(result_json)
        with open(file_name, "r") as file:
            ref_json = file.read()

        # check
        self.assertEqual(result_json, ref_json)

        headers, data = self.get_headers(
            {
                "struct": "acdghikmnrsruvwy",
                "options": {
                    "monomerLibrary": monomer_library,
                    "sequence-type": "PEPTIDE",
                    "json-use-native-precision": True,
                },
                "output_format": "chemical/x-indigo-ket",
            }
        )
        result_peptide_2816 = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_json = json.loads(result_peptide_2816.text)["struct"]

        # check
        with open(file_name, "r") as file:
            ref_json = file.read()
        self.assertEqual(result_json, ref_json)

    def test_expand_monomer(self):
        lib_file = "monomer_library.ket"
        lib_path = os.path.join(joinPathPy("structures/", __file__), lib_file)
        with open(lib_path, "r") as file:
            monomer_library = file.read()
        with open(
            os.path.join(
                joinPathPy("structures/", __file__), "expand_no_selection.ket"
            ),
            "r",
        ) as file:
            struct = file.read()
        headers, data = self.get_headers(
            {
                "struct": struct,
                "options": {
                    "monomerLibrary": monomer_library,
                    "json-use-native-precision": True,
                    "json-saving-pretty": True,
                },
                "output_format": "chemical/x-indigo-ket",
            }
        )
        result = requests.post(
            self.url_prefix + "/expand", headers=headers, data=data
        )
        result_json = json.loads(result.text)["struct"]

        file_name = os.path.join(
            joinPathPy("ref/", __file__), "expanded_no_selection.ket"
        )
        # write references
        # with open(file_name, "w") as file:
        #     file.write(result_json)
        with open(file_name, "r") as file:
            ref_json = file.read()

        # check
        self.assertEqual(result_json, ref_json)

        with open(
            os.path.join(
                joinPathPy("structures/", __file__), "expand_selection.ket"
            ),
            "r",
        ) as file:
            struct = file.read()
        headers, data = self.get_headers(
            {
                "struct": struct,
                "options": {
                    "monomerLibrary": monomer_library,
                    "json-use-native-precision": True,
                    "json-saving-pretty": True,
                },
                "output_format": "chemical/x-indigo-ket",
            }
        )
        result = requests.post(
            self.url_prefix + "/expand", headers=headers, data=data
        )
        result_json = json.loads(result.text)["struct"]

        file_name = os.path.join(
            joinPathPy("ref/", __file__), "expanded_selection.ket"
        )
        # write references
        # with open(file_name, "w") as file:
        #     file.write(result_json)
        with open(file_name, "r") as file:
            ref_json = file.read()

        # check
        self.assertEqual(result_json, ref_json)

    def test_expand_without_monomers(self):
        headers, data = self.get_headers(
            {
                "struct": "c1ccccc1",
                "output_format": "chemical/x-daylight-smiles",
            }
        )
        result = requests.post(
            self.url_prefix + "/expand", headers=headers, data=data
        )
        self.assertEqual(200, result.status_code)
        self.assertEqual("c1ccccc1", json.loads(result.text)["struct"])

    def test_monomer_library(self):
        with open(
            os.path.join(
                joinPathPy("structures/", __file__), "lib_rna_preset_g.sdf"
            ),
            "r",
        ) as file:
            struct = file.read()
        headers, data = self.get_headers(
            {
                "struct": struct,
                "options": {
                    "json-use-native-precision": True,
                    "json-saving-pretty": True,
                },
                "input_format": "chemical/x-monomer-library",
                "output_format": "chemical/x-monomer-library",
            }
        )
        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_json = json.loads(result.text)["struct"]

        file_name = os.path.join(
            joinPathPy("ref/", __file__), "lib_rna_preset_g.ket"
        )
        # write references
        # with open(file_name, "w") as file:
        #     file.write(result_json)
        with open(file_name, "r") as file:
            ref_json = file.read()

        # check
        self.assertEqual(result_json, ref_json)

    def test_monomer_library_ket(self):
        with open(
            os.path.join(
                joinPathPy("structures/", __file__), "lib_rna_preset_g.ket"
            ),
            "r",
        ) as file:
            struct = file.read()
        headers, data = self.get_headers(
            {
                "struct": struct,
                "options": {
                    "json-use-native-precision": True,
                    "json-saving-pretty": True,
                    "molfile-saving-skip-date": True,
                    "monomer-library-saving-mode": "sdf",
                },
                "input_format": "chemical/x-monomer-library",
                "output_format": "chemical/x-monomer-library",
            }
        )
        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_sdf = json.loads(result.text)["struct"]

        file_name = os.path.join(
            joinPathPy("ref/", __file__), "lib_rna_preset_g_ref.sdf"
        )
        # write references
        # with open(file_name, "w") as file:
        #     file.write(result_sdf)
        with open(file_name, "r") as file:
            ref_sdf = file.read()

        # check
        self.assertEqual(result_sdf, ref_sdf)

    def test_convert_axolabs(self):
        fname = "axolabs"

        lib_file = "monomer_library.ket"
        lib_path = os.path.join(joinPathPy("structures/", __file__), lib_file)
        with open(lib_path, "r") as file:
            monomer_library = file.read()

        axolabs_struct = "5'-dI(5MdC)AmA(NHC6)GmTm-3'"
        # AxoLabs to ket
        headers, data = self.get_headers(
            {
                "struct": axolabs_struct,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-axo-labs",
                "output_format": "chemical/x-indigo-ket",
            }
        )

        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_ket = json.loads(result.text)["struct"]

        ref_prefix = os.path.join(joinPathPy("ref/", __file__), fname)
        # write references
        # with open(ref_prefix + ".ket", "w") as file:
        #     file.write(result_ket)

        # check
        with open(ref_prefix + ".ket", "r") as file:
            ref_ket = file.read()
        self.assertEqual(result_ket, ref_ket)

        # AxoLabs autodetect
        headers, data = self.get_headers(
            {
                "struct": axolabs_struct,
                "options": {"monomerLibrary": monomer_library},
                "output_format": "chemical/x-indigo-ket",
            }
        )

        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_ket = json.loads(result.text)["struct"]
        self.assertEqual(result_ket, ref_ket)

        # Ket to AxoLabs
        headers, data = self.get_headers(
            {
                "struct": result_ket,
                "options": {"monomerLibrary": monomer_library},
                "input_format": "chemical/x-indigo-ket",
                "output_format": "chemical/x-axo-labs",
            }
        )

        result = requests.post(
            self.url_prefix + "/convert", headers=headers, data=data
        )
        result_axolabs = json.loads(result.text)["struct"]
        self.assertEqual(axolabs_struct, result_axolabs)


if __name__ == "__main__":
    unittest.main(verbosity=2, warnings="ignore")
