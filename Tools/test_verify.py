"""Run with python -m unittest discover -s Tools."""
from itertools import product
import json
from pathlib import Path
import tempfile
import unittest

from Verify import EXPECTED_TESTS, check_report, commands
from VerifySource import check_source, header_errors


class VerificationTests(unittest.TestCase):
    def test_build_matrix(self):
        for system, setup, validate, no_unity in product(
                ("Windows", "Linux", "Darwin"), (False, True), (False, True), (False, True)):
            with self.subTest(system=system, setup=setup, validate=validate, no_unity=no_unity):
                steps = commands(Path("UE 5.8/Engine"), Path("Report"), system,
                                 setup_only=setup, validate_only=validate, no_unity=no_unity)
                for flag in ("-DisableUnity", "-DisableAdaptiveUnity"):
                    self.assertEqual(steps[0].count(flag), int(no_unity))
                    self.assertFalse(any(flag in step for step in steps[1:]))
                self.assertIn("-ValidateOnly", steps[-1 if setup else -2])
                self.assertEqual(len(steps), 5 - setup - 2 * validate)
                imports = [i for i, step in enumerate(steps) if "-run=FOLDRetroImport" in step]
                self.assertEqual(imports, [] if validate else [2])
                if imports:
                    self.assertIn("-run=FOLDFoundation", steps[1])
                    self.assertNotIn("-UpdateLayout", steps[2])
                self.assertEqual("-ExecCmds=Automation RunTests FOLD." in steps[-1], not setup)
                logs = [arg.split("=", 1)[1] for step in steps for arg in step
                        if arg.startswith(("-Log=", "-abslog="))]
                self.assertEqual(len(logs), len(steps))
                self.assertEqual(len(set(logs)), len(steps))

    def test_incomplete_report_is_rejected(self):
        with tempfile.TemporaryDirectory() as directory:
            report = Path(directory)
            rows = [dict(fullTestPath=name, state="Success") for name in sorted(EXPECTED_TESTS)]
            rows[0]["state"] = "NotRun"
            for tests in (rows, rows[1:]):
                (report / "index.json").write_text(json.dumps(dict(tests=tests)), encoding="utf-8")
                with self.assertRaises(SystemExit):
                    check_report(report)

    def test_uht_metadata(self):
        def errors(text):
            return list(header_errors(Path("Example.h"), text))
        self.assertTrue(errors('UPROPERTY(Config, Category="Simulation")'))
        self.assertFalse(errors('UPROPERTY(Config)'))
        self.assertFalse(errors('UPROPERTY(Config, EditDefaultsOnly,\n Category="Simulation")'))
        self.assertTrue(errors('#include "Example.generated.h"\n#include "Invalid.h"'))

    def test_folder_cycle(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for source, target in (("A", "B"), ("B", "A")):
                folder = root / "FalloutOld" / source
                folder.mkdir(parents=True)
                (folder / "File.h").write_text(f'#include "{target}/File.h"\n', encoding="utf-8")
            with self.assertRaisesRegex(SystemExit, "Circular header dependencies"):
                check_source(root, set())
