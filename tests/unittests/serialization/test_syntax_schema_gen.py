# SPDX-FileCopyrightText: Michael Popoloski
# SPDX-License-Identifier: MIT
import json
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "scripts"))
import slcu_syntax_gen
import syntax_gen


class SyntaxSchemaTests(unittest.TestCase):
    def test_every_registered_syntax_kind_has_native_restore(self):
        _, kinds = syntax_gen.loadalltypes(str(ROOT / "scripts"))
        schema = json.loads((ROOT / "scripts/slcu-schema.json").read_text())
        self.assertEqual(set(kinds), set(schema["enums"]["SyntaxKind"]["values"]) - {"Unknown"})
        generated = slcu_syntax_gen.generate(ROOT / "scripts")
        for kind in kinds:
            self.assertEqual(generated.count(f"case SyntaxKind::{kind}:"), 3)

    def test_inherited_field_and_list_boundaries_are_retained(self):
        generated = slcu_syntax_gen.generate(ROOT / "scripts")
        # Attributes come from MemberSyntax and must not disappear when restoring
        # a module's own header, members, closing token and optional block name.
        start = generated.index("auto& node = original.as<ModuleDeclarationSyntax>();")
        end = generated.index("return result;", start)
        capture = generated[start:end]
        for field in ("attributes", "header", "members", "endmodule", "blockName"):
            self.assertIn(f'{{"{field}",', capture)
        self.assertIn("node.attributes.getChildCount()", capture)
        self.assertIn("node.members.getChildCount()", capture)
        self.assertIn("if (node.blockName)", capture)

    def test_field_change_changes_layout_digest_without_new_kind(self):
        original = slcu_syntax_gen.generate(ROOT / "scripts").splitlines()[1]
        text = (ROOT / "scripts/syntax.txt").read_text()
        text = text.replace("IdentifierName base=Name\ntoken identifier",
                            "IdentifierName base=Name\ntoken identifier\ntoken extra")
        with tempfile.TemporaryDirectory() as path:
            root = Path(path)
            (root / "syntax.txt").write_text(text)
            changed = slcu_syntax_gen.generate(root).splitlines()[1]
        self.assertNotEqual(original, changed)


if __name__ == "__main__":
    unittest.main()
