import os
import unittest
from vmar_image_boundary import Boundary, Action, State, Policy, B09_FROZEN

class TestBoundary(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.b = Boundary(os.environ['VMAR_BOUNDARY_LIB'])

    def test_accept_cautious_defer_reject(self):
        def d(a,b,**kw): return self.b.decide([(1,a,.7),(2,b,.3)],1,1,**kw)
        self.assertEqual(d(.5,2).action, Action.ACCEPT)
        self.assertTrue(d(2,4).cautious)
        self.assertEqual(d(1,1.001).state, State.AMBIGUOUS)
        self.assertEqual(d(4,9).action, Action.REJECT)
        self.assertEqual(d(2,4,policy=Policy(1.5,3,.01,.95)).action, Action.DEFER)
        self.assertEqual(d(.5,2,calibrated=False).state, State.INSUFFICIENT)

    def test_contract(self):
        with self.assertRaises(ValueError):
            self.b.decide([(1,1,.5),(1,2,.5)],1,1)
        with self.assertRaises(ValueError):
            self.b.decide([(1,-1,.5)],1,1)
        with self.assertRaises(ValueError):
            self.b.decide([(1,1,.5)],1,1,Policy(3,1,0,1))
        self.assertEqual(self.b.decide([(1,1,.5)],1,1).state,State.AMBIGUOUS)
        self.assertEqual(self.b.decide([(1,1,.5),(2,2,.3)],2,1).state,State.CONFLICT)
        self.assertEqual(self.b.decide([(1,1,.5),(2,2,.3)],1,0).action,Action.REJECT)

if __name__ == '__main__': unittest.main()
