import importlib.util
import sys
from pathlib import Path
import unittest


MODULE_PATH = Path(__file__).resolve().parents[2] / "tools" / "esp32sim" / "rava_at_peer.py"
SPEC = importlib.util.spec_from_file_location("rava_at_peer", MODULE_PATH)
MODULE = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = MODULE
SPEC.loader.exec_module(MODULE)


class A7670ScenarioTests(unittest.TestCase):
    def test_sim_not_ready_then_ready_after_two_retries(self):
        scenario = MODULE.A7670Scenario()
        self.assertIn("+CPIN: NOT READY", scenario.response_for("AT+CPIN?"))
        self.assertIn("+CPIN: NOT READY", scenario.response_for("AT+CPIN?"))
        self.assertIn("+CPIN: READY", scenario.response_for("AT+CPIN?"))
        self.assertEqual(scenario.cpin_queries, 3)

    def test_registration_search_then_home_registered(self):
        scenario = MODULE.A7670Scenario()
        self.assertIn("+CEREG: 0,2", scenario.response_for("AT+CEREG?"))
        self.assertIn("+CEREG: 0,2", scenario.response_for("AT+CEREG?"))
        self.assertIn("+CEREG: 0,1", scenario.response_for("AT+CEREG?"))
        self.assertEqual(scenario.cereg_queries, 3)

    def test_read_only_probe_commands(self):
        scenario = MODULE.A7670Scenario()
        self.assertIn("OK", scenario.response_for("AT"))
        self.assertIn("SIMCOM A7670E", scenario.response_for("ATI"))
        self.assertIn("+CSQ: 20,99", scenario.response_for("AT+CSQ"))

    def test_unknown_command_returns_error(self):
        self.assertIn("ERROR", MODULE.A7670Scenario().response_for("AT+UNKNOWN"))


if __name__ == "__main__":
    unittest.main()
