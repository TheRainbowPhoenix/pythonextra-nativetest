import json
from pathlib import Path
import tempfile
import unittest
import xml.etree.ElementTree as ET

from report import catalog, clean, evaluate, markdown, write


class ReportTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.spec = self.root / "cases"
        self.spec.write_text("poll 21 -50 M29 4.4.4 Timeout\nonly 1 - M30 - Lookup\n")
        self.c = self.root / "kit-citron.serial"
        self.r = self.root / "kit-rush.serial"
        self.c.write_text(
            "BEGIN citron\nK poll 00000015\nK only 00000001\nEND citron\n"
        )
        self.good = "BEGIN rush\nK poll ffffffce\nEND rush\n"
        self.r.write_text(self.good)

    def test_native_values_and_scope(self):
        report = evaluate(self.root, self.spec)
        self.assertTrue(clean(report))
        self.assertEqual(report["paired"]["both_passed"], 1)
        self.assertEqual(report["targets"]["citron"]["mapped"], ["M29", "M30"])
        self.assertEqual(report["targets"]["rush"]["mapped"], ["4.4.4"])
        self.assertEqual(report["targets"]["rush"]["passed"], 1)
        self.assertEqual(report["targets"]["citron"]["shared"], 1)
        self.assertIn("-50 / -50", markdown(report))
        write(self.root, report)
        self.assertEqual(
            json.loads((self.root / "comparison.json").read_text()), report
        )
        self.assertEqual(
            len(ET.parse(self.root / "comparison.xml").findall(".//testcase")), 3
        )

    def test_wrong_code(self):
        self.r.write_text(self.good.replace("ffffffce", "00000015"))
        report = evaluate(self.root, self.spec)
        self.assertFalse(clean(report))
        self.assertEqual(report["targets"]["rush"]["failed"], 1)
        self.assertEqual(report["paired"]["both_passed"], 0)
        self.assertEqual(report["paired"]["disagreements"], ["poll"])
        write(self.root, report)
        self.assertEqual(
            len(ET.parse(self.root / "comparison.xml").findall(".//failure")), 1
        )

    def test_bad_evidence(self):
        for extra in (
            "K poll ffffffce",
            "K only 00000001",
            "K new 00000001",
            "K poll 123",
            "PANIC",
            "END rush",
        ):
            with self.subTest(extra=extra):
                self.r.write_text(self.good.replace("END rush", extra + "\nEND rush"))
                self.assertFalse(clean(evaluate(self.root, self.spec)))
        for data in (
            "",
            "BEGIN rush\nEND rush\n",
            self.good[:-10],
            self.good.replace("rush", "citron"),
        ):
            self.r.write_text(data)
            self.assertFalse(clean(evaluate(self.root, self.spec)))
        self.r.unlink()
        self.assertFalse(clean(evaluate(self.root, self.spec)))

    def test_duplicate_catalog(self):
        self.spec.write_text(self.spec.read_text() * 2)
        with self.assertRaises(ValueError):
            catalog(self.spec)


if __name__ == "__main__":
    unittest.main()
