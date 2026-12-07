# SPDX-FileCopyrightText: Michael Popoloski
# SPDX-License-Identifier: MIT
import copy
import importlib.util
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[3]
SPEC = importlib.util.spec_from_file_location("slcu_schema_gen", ROOT / "scripts/slcu_schema_gen.py")
generator = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(generator)


class SchemaTests(unittest.TestCase):
    def setUp(self):
        self.schema = json.loads((ROOT / "scripts/slcu-schema.json").read_text())

    def test_scope_requires_symbol_payload(self):
        self.schema["records"][0]["scope"] = True
        with self.assertRaises(ValueError):
            generator.generate(self.schema)

    def test_scope_classification_requires_boolean(self):
        record = next(r for r in self.schema["records"] if r["name"] == "CompilationUnit")
        record["scope"] = 1
        with self.assertRaises(ValueError):
            generator.generate(self.schema)

    def test_symbol_common_prefix_is_fixed(self):
        for variant in ("offset", "width", "count", "duplicate"):
            schema = copy.deepcopy(self.schema)
            record = next(r for r in schema["records"] if r["name"] == "CompilationUnit")
            fields = record["fields"]
            if variant == "offset":
                fields.insert(0, {"name": "extra", "type": "u64"})
            elif variant == "width":
                fields[0]["type"] = "u32"
            elif variant == "count":
                fields[1]["count"] = 8
            else:
                duplicate = copy.deepcopy(fields[1])
                duplicate["name"] = "otherCommon"
                fields.append(duplicate)
            with self.subTest(variant=variant), self.assertRaises(ValueError):
                generator.generate(schema)

    def test_deterministic_order(self):
        expected = generator.generate(self.schema)
        self.schema["records"].reverse()
        self.assertEqual(generator.generate(self.schema), expected)

    def test_expression_classification(self):
        header, _ = generator.generate(self.schema)
        self.assertIn("isExpressionRecordKind", header)
        for variant in ("offset", "width", "count", "duplicate", "symbol", "scope", "section"):
            schema = copy.deepcopy(self.schema)
            record = next(r for r in schema["records"] if r["name"] == "IntegerLiteral")
            fields = record["fields"]
            if variant == "offset":
                fields.insert(0, {"name": "extra", "type": "u64"})
            elif variant == "width":
                fields[0]["type"] = "u32"
            elif variant == "count":
                fields[1]["count"] = 8
            elif variant in ("duplicate", "symbol"):
                extra = copy.deepcopy(fields[1])
                extra["name"] = "extra"
                if variant == "symbol":
                    extra["payload"] = "CommonSymbol"
                fields.append(extra)
            elif variant == "scope":
                record["scope"] = True
            else:
                record["section"] = 9
            with self.subTest(variant=variant), self.assertRaises(ValueError):
                generator.generate(schema)

    def test_pattern_classification(self):
        header, _ = generator.generate(self.schema)
        self.assertIn("isPatternRecordKind", header)
        for variant in ("offset", "width", "count", "duplicate", "symbol", "expression", "scope", "section"):
            schema = copy.deepcopy(self.schema)
            record = next(r for r in schema["records"] if r["name"] == "WildcardPattern")
            fields = record["fields"]
            if variant == "offset":
                fields.insert(0, {"name": "extra", "type": "u64"})
            elif variant == "width":
                fields[0]["type"] = "u32"
            elif variant == "count":
                fields[1]["count"] = 8
            elif variant in ("duplicate", "symbol", "expression"):
                extra = copy.deepcopy(fields[1])
                extra["name"] = "extra"
                if variant == "symbol":
                    extra["payload"] = "CommonSymbol"
                elif variant == "expression":
                    extra["payload"] = "CommonExpression"
                fields.append(extra)
            elif variant == "scope":
                record["scope"] = True
            else:
                record["section"] = 9
            with self.subTest(variant=variant), self.assertRaises(ValueError):
                generator.generate(schema)

    def test_fields_change_digest(self):
        expected = generator.generate(self.schema)
        self.schema["records"][1]["fields"][2]["value"] = 2
        self.assertNotEqual(generator.generate(self.schema)[0], expected[0])

    def test_nested_payload_changes_digest(self):
        expected = generator.generate(self.schema)
        self.schema["payloads"]["ParserMetadata"][0]["constraint"] = "different flags"
        self.assertNotEqual(generator.generate(self.schema)[0], expected[0])

    def test_nested_payload_rejects_bad_count(self):
        self.schema["payloads"]["ParserMetadata"][4]["count"] = "missing"
        with self.assertRaises(ValueError):
            generator.generate(self.schema)

    def test_nested_payload_rejects_bad_domain(self):
        self.schema["payloads"]["ParserMetadata"][2]["domain"] = "None"
        with self.assertRaises(ValueError):
            generator.generate(self.schema)

    def test_nested_payload_rejects_unknown_payload(self):
        self.schema["payloads"]["LexerOptions"][-1]["payload"] = "Missing"
        with self.assertRaises(ValueError):
            generator.generate(self.schema)

    def test_nested_payload_rejects_unknown_repeat(self):
        self.schema["payloads"]["LexerOptions"][-1]["repeat"] = "missing"
        with self.assertRaises(ValueError):
            generator.generate(self.schema)

    def test_conditional_payload_rejects_unknown_flag(self):
        self.schema["records"][-1]["fields"][-1]["condition"] = "missing & 4"
        with self.assertRaises(ValueError):
            generator.generate(self.schema)

    def test_duplicate_kind(self):
        record = copy.deepcopy(self.schema["records"][0])
        record["name"] = "Other"
        self.schema["records"].append(record)
        with self.assertRaises(ValueError):
            generator.generate(self.schema)

    def test_enum_codes_change_digest(self):
        expected = generator.generate(self.schema)[0]
        self.schema["enums"]["TokenKind"]["values"]["Unknown"] = 10000
        self.assertNotEqual(generator.generate(self.schema)[0], expected)
        self.assertIn("case parsing::TokenKind::Unknown: return 10000;",
                      generator.generate_enums(self.schema))

    def test_enum_order_does_not_change_output(self):
        expected = generator.generate_enums(self.schema)
        enum = self.schema["enums"]["TokenKind"]
        enum["values"] = dict(reversed(list(enum["values"].items())))
        self.assertEqual(generator.generate_enums(self.schema), expected)

    def test_invalid_enum_codes(self):
        for code in (0, -1, 2**32, True, 1.5, "1"):
            with self.subTest(code=code):
                schema = copy.deepcopy(self.schema)
                schema["enums"]["TokenKind"]["values"]["Unknown"] = code
                with self.assertRaises(ValueError):
                    generator.generate(schema)

    def test_duplicate_enum_codes(self):
        values = self.schema["enums"]["TokenKind"]["values"]
        values["Unknown"] = values["Identifier"]
        with self.assertRaises(ValueError):
            generator.generate(self.schema)

    def test_invalid_enum_declarations(self):
        for field, value in (("cppType", "parsing::TokenKind;"),
                             ("header", "../private.h"), ("values", {})):
            with self.subTest(field=field):
                schema = copy.deepcopy(self.schema)
                schema["enums"]["TokenKind"][field] = value
                with self.assertRaises(ValueError):
                    generator.generate(schema)

    def test_invalid_length_reference(self):
        self.schema["records"][0]["fields"][1]["count"] = "missing"
        with self.assertRaises(ValueError):
            generator.generate(self.schema)

    def test_wrong_domain(self):
        self.schema["records"][0]["domain"] = "Object"
        with self.assertRaises(ValueError):
            generator.generate(self.schema)

    def test_invalid_section(self):
        self.schema["records"][0]["section"] = 14
        with self.assertRaises(ValueError):
            generator.generate(self.schema)


    def test_structure_changes_digest(self):
        expected = generator.generate(self.schema)
        self.schema["structures"]["SourceLineDirective"][-2]["constraint"] = "0..1"
        self.assertNotEqual(generator.generate(self.schema)[0], expected[0])

    def test_unknown_structure(self):
        self.schema["records"][3]["fields"][11]["type"] = "Unknown[]"
        with self.assertRaises(ValueError):
            generator.generate(self.schema)

    def test_recursive_structure(self):
        self.schema["structures"]["SourceLineDirective"][0]["type"] = "SourceLineDirective"
        with self.assertRaises(ValueError):
            generator.generate(self.schema)

    def test_variable_structure_bytes(self):
        self.schema["structures"]["SourceLineDirective"][-1]["count"] = "lineInFile"
        with self.assertRaises(ValueError):
            generator.generate(self.schema)

    def test_invalid_reference_domain(self):
        self.schema["structures"]["SourceLineDirective"][0]["domain"] = "Symbol"
        with self.assertRaises(ValueError):
            generator.generate(self.schema)

    def test_non_integer_array_count(self):
        self.schema["records"][0]["fields"][0]["type"] = "bool"
        with self.assertRaises(ValueError):
            generator.generate(self.schema)


if __name__ == "__main__":
    unittest.main()
