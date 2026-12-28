#!/usr/bin/env python3
"""Validate ScalePrinter catalog schema, uniqueness, namespace and placeholders."""
from __future__ import annotations

import json
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CATALOG = ROOT / "localization" / "scaleprinter.json"
APPLICATION_SOURCE = ROOT / "applications" / "scaleprinter"
SOURCE_SUFFIXES = {".h", ".hpp", ".c", ".cpp", ".ino", ".js"}
TRANSLATION_CALL_RE = re.compile(r'commonLocalizationTranslate\("([^"]+)"\)')
BROWSER_TRANSLATION_CALL_RE = re.compile(r"\btr\(['\"]([a-z][a-z0-9_.]+)['\"]")
KEY_RE = re.compile(r"^scaleprinter(?:\.[a-z][a-z0-9_]*)+$")
PLACEHOLDER_RE = re.compile(r"\{([a-zA-Z_][a-zA-Z0-9_]*)\}")

def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate JSON property: {key}")
        result[key] = value
    return result


class ScalePrinterLocalizationCatalogTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.data = json.loads(
            CATALOG.read_text(encoding="utf-8"),
            object_pairs_hook=unique_object,
        )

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
            with self.subTest(key=key):
                self.assertRegex(key, KEY_RE)

    def test_cpp_translation_calls_have_catalog_coverage(self):
        sources = sorted(
            path for path in APPLICATION_SOURCE.rglob("*")
            if path.is_file() and path.suffix.lower() in SOURCE_SUFFIXES
        )
        self.assertTrue(sources, "no APPLICATION source files found")
        cpp_keys = set()
        browser_keys = set()
        for path in sources:
            source = path.read_text(encoding="utf-8")
            cpp_keys.update(TRANSLATION_CALL_RE.findall(source))
            browser_keys.update(BROWSER_TRANSLATION_CALL_RE.findall(source))

        self.assertTrue(cpp_keys or browser_keys,
                        "no application translation calls found")
        missing = sorted(cpp_keys - set(self.data["messages"]))
        self.assertEqual(missing, [],
                         f"C++ translation calls missing from catalog: {missing}")
        missing_browser = sorted(
            "scaleprinter." + key for key in browser_keys
            if "scaleprinter." + key not in self.data["messages"]
        )
        self.assertEqual(missing_browser, [],
                         f"browser translation calls missing from catalog: {missing_browser}")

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
