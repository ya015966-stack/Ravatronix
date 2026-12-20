from pathlib import Path
import unittest


SKETCH = Path("firmware/esp32_s3/camera_wifi_ap_sta/camera_wifi_ap_sta.ino")


class CameraApstaQuarantineTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.source = SKETCH.read_text(encoding="utf-8")

    def test_build_requires_explicit_development_opt_in(self):
        self.assertIn("#ifndef RAVA_ENABLE_INSECURE_CAMERA_APSTA", self.source)
        self.assertIn("#ifdef RAVA_PRODUCTION_BUILD", self.source)

    def test_ap_password_is_not_hardcoded(self):
        self.assertIn("#ifndef RAVA_CAMERA_AP_PASSWORD", self.source)
        self.assertNotIn('"RavaCam2026"', self.source)

    def test_wildcard_cors_is_removed(self):
        self.assertNotIn('"Access-Control-Allow-Origin", "*"', self.source)

    def test_partial_server_registration_is_rolled_back(self):
        self.assertIn("httpd_stop(camera_httpd)", self.source)
        self.assertIn("httpd_register_uri_handler(camera_httpd, &route)", self.source)


if __name__ == "__main__":
    unittest.main()
