import unittest
from compare import *

class TestReview(unittest.TestCase):
    def test_anchor(self):
        self.assertEqual(longest([(0,0),(.04,0),(.08,0)],.05),2)
        self.assertEqual(longest([(0,0),(.05,0),(.06,0)],.05),2)

    def test_clock(self):
        obs=[(t,None,v,w) for t,v,w in [(0,.1,0),(.1,.1,0),(.2,0,.4),(.3,0,0),(.4,0,0),(.5,0,0),(.9,0,0)]]
        d=partition(obs,.05,.8,[(0,.4)],.05)
        for k,v in dict(move=.15,turn=.1,still_active=.1,still_gap=.1,unknown=.3).items():
            self.assertAlmostEqual(d[k],v)
        with self.assertRaises(AssertionError):partition(obs,-1,.8,[],.05)

    def test_revisit(self):
        path=[(0,(x,0)) for x in [1.,.75,.5,.25,0.,.25,.5,.75,1.]]
        self.assertAlmostEqual(revisit(path,4,8),.5)
        self.assertEqual(revisit(path,0,4),0)

    def test_pair(self):
        t=read('timing')
        self.assertEqual(len(t),10)
        self.assertAlmostEqual(st.median(num(x,'total') for x in t),18.795)
        for r in t:
            self.assertAlmostEqual(sum(num(r,k) for k in 'move turn still_active still_gap unknown ret'.split()),num(r,'total'))
        self.assertEqual(len(read('internal')),17)

    def test_chain(self):
        g=read('dispatch')
        self.assertEqual(len(g),len({x['uuid'] for x in g}))
        self.assertEqual(len(g),631)
        f=read('failures')
        self.assertEqual((len(f),add(f,'np'),add(f,'eligible_next'),add(f,'same')),(6,139,134,131))
        v=read('velocity')
        self.assertEqual(len(v),131)
        self.assertTrue(all(num(x,'collision_input_n')>0 and num(x,'actual_m')<.05 for x in v))

    def test_overlap(self):
        d=read('deviations')
        self.assertEqual(Counter((x['method'],x['direction'],x['above_min']) for x in d),
            {('J','0','1'):15,('J','1','1'):3,('J','1','0'):1,('D','0','1'):14})
if __name__=='__main__':unittest.main()
