import os
import sys
import unittest
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "python"))
from vmar_image_stream import ImageStream, validate_action, ChangeMonitor

class StreamTest(unittest.TestCase):
    def setUp(self):
        self.s = ImageStream(os.environ["VMAR_IMAGE_LIBRARY"])

    def test_extract_and_reset(self):
        f = self.s.extract(bytes([255, 0, 0]) * 20, 5, 4)
        self.assertEqual(len(f), 112)
        self.assertTrue(self.s.observe(f, 0)["restarted"])
        self.assertEqual(self.s.observe(f, 1)["change"], 0)
        with self.assertRaises(ValueError):
            self.s.observe(f, 1)
        self.assertTrue(self.s.observe(f, 10)["restarted"])
        self.s.reset()
        self.assertTrue(self.s.observe(f, 0)["restarted"])

    def test_invalid(self):
        with self.assertRaises(ValueError):
            self.s.extract(b"123", 3, 3)
        with self.assertRaises(ValueError):
            self.s.observe([float("nan")] * 112, 0)

    def test_change_review(self):
        m = ChangeMonitor(3, 0.5, consecutive=2)
        results = [m.observe(v, "distance-v1") for v in [0]*3 + [1]*4]
        self.assertFalse(results[0]["ready"])
        self.assertTrue(any(r["review"] for r in results))
        with self.assertRaises(ValueError):
            m.observe(1, "other-schema")
        m.reset()
        self.assertFalse(m.observe(1, "other-schema")["ready"])

    def test_allowed_actions(self):
        allowed = {"key": lambda p: p.get("key") in {"left", "right"}}
        self.assertEqual(validate_action(("key", {"key": "left"}), allowed)[0], "key")
        with self.assertRaises(ValueError):
            validate_action(("click", {}), allowed)

if __name__ == "__main__":
    unittest.main()
