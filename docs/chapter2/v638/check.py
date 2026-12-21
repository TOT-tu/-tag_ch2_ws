from replay import *
import unittest

def table(name):return read('v638',name)
class Audit(unittest.TestCase):
    def test_ttl_radius_capacity(self):
        m=remember([],0,(0,0),.1,30)
        self.assertEqual(remember(m,3,(.1,0),.1,30),[(3,(.1,0))])
        self.assertEqual(len(remember(m,29,(.11,0),.1,30)),2)
        self.assertEqual(len(remember(m,30,(.11,0),.1,30)),1)
        for i in range(1,7):m=remember(m,i,(i,0),.1,30)
        self.assertEqual([t for t,x in m],[3,4,5,6])
    def test_remove_interior(self):
        E={(0,1):1,(0,2):2,(1,2):1,(2,1):1}
        self.assertEqual(path_costs(E,[1,2]),(2,{1:2,2:3}))
        self.assertEqual(path_costs(E,[2]),(1,{2:2}))
        self.assertEqual(path_costs(E,[]),(0,{}))
        E[0,2]=math.inf
        self.assertEqual(path_costs(E,[2]),(0,{}))
        del E[0,2]
        with self.assertRaises(KeyError):path_costs(E,[2])
    def test_guard(self):
        C={1:10,2:11};c={1:-.75,2:0};a={1:2,2:0};L={(0,1):2,(0,2):2}
        self.assertEqual(choose(C,c,a,L,'J'),1)
        self.assertEqual(choose(C,c,a,L,'guard'),2)
        C[2]=11.01
        self.assertEqual(choose(C,c,a,L,'guard'),1)
        self.assertIsNone(choose({},c,a,L,'guard'))
    def test_alternatives(self):
        a=[x for x in table('memory') if x['radius']=='0.05' and x['ttl']=='15']
        self.assertEqual(len(a),59)
        good=[x for x in a if x['status']=='SUCCESS']
        self.assertEqual(len(good),53)
        self.assertEqual(sum(int(x['active']) for x in good),2)
        self.assertEqual(sum(int(x['switch']) for x in good),0)
        self.assertEqual(sum(int(x['empty']) for x in a),0)
        hits=[x for x in table('alternatives') if x['ttl']=='15' and x['hit']=='1']
        self.assertEqual(len(hits),133)
        self.assertEqual(sum(float(x["age"])<5 for x in hits),131)
        self.assertEqual(len(set(x["id"] for x in hits)),6)
        self.assertTrue(all(int(x['feasible']) and float(x['other_dist'])>.1 for x in hits))
    def test_matching(self):
        a=table('scores')
        self.assertEqual(len(a),538)
        self.assertTrue(all(x['match']=='1' for x in a))
        self.assertEqual(sum(x['valid_heading']=='1' for x in a),476)
        self.assertEqual(sum(x['J_reverse']=='1' for x in a),98)
        self.assertEqual(sum(x['guard_reverse']=='1' for x in a),89)
        self.assertEqual(Counter(x['method'] for x in table('turns')),{'J':18,'D':14})
    def test_scene(self):
        a=table('pairs')
        self.assertEqual(len(a),24)
        self.assertEqual(sum(x['status']=='SUCCESS' for x in a),19)
        for x in a:
            if x['status']!='SUCCESS':
                self.assertEqual(x['explore_m'],'')
                continue
            self.assertAlmostEqual(sum(float(x[k]) for k in ['move','turn','still','unknown','ret']),float(x['total']),places=5)
        p=[x for x in a if x['pair']=='P-O' and x['total']]
        self.assertEqual(len(p),9)
        self.assertTrue(all(float(x['gap_sum'])>0 for x in p))
        self.assertAlmostEqual(st.median(float(x['explore_m']) for x in p),1.378822)
if __name__=='__main__':unittest.main()
