#!/usr/bin/env python3
# SPDX-FileCopyrightText: Michael Popoloski
# SPDX-License-Identifier: MIT
"""Generate native syntax field capture and checked reconstruction from syntax.txt."""
import argparse
import hashlib
import json
from pathlib import Path
import syntax_gen


def generate(root):
    types, kinds = syntax_gen.loadalltypes(str(root))
    groups = {}
    for kind, name in sorted(kinds.items()):
        groups.setdefault(name, []).append(kind)
    capture, restore, descriptors = [], [], []
    layouts = {}
    for name, kind_names in sorted(groups.items()):
        info = types[name]
        chain = []
        current = name
        while current != 'SyntaxNode':
            chain.append(types[current].members)
            current = types[current].base
        fields = [member for members in reversed(chain) for member in members]
        if [field[1] for field in fields] != [arg for arg in info.argNames if arg != 'kind']:
            raise ValueError(f'constructor field mismatch for {name}')
        labels = ''.join(f'        case SyntaxKind::{kind}:\n' for kind in kind_names)
        descriptors.append(labels + '        {\n            static const SyntaxFieldDescriptor fields[] = {\n')
        layout = []
        capture.append(labels + '        {\n' + f'            auto& node = original.as<{name}>();\n')
        restore.append(labels + '        {\n' +
                       f'            if (fields.size() != {len(fields)}) return fail();\n')
        arguments = {}
        for i, (typ, field, base) in enumerate(fields):
            target = f'fields[{i}]'
            member = f'node.{field}'
            container = 'nullptr'
            if typ == 'Token':
                category, predicate = 'Token', 'nullptr'
                expr = f'{member}'
                capture.append(f'            result.fields.push_back({{"{field}", {{{expr}}}}});\n')
                check = f'checkTokens({target}, true)'
                arguments[field] = f'{target}[0].token()'
            elif typ == 'TokenList' or typ.startswith(('SyntaxList<', 'SeparatedSyntaxList<')):
                container = (f'[](const SyntaxNode& node) -> const void* '
                             f'{{ return &node.as<{name}>().{field}; }}')
                capture.append(f'            result.fields.push_back({{"{field}", {{}}}});\n')
                capture.append(f'            for (size_t i = 0; i < {member}.getChildCount(); i++)\n'
                               f'                result.fields.back().children.push_back({member}.getChild(i));\n')
                if typ == 'TokenList':
                    category, predicate = 'TokenList', 'nullptr'
                    check = f'checkTokens({target}, false)'
                else:
                    element = typ[typ.index('<')+1:-1]
                    separated = str(typ.startswith('Separated')).lower()
                    category = 'SeparatedList' if typ.startswith('Separated') else 'NodeList'
                    predicate = f'{element}::isKind'
                    check = f'checkNodes<{element}>({target}, {separated})'
                arguments[field] = f'{typ}(alloc, std::span<const TokenOrSyntax>({target}))'
            else:
                optional = field in info.optionalMembers
                category = 'OptionalNode' if optional else 'Node'
                predicate = f'{base}::isKind'
                capture.append(f'            result.fields.push_back({{"{field}", {{}}}});\n')
                if optional:
                    capture.append(f'            if ({member})\n'
                                   f'                result.fields.back().children.emplace_back({member});\n')
                else:
                    capture.append(f'            result.fields.back().children.emplace_back({member}.get());\n')
                count_check = f'{target}.size() <= 1' if optional else f'{target}.size() == 1'
                check = f'({count_check} && checkNodes<{base}>({target}, false))'
                ptr = f'static_cast<{base}*>({target}[0].node())'
                arguments[field] = f'({target}.empty() ? nullptr : {ptr})' if optional else f'*{ptr}'
            restore.append(f'            if (!{check}) return fail();\n')
            descriptors.append(f'                {{"{field}", SyntaxFieldKind::{category}, '
                               f'{predicate}, "{typ}", {container}}},\n')
            layout.append([field, category, base, typ])
        descriptors.append('            };\n            return fields;\n        }\n')
        for kind in kind_names:
            layouts[kind] = layout
        capture.append('            return result;\n        }\n')
        args = ', '.join('kind' if arg == 'kind' else arguments[arg] for arg in info.argNames)
        restore.append(f'            result = alloc.emplace<{name}>({args});\n'
                       '            break;\n        }\n')
    digest = hashlib.sha256(json.dumps(layouts, sort_keys=True, separators=(',', ':')).encode()).hexdigest()
    prefix = '// Generated by slcu_syntax_gen.py; do not edit.\n'
    prefix += f'std::string_view getSyntaxSchemaDigest() {{ return "{digest}"; }}\n'
    prefix += '''std::optional<std::span<const SyntaxFieldDescriptor>> getSyntaxFields(SyntaxKind kind) {
    switch (kind) {
''' + ''.join(descriptors) + '''        default: return std::nullopt;
    }
}
'''
    return prefix + '''
nonstd::expected<SyntaxSnapshot, std::string> captureSyntax(const SyntaxNode& original) {
    SyntaxSnapshot result;
    result.kind = original.kind;
    result.parent = original.parent;
    result.containsEnum = original.containsEnum();
    switch (original.kind) {
''' + ''.join(capture) + '''        default: return nonstd::make_unexpected("unsupported syntax kind"s);
    }
}

nonstd::expected<SyntaxNode*, std::string> restoreSyntax(
    BumpAllocator& alloc, SyntaxKind kind, bool containsEnum,
    std::span<const std::vector<TokenOrSyntax>> fields) {
    auto fail = [] { return nonstd::make_unexpected("invalid syntax fields"s); };
    SyntaxNode* result = nullptr;
    switch (kind) {
''' + ''.join(restore) + '''        default: return fail();
    }
    if (containsEnum)
        result->markContainsEnum();
    return result;
}
'''


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--syntax-dir', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    args.out.write_text(generate(args.syntax_dir))


if __name__ == '__main__':
    main()
