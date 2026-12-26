"""Measure direct project includes. Folders approximate candidate module boundaries."""
import argparse
from collections import defaultdict
from pathlib import Path
import re

DEFAULT_MODULE = Path(__file__).resolve().parents[1] / "Source" / "FalloutOld"
INCLUDE = re.compile(r'^\s*#\s*include\s+"([^"]+)"', re.MULTILINE)


def scan(root, headers_only=False):
    """Keep the original edges for tracing a dependency to its source."""
    edges = defaultdict(list)
    files = 0
    for path in sorted(root.rglob("*")):
        relative = path.relative_to(root)
        if relative.parts[0] == "Tests" or path.suffix not in {".h", ".cpp"}:
            continue
        if headers_only and path.suffix != ".h":
            continue
        files += 1
        for match in INCLUDE.finditer(path.read_text(encoding="utf-8-sig")):
            include = Path(match.group(1))
            for base in (path.parent, root):
                target = (base / include).resolve()
                if target.is_relative_to(root) and target.is_file():
                    dest = target.relative_to(root)
                    if len(relative.parts) > 1 and len(dest.parts) > 1 and relative.parts[0] != dest.parts[0]:
                        edges[relative.parts[0], dest.parts[0]].append((relative, dest))
                    break
    return files, edges


def connected_groups(edges):
    """Group folders that can reach each other through includes in both directions."""
    reachable = defaultdict(set)
    for source, target in edges:
        reachable[source].add(target)
    nodes = set(reachable)
    for via in sorted(nodes):
        for source in nodes:
            if via in reachable[source]:
                reachable[source].update(reachable[via])
    groups = set()
    for source in nodes:
        group = tuple(sorted(node for node in nodes if node in reachable[source] and source in reachable[node]))
        if len(group) > 1:
            groups.add(group)
    return sorted(groups)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--module", type=Path, default=DEFAULT_MODULE)
    parser.add_argument("--headers-only", action="store_true")
    parser.add_argument("--folder", help="Print individual incoming and outgoing includes")
    args = parser.parse_args()
    root = args.module.resolve()
    if not root.is_dir():
        parser.error(f"Missing source folder {root}")
    files, edges = scan(root, args.headers_only)
    print(f"{root.name}: {files} files, {len(edges)} directed folder pairs, "
          f"{sum(map(len, edges.values()))} cross-folder includes")
    for group in connected_groups(edges):
        print(f"Mutually reachable ({len(group)}): {', '.join(group)}")
    if args.folder:
        if not (root / args.folder).is_dir():
            parser.error(f"Unknown folder {args.folder}")
        for pair in sorted(edges):
            if args.folder in pair:
                for source, target in edges[pair]:
                    print(f"{source} -> {target}")


if __name__ == "__main__":
    main()
