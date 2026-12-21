#!/usr/bin/env python3
"""Validate the ScalePrinter source localization catalog without generated files."""
from __future__ import annotations

import json
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CATALOG = ROOT / "localization" / "scaleprinter.json"
KEY_RE = re.compile(r"^scaleprinter(?:\\.[a-z][a-z0-9_]*)+$")
PLACEHOLDER_RE = re.compile(r"\\{([a-zA-Z_][a-zA-Z0-9_]*)\\}")


class ScalePrinterLocalizationCatalogTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = json.loads(CATALOG.read_text(encoding="utf-8"))

    def test_schema_and_locale_contract(self):
        self.assertEqual(self.data.get("schema_version"), 1)
        self.assertEqual(self.data.get("namespace"), "scaleprinter")
        self.assertEqual(self.data.get("locales"), ["en", "uk", "ru"])
        self.assertIsInstance(self.data.get("messages"), dict)
        self.assertTrue(self.data["messages"])

    def test_keys_are_unique_and_in_namespace(self):
        messages = self.data["messages"]
        self.assertEqual(len(messages), len(set(messages)))
        for key in messages:
            self.assertRegex(key, KEY_RE)

    def test_all_locales_are_nonempty_and_placeholders_match(self):
        for key, translations in self.data["messages"].items():
            with self.subTest(key=key):
                self.assertEqual(set(translations), {"en", "uk", "ru"})
                for locale, value in translations.items():
                    self.assertIsInstance(value, str)
                    self.assertTrue(value.strip(), f"{key}: empty {locale}")
                    self.assertNotIn("\\x00", value)
                expected = sorted(PLACEHOLDER_RE.findall(translations["en"]))
                for locale in ("uk", "ru"):
                    self.assertEqual(
                        sorted(PLACEHOLDER_RE.findall(translations[locale])),
                        expected,
                        f"{key}: placeholder mismatch for {locale}",
                    )


if __name__ == "__main__":
    unittest.main()
