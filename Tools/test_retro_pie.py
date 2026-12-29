from pathlib import Path
import json
import struct
import tempfile
import unittest

import RetroPIE


class RetroPIETests(unittest.TestCase):
    def test_one_capture_per_layout_and_size(self):
        layout = Path(__file__).resolve().parents[1] / "ArtSource/UI/FieldConsole/Retro/FullHD/Layout.json"
        views = json.loads(layout.read_text(encoding="utf-8-sig"))["views"]
        actual = [cmd for cmd in RetroPIE.commands(views, RetroPIE.SIZES) if cmd.startswith("Capture ")]
        expected = [f"Capture {view} {size}" for view in views for size in RetroPIE.SIZES]
        self.assertEqual(len(expected), 333)
        self.assertCountEqual(actual, expected)

    def test_reject_incomplete_or_unfocused_capture(self):
        with tempfile.TemporaryDirectory() as directory:
            images = Path(directory)
            png = images / "Run_1024x768_Inventory.png"
            # Only the PNG signature, size and final chunk are used by the report reader.
            header = struct.pack(">8s8xII", b"\x89PNG\r\n\x1a\n", 1024, 768)
            png.write_bytes(header + b"IEND\xaeB\x60\x82")
            log = ("FOLD probe top=FOLDCharacterScreen_0 depth=1 focus=1\n"
                   "FOLD QA Shot Run_1024x768_Inventory\nFOLD QA done")

            def check(text):
                RetroPIE.check(text, images, "Run", ["Inventory"], ["1024x768"])

            check(log)
            for bad in (log.replace("focus=1", "focus=0"), log.replace("depth=1", "depth=2"),
                        log.replace("CharacterScreen", "StartMenu"), log.replace("done", "stopped"),
                        log + "\n" + log, "FOLD QA done", log + "\nFOLD probe key=Escape handled=0",
                        "Ensure condition failed\n" + log):
                with self.subTest(bad=bad), self.assertRaises(SystemExit):
                    check(bad)
            png.write_bytes(header)
            with self.assertRaises(SystemExit):
                check(log)
