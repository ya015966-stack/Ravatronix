from pathlib import Path
import unittest


SKETCH = Path("firmware/esp32_s3/camera_wifi_ap/camera_wifi_ap.ino")


class CameraWifiQuarantineTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.source = SKETCH.read_text(encoding="utf-8")

    def test_build_is_blocked_without_explicit_development_opt_in(self):
        self.assertIn("#ifndef RAVA_ENABLE_INSECURE_CAMERA_AP", self.source)
        self.assertIn("#error", self.source)
        self.assertIn("#ifdef RAVA_PRODUCTION_BUILD", self.source)

    def test_ap_password_must_be_supplied_at_build_time(self):
        self.assertIn("#ifndef RAVA_CAMERA_AP_PASSWORD", self.source)
        self.assertNotIn('"RavaCam2026"', self.source)

    def test_password_is_never_written_to_serial(self):
        self.assertNotIn('Serial.printf("[RAVA] Password:', self.source)
        self.assertNotIn('Serial.println(AP_PASSWORD)', self.source)
        self.assertNotIn('Serial.printf("[RAVA] Password:', self.source)

    def test_wildcard_cors_is_not_enabled(self):
        self.assertNotIn('"Access-Control-Allow-Origin", "*"', self.source)

    def test_sketch_labels_itself_as_development_only(self):
        self.assertIn("DEVELOPMENT ONLY", self.source)
        self.assertIn("NOT FOR UNTRUSTED NETWORKS", self.source)

    def test_partial_http_server_registration_is_rolled_back(self):
        self.assertIn("httpd_stop(camera_httpd)", self.source)
        self.assertIn("index_result != ESP_OK", self.source)


if __name__ == "__main__":
    unittest.main()
