import os
import unittest
from vmar_image_boundary import NativePresets

@unittest.skipUnless(os.environ.get('VMAR_IMAGE_LIB'), 'Defina VMAR_IMAGE_LIB')
class NativeTest(unittest.TestCase):
    def test_presets(self):
        p = NativePresets(os.environ['VMAR_IMAGE_LIB'])
        self.assertEqual(p.get('o2_0058').lambda_, .775)
        self.assertEqual(p.get('r2_base').lambda_, 0)
        self.assertEqual(p.get('o2_0041').radius_quantile, .95)
        self.assertEqual(p.get('o2_0073').temperature, .5)
        with self.assertRaises(ValueError): p.get('invalid')

if __name__ == '__main__': unittest.main()
