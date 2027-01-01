"""Offline and builder instructions travel with each releasable folder."""
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]


class Guides(unittest.TestCase):
    def test_module_instructions(self):
        for manifest in [*ROOT.glob('machines/**/machine.json'), *ROOT.glob('extensions/*/extension.json')]:
            path = manifest.with_name('HOWTO.txt')
            with self.subTest(module=manifest.parent.name):
                self.assertFalse(path.is_symlink())
                raw = path.read_bytes()
                self.assertLessEqual(len(raw), 512)
                self.assertTrue(all(32 <= c <= 126 or c in (10, 13) for c in raw))
                text = ' '.join(raw.decode('ascii').split())
                self.assertTrue(1 <= len(text) <= 240, text)
