import ast
import re
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def _c_char_literals(source):
    match = re.search(
        r"static const char GLYPH_TO_CHAR\\[\\] = \\{(.*?)\\};",
        source,
        re.DOTALL,
    )
    if not match:
        raise AssertionError("GLYPH_TO_CHAR table not found in engine/source/main.c")
    tokens = re.findall(r"'(?:\\\\x[0-9A-Fa-f]{2}|\\\\.|[^'\\\\])'", match.group(1))
    return [ast.literal_eval(token) for token in tokens]


def _text_charset(source):
    match = re.search(r'allowed = set\\(("(?:\\\\.|[^"\\\\])*")\\)', source)
    if not match:
        raise AssertionError("text converter allowed-character set not found")
    return set(ast.literal_eval(match.group(1)))


class SnesGlyphCoverageTests(unittest.TestCase):
    def test_every_converter_character_has_a_runtime_glyph(self):
        main_source = (ROOT / "engine" / "source" / "main.c").read_text(encoding="utf-8")
        converter_source = (ROOT / "tools" / "snes_convert.py").read_text(encoding="utf-8")

        glyphs = _c_char_literals(main_source)
        required = _text_charset(converter_source)
        # Runtime build_char_map() maps duplicate characters to their last
        # glyph index, so mirror that exact behavior here.
        char_to_glyph = {char: index for index, char in enumerate(glyphs)}

        self.assertEqual(len(glyphs), 80, "LFT2/runtime glyph table size changed")
        self.assertEqual(char_to_glyph.get("?"), 47, "runtime fallback glyph changed")
        self.assertTrue(
            required.issubset(char_to_glyph),
            "converter accepts characters absent from the runtime font map: "
            + repr(sorted(required - char_to_glyph.keys())),
        )
        self.assertTrue(
            all(index < len(glyphs) for index in char_to_glyph.values()),
            "runtime character map references a glyph outside the LFT2 table",
        )


if __name__ == "__main__":
    unittest.main()
