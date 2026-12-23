"""Regression test: DS Settings::LauncherLines preserves custom folder and launcher keys."""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


class LauncherLinesTest(unittest.TestCase):
    def test_preserves_custom_folders_and_launcher_settings(self):
        src = (ROOT / "frontend/main.cpp").read_text(encoding="utf-8")
        m = re.search(
            r"static std::string LauncherLines\(const std::string& path\)\s*\{.*?static const char\* const keys\[\]\s*=\s*\{(.*?)\};",
            src,
            re.S,
        )
        self.assertIsNotNone(m, "LauncherLines keys array not found in frontend/main.cpp")
        keys = set(re.findall(r'"([^"]+)"', m.group(1)))
        for required in (
            "cheats_folder",
            "states_folder",
            "settings_folder",
            "folders_layout",
            "folders_moved",
            "more_roms",
            "list_row_desc",
            "list_season",
            "list_show_missing",
            "list_snow",
            "extra_library_history",
            "extra_second_artwork",
            "steam_account",
            "steam_shortcuts",
        ):
            self.assertIn(required, keys, f"Missing launcher key in Settings::LauncherLines: {required}")


if __name__ == "__main__":
    unittest.main()
