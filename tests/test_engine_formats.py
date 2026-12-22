#!/usr/bin/env python3
import unittest

from tools.validate_engine_assets import self_test


class EngineFormatTests(unittest.TestCase):
    def test_binary_contracts(self):
        self_test()


if __name__ == "__main__":
    unittest.main()
