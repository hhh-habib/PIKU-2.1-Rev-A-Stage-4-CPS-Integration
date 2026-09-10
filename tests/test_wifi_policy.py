from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]
CONFIG = (ROOT / "include" / "WiFiConfig.h").read_text(encoding="utf-8")
HEADER = (ROOT / "include" / "WebDashboard.h").read_text(encoding="utf-8")
SOURCE = (ROOT / "src" / "WebDashboard.cpp").read_text(encoding="utf-8")
MAIN = (ROOT / "src" / "main.cpp").read_text(encoding="utf-8")


def section(start: str, end: str) -> str:
    return SOURCE.split(start, 1)[1].split(end, 1)[0]


class WiFiPolicyStaticTests(unittest.TestCase):
    def test_no_lkg_boot_is_ap_only_without_compiled_fallback(self):
        startup = section("void WebDashboard::begin(", "void WebDashboard::loop(")
        load = section(
            "void WebDashboard::loadSavedStaCredentials()",
            "void WebDashboard::persistCandidateAsLkg()",
        )
        self.assertIn("#define PIKU_HOME_WIFI_SSID nullptr", CONFIG)
        self.assertIn("#define PIKU_HOME_WIFI_PASSWORD nullptr", CONFIG)
        self.assertNotIn("WiFiConfig::HOME_WIFI_SSID", MAIN)
        self.assertIn('getBool("validated", false)', load)
        self.assertIn("_staConfigured = _hasValidatedLkg", load)
        self.assertIn("WiFi.mode(_hasValidatedLkg ? WIFI_AP_STA : WIFI_AP)", startup)
        self.assertIn("WiFi.setAutoReconnect(false)", startup)

    def test_validated_lkg_boots_ap_sta_and_reconnects_cooperatively(self):
        update = section("void WebDashboard::updateWiFi()", "void WebDashboard::refreshWiFiTelemetry(")
        self.assertIn("if (!_hasValidatedLkg)", update)
        self.assertIn("RobotConfig::WIFI_STA_RETRY_MS", update)
        self.assertLess(
            update.index("if (!_hasValidatedLkg)"),
            update.index("RobotConfig::WIFI_STA_RETRY_MS"),
        )

    def test_legacy_profile_is_static_and_other_profiles_use_dhcp(self):
        association = section(
            "void WebDashboard::beginStaAssociation()",
            "void WebDashboard::updateMdns(",
        )
        self.assertIn("_staSsid == WiFiConfig::COORDINATOR_SSID", association)
        self.assertIn("WiFiConfig::COORDINATOR_STA_IP", association)
        self.assertIn("WiFi.config(IPAddress(), IPAddress(), IPAddress())", association)

    def test_forget_erases_lkg_candidate_and_returns_to_ap(self):
        forget = section(
            "void WebDashboard::clearStaCredentials()",
            "void WebDashboard::updateWiFi()",
        )
        ap_only = section(
            "void WebDashboard::enterSoftApOnly()",
            "void WebDashboard::clearStaCredentials()",
        )
        self.assertIn('_preferences.remove("validated")', forget)
        self.assertIn("_hasValidatedLkg = false", forget)
        self.assertIn("enterSoftApOnly()", forget)
        self.assertIn("_candidatePending = false", ap_only)
        self.assertIn("WiFi.disconnect(false, true)", ap_only)
        self.assertIn("WiFi.mode(WIFI_AP)", ap_only)

    def test_candidate_requires_stability_before_lkg_commit(self):
        update = section("void WebDashboard::updateWiFi()", "void WebDashboard::refreshWiFiTelemetry(")
        persist = section(
            "void WebDashboard::persistCandidateAsLkg()",
            "void WebDashboard::handleCandidateFailure(",
        )
        self.assertIn("WiFiConfig::STA_STABILITY_CONFIRM_MS", update)
        self.assertIn("persistCandidateAsLkg()", update)
        self.assertIn('_preferences.putBool("validated", true)', persist)

    def test_bad_candidate_without_lkg_falls_back_to_ap_only(self):
        failure = section(
            "void WebDashboard::handleCandidateFailure(",
            "void WebDashboard::enterSoftApOnly()",
        )
        self.assertIn("if (_hasValidatedLkg)", failure)
        self.assertIn("enterSoftApOnly()", failure)

    def test_bad_candidate_with_lkg_restores_previous_profile(self):
        failure = section(
            "void WebDashboard::handleCandidateFailure(",
            "void WebDashboard::enterSoftApOnly()",
        )
        self.assertIn("_staSsid = _lkgSsid", failure)
        self.assertIn("_staPassword = _lkgPassword", failure)
        self.assertIn("beginStaAssociation()", failure)

    def test_softap_is_retained_during_explicit_sta_work(self):
        self.assertNotIn("WIFI_STA)", SOURCE)
        self.assertIn("WIFI_AP_STA", SOURCE)
        self.assertIn("WIFI_AP", SOURCE)


if __name__ == "__main__":
    unittest.main()
