import json,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).parents[2]
class E1E2ObserverIntegrationTest(unittest.TestCase):
 def run_preflight(self,enabled):
  with tempfile.TemporaryDirectory() as d:
   out=Path(d)/"episode";cmd=["bash",str(ROOT/"scripts/e2/run_e2_experiment.sh"),"--preflight","--algorithm-id","ORIGINAL_MRTSP","--episode-id","synthetic-observer","--output",str(out),"--configuration",str(ROOT/"scripts/e2/e2_pilot_configuration.json")]
   if enabled:cmd.append("--enable-nav-stall-observer")
   p=subprocess.run(cmd,cwd=ROOT,capture_output=True,text=True);self.assertEqual(p.returncode,0,p.stderr);return json.loads((out/"episode_request.json").read_text())
 def test_default_disabled_preserves_preflight(self):self.assertFalse(self.run_preflight(False)["nav_stall_observer_enabled"])
 def test_explicit_enable_is_only_a_declared_preflight_option(self):self.assertTrue(self.run_preflight(True)["nav_stall_observer_enabled"])
 def test_invalid_observer_config_is_rejected(self):
  with tempfile.TemporaryDirectory() as d:
   bad=Path(d)/"bad.json"; bad.write_text('{"schema":"bad"}')
   out=Path(d)/"episode"; cmd=["bash",str(ROOT/"scripts/e2/run_e2_experiment.sh"),"--preflight","--algorithm-id","ORIGINAL_MRTSP","--episode-id","bad-config","--output",str(out),"--configuration",str(ROOT/"scripts/e2/e2_pilot_configuration.json"),"--enable-nav-stall-observer","--nav-stall-observer-config",str(bad)]
   p=subprocess.run(cmd,cwd=ROOT,capture_output=True,text=True); self.assertNotEqual(p.returncode,0); self.assertIn("CONFIG_INVALID",p.stderr+p.stdout)
if __name__=="__main__":unittest.main()
