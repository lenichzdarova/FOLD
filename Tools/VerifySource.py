"""Cheap project-specific checks before UnrealBuildTool. This is not a C++ parser."""
from collections import Counter
import re

from AuditDependencies import INCLUDE, connected_groups, scan

PROPERTY = re.compile(r'\bUPROPERTY\s*\(((?:[^()"\\]|"(?:\\.|[^"\\])*"|\((?:[^()"]|"(?:\\.|[^"\\])*")*\))*)\)')
EXPOSED = re.compile(r'\b(?:(?:Edit|Visible)(?:Anywhere|DefaultsOnly|InstanceOnly)|Blueprint(?:ReadOnly|ReadWrite|Getter|Setter|Assignable|Callable))\b')
TEST = re.compile(r'IMPLEMENT_SIMPLE_AUTOMATION_TEST\(\w+,\s*"(FOLD\.[^"]+)"')


def header_errors(path, text):
    includes = INCLUDE.findall(text)
    generated = [inc for inc in includes if inc.endswith(".generated.h")]
    if generated and (generated != [path.stem + ".generated.h"] or includes[-1] != generated[0]):
        yield f"{path}: expected {path.stem}.generated.h as the last include"
    for match in PROPERTY.finditer(text):
        spec = re.split(r'\bmeta\s*=', match[1], maxsplit=1)[0]
        if re.search(r'\bCategory\s*=', spec) and not EXPOSED.search(spec):
            line = text.count("\n", 0, match.start()) + 1
            yield f"{path}:{line}: Category on a non-exposed property"


def check_source(source, expected):
    errors = []
    tests = Counter()
    for path in sorted(source.rglob("*")):
        if path.suffix not in {".h", ".cpp"}:
            continue
        text = path.read_text(encoding="utf-8-sig")
        text = re.sub(r'//[^\n]*|/\*.*?\*/', lambda m: "\n" * m[0].count("\n"), text, flags=re.S)
        if path.suffix == ".h":
            errors.extend(header_errors(path.relative_to(source), text))
        else:
            tests.update(TEST.findall(text))
    for name in sorted(set(tests) | expected):
        if name not in expected:
            errors.append(f"{name} missing from EXPECTED_TESTS")
        elif tests[name] != 1:
            errors.append(f"{name} has {tests[name]} declarations")
    count, edges = scan(source / "FalloutOld", headers_only=True)
    for group in connected_groups(edges):
        errors.append("Circular header dependencies between folders: " + ", ".join(group))
    if errors:
        raise SystemExit("\n".join(errors))
    print(f"Source checks passed. {count} runtime headers in dependency graph, {len(tests)} automation declarations.")
