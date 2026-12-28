import os, random, unittest
from vmar_image_boundary import Boundary, Policy

@unittest.skipUnless(os.environ.get("VMAR_BOUNDARY_LIB"), "Falta biblioteca C")
class Oracle(unittest.TestCase):
    def test_random_cases(self):
        b=Boundary(os.environ["VMAR_BOUNDARY_LIB"])
        rng=random.Random(20261227)
        for i in range(1000):
            k=rng.randint(1,6); ids=rng.sample(range(1,30),k)
            ds=[0.0 if i%11==0 else rng.uniform(0,4) for _ in ids]
            candidate=rng.choice(ids); radius=rng.choice([0,.5,1,2])
            calibrated=bool(rng.randrange(2)); cautious=bool(rng.randrange(2))
            p=Policy(.8,1.8,.05,.85,cautious)
            result=b.decide(list(zip(ids,ds,[.5]*k)),candidate,radius,p,calibrated)
            order=sorted(zip(ds,ids))
            action,state,accepted,mark,q=2,4,None,False,None
            if calibrated:
                if candidate!=order[0][1]: state=5
                elif radius==0 and order[0][0]>0: action,state=3,3
                else:
                    q=order[0][0]/radius if radius else 0
                    if q>p.reject_radius: action,state=3,3
                    elif (k<2 or order[1][0]==0 or order[0][0]==order[1][0]
                          or order[1][0]-order[0][0]<p.min_separation
                          or order[0][0]/order[1][0]>p.max_ratio):
                        state=2
                    elif q<=p.accept_radius or cautious:
                        action,state,accepted,mark=1,1,candidate,q>p.accept_radius
            self.assertEqual((int(result.action),int(result.state),result.accepted,result.cautious),
                             (action,state,accepted,mark))
            if q is None: self.assertIsNone(result.normalized_distance)
            else: self.assertAlmostEqual(result.normalized_distance,q,places=12)
