"""Check the public inventory independently of the private release test."""
import tempfile
import unittest
from pathlib import Path

from world_inventory import catalogue, compare, inventory


class InventoryTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.area = Path(folder.name)
        (self.area / 'area.lst').write_text('a.are\nb.are\n$\n')
        (self.area / 'map-identities.txt').write_text('b 3 1 exclude\n')
        self.first = '#ROOMS\n#1\nField~\nTall grass.~\n0 0 2\nD0\n~\n~\n0 -1 2\nS\n#0\n'
        self.second = '#ROOMS\n#2\nPath~\n~\n0 0 1\nS\n#3\nPool~\n~\n0 0 7\nS\n#0\n'
        (self.area / 'a.are').write_text(self.first)
        (self.area / 'b.are').write_text(self.second)
        self.before = catalogue(inventory(self.area))

    def change(self, file, text):
        (self.area / file).write_text(text)
        return set(compare(self.before, catalogue(inventory(self.area))))

    def test_words(self):
        self.assertFalse(self.change('a.are', self.first.replace('Tall grass.', 'Thick grass.')))

    def test_exclusion_and_reuse(self):
        for record in ['b 3 1 room', 'b 3 2 exclude']:
            self.assertEqual(self.change('map-identities.txt', record + "\n"), {'b changed identities'})

    def test_exit(self):
        for edit in [self.first.replace('-1 2', '-1 3'), self.first.replace('D0', 'D1')]:
            self.assertEqual(self.change('a.are', edit), {'a changed topology', 'a changed boundaries'})
        self.assertEqual(self.change('a.are', self.first.replace('0 -1', '1 -1')), {'a changed topology'})

    def test_invalid(self):
        for file, text in [('map-identities.txt', 'a 3 1 exclude\n'), ('a.are', self.first.replace('-1 2', '-1 4')),
                           ('a.are', self.first.replace('#1', '#2')), ('map-identities.txt', 'b 3 0 room\n'),
                           ('map-identities.txt', 'b 3 1 room')]:
            with self.subTest(file=file, text=text):
                path = self.area / file
                saved = path.read_bytes()
                with self.assertRaises(ValueError):
                    self.change(file, text)
                path.write_bytes(saved)


if __name__ == '__main__':
    unittest.main()
