"""Synthetic graph tests and checks against the frozen formal cohort."""
import unittest
from analyze import OUT, exact, matrix, csv, math, Counter, st

def rows(name):
    with (OUT/(name+'.csv')).open() as f:
        return list(csv.DictReader(f))

class Audit(unittest.TestCase):
    def test_directed(self):
        g={(0,1):1,(0,2):2,(1,2):8,(2,1):1}
        self.assertEqual(exact(g,2,2),(2,{1:9,2:3}))
        g[1,2]=2
        self.assertEqual(exact(g,2,2),(2,{1:3,2:3}))
        g[1,2]=g[2,1]=math.inf
        self.assertEqual(exact(g,2,2),(1,{1:1,2:2}))
        g[0,1]=g[0,2]=math.inf
        self.assertEqual(exact(g,2,2),(0,{}))
        del g[1,2]
        with self.assertRaises(KeyError):exact(g,2,2)

    def test_missing_relation(self):
        d=dict(candidate_count=1,resolved_relation_count=0,query_trace=[])
        self.assertEqual(matrix(d),{})
        d.update(resolved_relation_count=1,query_trace=[dict(submitted=True,cost_after_status='NOT_EVALUATED')],
                 query_diagnostics=[dict(status_name='NO_VALID_PATH',action_terminal_confirmed=True,planner_error_code=0)])
        with self.assertRaises(AssertionError):matrix(d)

    def test_cohort(self):
        e=rows('episodes')
        self.assertEqual(sorted(int(x['slot']) for x in e),list(range(1,61)))
        self.assertEqual(Counter(x['status'] for x in e),dict(SUCCESS=53,GLOBAL_BUDGET=5,TIME_LIMIT_REACHED=1,HOLD=1))
        self.assertEqual([x['id'] for x in e if x['status']=='HOLD'],['635034'])
        self.assertEqual(sum(bool(x['first80_s']) for x in e),36)
        for x in e:
            self.assertEqual(bool(x['coverage']),x['qualified']=='1')
            self.assertEqual(bool(x['total_time_s']),x['status']=='SUCCESS')
        self.assertEqual(sum(int(x['queries']) for x in rows('decisions')),7687)

    def test_pairs(self):
        p=rows('pairs')
        self.assertEqual(len(p),72)
        for r in p:
            self.assertEqual(bool(r['explore_distance_m']),r['status_left']==r['status_right']=='SUCCESS')
        for k,n,v in [('J-O',10,1.8404651),('J-P',8,3.1737402)]:
            vals=[float(r['explore_distance_m']) for r in p if r['pair']==k and r['explore_distance_m']]
            self.assertEqual(len(vals),n)
            self.assertAlmostEqual(st.median(vals),v,places=6)
            self.assertEqual(sum(x<0 for x in vals),2)

if __name__=='__main__':
    unittest.main()
