from collections import Counter
from pathlib import Path
import re
import subprocess
import unittest


ROOT = Path(__file__).resolve().parents[1]
ASSETS = (ROOT / "src" / "WebDashboardAssets.cpp").read_text(encoding="utf-8")
WEB = (ROOT / "src" / "WebDashboard.cpp").read_text(encoding="utf-8")
MAIN = (ROOT / "src" / "main.cpp").read_text(encoding="utf-8")
ROBOT_CONFIG = (ROOT / "include" / "RobotConfig.h").read_text(encoding="utf-8")
PIN_CONFIG = (ROOT / "include" / "PinConfig.h").read_text(encoding="utf-8")
RADIO_TYPES = (ROOT / "include" / "RadioTypes.h").read_text(encoding="utf-8")
RADIO = (ROOT / "src" / "RadioManager.cpp").read_text(encoding="utf-8")
SAFETY = (ROOT / "src" / "SafetyManager.cpp").read_text(encoding="utf-8")


def raw_asset(symbol: str, delimiter: str) -> str:
    match = re.search(
        rf'const char {symbol}\[\] PROGMEM = R"{delimiter}\(\n(.*?)\n\){delimiter}";',
        ASSETS,
        re.DOTALL,
    )
    if not match:
        raise AssertionError(f"Unable to extract {symbol}")
    return match.group(1)


HTML = raw_asset("DASHBOARD_HTML", "html")
JS = raw_asset("DASHBOARD_JS", "js")


class DashboardCompatibilityTests(unittest.TestCase):
    def test_embedded_javascript_parses_in_deno(self):
        result = subprocess.run(
            [
                "deno",
                "eval",
                "new Function(await new Response(Deno.stdin.readable).text());",
            ],
            input=JS,
            text=True,
            capture_output=True,
            check=False,
        )
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_dashboard_ids_bindings_and_inline_handlers_resolve(self):
        ids = re.findall(r'\bid="([^"]+)"', HTML)
        duplicates = sorted(key for key, count in Counter(ids).items() if count > 1)
        self.assertEqual(duplicates, [])

        bindings = set(re.findall(r'\bdata-bind="([^"]+)"', HTML))
        bound_targets = set(re.findall(r"setBound\('([^']+)'", JS))
        # Frozen aliases are deliberately null-safe in setBound() and retained
        # for compatibility with older dashboard markup.
        legacy_null_safe_bindings = {
            "alarmSoundState",
            "flameState",
            "gasStatus",
            "humidity",
            "irState",
            "temperature",
        }
        self.assertEqual(
            sorted(bound_targets - bindings - legacy_null_safe_bindings),
            [],
        )

        handlers = set(re.findall(r'\bon(?:click|change)="([A-Za-z_$][\w$]*)\(', HTML))
        definitions = set(re.findall(r'\bfunction\s+([A-Za-z_$][\w$]*)\s*\(', JS))
        self.assertEqual(sorted(handlers - definitions), [])

    def test_all_preserved_routes_are_registered(self):
        expected = {
            "/",
            "/dashboard.css",
            "/dashboard.js",
            "/data",
            "/ping",
            "/mode",
            "/turn-mode",
            "/speed",
            "/cmd",
            "/sensor-head",
            "/alarm/enable",
            "/alarm/mute",
            "/alarm/test",
            "/wifi/scan",
            "/wifi/connect",
            "/wifi/forget",
            "/mode/auto",
            "/mode/manual",
            "/control/forward",
            "/control/backward",
            "/control/left",
            "/control/right",
            "/control/stop",
        }
        registered = set(re.findall(r'_server\.on\("([^"]+)"', WEB))
        self.assertEqual(sorted(expected - registered), [])
        self.assertIn("/wifi/reconnect", registered)

    def test_baseline_data_keys_are_preserved(self):
        baseline = subprocess.run(
            ["git", "show", "HEAD:src/WebDashboard.cpp"],
            cwd=ROOT,
            text=True,
            capture_output=True,
            check=True,
        ).stdout
        key_pattern = re.compile(r'"([A-Za-z0-9_]+)\"\s*:')
        def emitted_json_keys(source: str) -> set[str]:
            escaped_quote = chr(92) + chr(34)
            parts = source.split(escaped_quote)
            return {
                part
                for index, part in enumerate(parts[:-1])
                if re.fullmatch(r'[A-Za-z0-9_]+', part)
                and parts[index + 1].lstrip().startswith(':')
            }

        baseline_keys = emitted_json_keys(baseline)
        current_keys = emitted_json_keys(WEB)
        self.assertGreaterEqual(len(baseline_keys), 100)
        self.assertEqual(sorted(baseline_keys - current_keys), [])


class ControlAndRadioInvariantTests(unittest.TestCase):
    def test_physically_confirmed_ir_mapping_and_safety_inputs_remain_frozen(self):
        self.assertRegex(PIN_CONFIG, r"LEFT_IR_PIN\s*=\s*7")
        self.assertRegex(PIN_CONFIG, r"RIGHT_IR_PIN\s*=\s*8")
        self.assertIn('return "LEFT_IR_OBSTACLE"', SAFETY)
        self.assertIn('return "RIGHT_IR_OBSTACLE"', SAFETY)

    def test_navigation_scan_rotation_and_recovery_constants_remain_frozen(self):
        expected_constants = {
            r"LEFT_SCAN\s*=\s*170": "left scan angle",
            r"CENTER_SCAN\s*=\s*90": "center scan angle",
            r"RIGHT_SCAN\s*=\s*10": "right scan angle",
            r"AUTO_SCAN_SAMPLES_PER_DIRECTION\s*=\s*3": "scan sample count",
            r"AUTO_AVOIDANCE_TURN_TARGET_DEG\s*=\s*35\.0f": "relative turn target",
            r"AUTO_ENVIRONMENT_CLEAR_MS\s*=\s*2000": "hazard-clear interval",
        }
        for pattern, description in expected_constants.items():
            with self.subTest(description=description):
                self.assertRegex(ROBOT_CONFIG, pattern)

    def test_manual_and_radio_movement_leases_remain_750_ms(self):
        self.assertRegex(
            ROBOT_CONFIG,
            r"NRF_REMOTE_COMMAND_TIMEOUT_MS\s*=\s*750",
        )
        self.assertRegex(
            ROBOT_CONFIG,
            r"MANUAL_COMMAND_TIMEOUT_MS\s*=\s*750",
        )

    def test_stop_and_stale_sequence_guards_remain_present(self):
        self.assertIn('command == "STOP" || _data.controlMode == "MANUAL"', WEB)
        self.assertIn("sequence <= _lastCommandSequence", WEB)
        self.assertIn('if (command != "STOP")', WEB)
        self.assertIn("Apply the operator's fail-safe STOP before sensor", MAIN)

    def test_nrf_packet_layout_and_stop_priority_remain_present(self):
        self.assertIn("static_assert(sizeof(RadioPacket) == 12", RADIO_TYPES)
        self.assertIn("offsetof(RadioPacket, sequence) == 4", RADIO_TYPES)
        self.assertIn("offsetof(RadioPacket, payload0) == 6", RADIO_TYPES)
        self.assertIn("offsetof(RadioPacket, uptimeMs) == 8", RADIO_TYPES)
        self.assertIn("STOP remains fail-safe", RADIO)
        self.assertIn("Once STOP is present in this RX batch", RADIO)


if __name__ == "__main__":
    unittest.main()
