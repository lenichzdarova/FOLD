"""Inspect a FOLD.PIE.Probe Order trace from an isolated PIE world."""
import argparse
import math
import re
from collections import Counter
from pathlib import Path


def check(text, require_split=False):
    signatures = set()
    seen = Counter()
    turns = []
    expected = []
    actors = {}
    control = selected = None
    observed = None
    errors = []

    def finish_turn():
        if expected and (set(expected) != actors.keys() or len(set(actors.values())) != len(expected)):
            errors.append('missing party actors or duplicate GUIDs')
        if expected and observed != int(control is not None):
            errors.append('HUD does not observe the selected actor')
        actors.clear()
        active = [member for member, is_active in turns if is_active]
        if len(active) > 1:
            errors.append("simultaneous party turns")
        owner = active[0] if active else (None if turns else selected)
        if expected and control != owner:
            errors.append("control does not match turn or exploration selection")
        turns.clear()

    for line_no, line in enumerate(text.splitlines(), 1):
        if "FOLD order " in line:
            finish_turn()
            match = re.search(r"FOLD order (.+) active=(.) rev=(\d+) valid=1$", line)
            if not match:
                errors.append(f"{line_no} invalid order")
                continue
            control = observed = None
            groups = match[1].split(" / ")
            seen["orders"] += 1
            leader_ids = set()
            portraits = []
            sizes = []
            for group in groups:
                ids, leader, shape = group.split(":")
                if not ids or shape not in ("0", "1", "2", "3") or leader not in ids + "@":
                    errors.append(f"{line_no} invalid chain {group}")
                portraits.extend(ids)
                sizes.append(len(ids))
                leader_ids.add(leader)
            if sorted(portraits) != list("ABCDEFGHIJKLMNOPQRSTUVWXYZ"[:len(portraits)]):
                errors.append(f"{line_no} missing or duplicate portrait")
            if match[2] not in leader_ids:
                errors.append(f"{line_no} active member is not a leader")
            selected = None if match[2] == "@" else match[2]
            expected = portraits
            signatures.add(tuple(sizes))
        elif "FOLD control " in line:
            control = line.split("FOLD control ")[1][0]
            if control not in expected:
                errors.append(f"{line_no} controlled actor outside the party")
        elif "FOLD member " in line:
            match = re.search(r"FOLD member (.) ([A-Fa-f0-9]{32}) ", line)
            if not match or match[1] in actors or int(match[2], 16) == 0:
                errors.append(f"{line_no} invalid member")
            else:
                actors[match[1]] = match[2]
        elif "FOLD watch " in line:
            seen["HUD checks"] += 1
            match = re.search(r"cameras=1 consoles=1 observed=([01]) stale=0$", line)
            observed = int(match[1]) if match else None
            if not match:
                errors.append(f"{line_no} extra camera, console or stale ASC")
        elif "FOLD turn " in line:
            match = re.search(r"FOLD turn (.) act=([01]) active=([01]) AP=(\d+) HP=(\d+)", line)
            if not match or match[1] not in expected or match[2] > match[3] or (match[2] == "1" and int(match[5]) == 0):
                errors.append(f"{line_no} invalid turn")
            else:
                turns.append((match[1], match[3] == "1"))
                seen["combatants"] += 1
        elif any(key in line for key in ("Traceback (most recent call last)", "Ensure condition failed", "Fatal error:")):
            errors.append(f"{line_no} {line[-160:]}")
    finish_turn()
    if not seen["orders"] or seen["HUD checks"] != seen["orders"]:
        errors.append("missing order or HUD measurements")
    if require_split and (3, 2, 1) not in signatures:
        errors.append("no 3+2+1 measurement")
    return seen, errors


def check_idle(text, indexes):
    """Compare designated consecutive Order measurements (one-based indexes)."""
    blocks = text.split("FOLD march ")
    errors = []
    for index in indexes:
        if index < 1 or index + 1 >= len(blocks):
            errors.append(f"{index} missing pair of movement samples")
            continue
        def state(block):
            members = re.findall(r"FOLD member (.+? move=\d dead=\d stranded=\d)", block)
            return block.splitlines()[0], sorted(members)

        first, second = map(state, blocks[index:index + 2])
        if first != second or not first[1] or any("move=1" in row for row in first[1]):
            errors.append(f"{index} party still moving or requesting paths")
    return errors


def stopped_position(block, member):
    pattern = (rf"FOLD member {re.escape(member)} \w+ V\(([^)]*)\) "
               r"move=0 dead=0 stranded=0\b")
    found = re.search(pattern, block)
    # FVector::ToCompactString omits zero components.
    coords = dict(re.findall(r"([XYZ])=(-?\d+(?:\.\d+)?)", found[1])) if found else {}
    position = tuple(float(coords.get(axis, 0)) for axis in "XYZ")
    return position if found and (coords or found[1] == "0") else None


def check_arrival(text, goals):
    """Idle leaders can still be wedged in the middle of a path. Test the actual destination."""
    blocks = text.split("FOLD march ")
    errors = []
    for sample, member, x, y, z, tolerance in goals:
        try:
            index = int(sample)
            target = tuple(map(float, (x, y, z)))
            limit = float(tolerance)
            if index < 1 or index >= len(blocks) or not 0 <= limit < math.inf or len(member) != 1:
                raise ValueError
        except ValueError:
            errors.append(f"{sample} invalid sample, member, coordinates or tolerance")
            continue
        position = stopped_position(blocks[index], member)
        if not position or not math.dist(target, position) <= limit:
            errors.append(f"{index} {member} did not arrive at {target} within {limit} cm")
    return errors


def check_floor(text, groups):
    """Reached a floor only if every specified member arrived without getting stranded."""
    blocks = text.split("FOLD march ")
    errors = []
    for sample, members, height, tolerance in groups:
        try:
            index, z, limit = int(sample), float(height), float(tolerance)
            if index < 1 or index >= len(blocks) or not members or not 0 <= limit < math.inf:
                raise ValueError
        except ValueError:
            errors.append(f"{sample} invalid sample, members, height or tolerance")
            continue
        for member in members:
            found = stopped_position(blocks[index], member)
            if not found or not abs(found[2] - z) <= limit:
                errors.append(f"{index} {member} not settled on Z={z} within {limit} cm")
    return errors


def round_trip(text):
    """Compare the last Settlement snapshot before Depot with both arrivals."""
    samples = []
    for block in text.split("FOLD snapshot map=")[1:]:
        header = re.match(r"L_FOLD(Settlement|Depot) minutes=(\d+) leader=(\w+)", block)
        if not header:
            continue
        roster = tuple(re.findall(r"FOLD snapshot party=(\w+)", block))
        items = sorted((owner, item) for owner, item in re.findall(
            r"FOLD snapshot owner=(\w+) (.+)", block) if owner in roster)
        samples.append((header[1], int(header[2]), (header[3], roster, items)))
    for i, (level, minute, data) in enumerate(samples[1:-1], 1):
        before, after = samples[i - 1], samples[i + 1]
        if level != "Depot" or before[0] != "Settlement" or after[0] != "Settlement":
            continue
        if len(data[1]) != 6 or not data[2]:
            continue
        if not all(" guid=" in row and " rounds=" in row and " drawn=" in row for _, row in data[2]):
            return ["inventory trace lacks item GUID, ammunition or active weapon"]
        if before[2] != data or after[2] != data:
            return ["player, party or equipment changed in transit"]
        if before[1] + 30 != minute or after[1] != minute + 30:
            return ["expected exactly 30 minutes per leg"]
        return []
    return ["no six-person Settlement -> Depot -> Settlement snapshots"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    parser.add_argument("--split", action="store_true", help="Require a 3+2+1 observation in each log")
    parser.add_argument("--travel", action="store_true", help="Compare one three-snapshot trip in each log")
    parser.add_argument("--idle", action="append", type=int, default=[],
                        help="Check stationary pair starting at this Order measurement (1-based)")
    parser.add_argument("--at", action="append", nargs=6, default=[],
                        metavar=("SAMPLE", "MEMBER", "X", "Y", "Z", "CM"),
                        help="Require a stationary, living party member at the specified capsule centre")
    parser.add_argument("--floor", action="append", nargs=4, default=[],
                        metavar=("SAMPLE", "MEMBERS", "Z", "CM"),
                        help="Check all specified members have stopped on the same level")
    args = parser.parse_args()
    failed = False
    for log in args.logs:
        data = log.read_bytes()
        encoding = "utf-16" if data.startswith(b"\xff\xfe") else "utf-8-sig"
        text = data.decode(encoding)
        counts, errors = check(text, args.split)
        errors.extend(check_idle(text, args.idle))
        errors.extend(check_floor(text, args.floor))
        errors.extend(check_arrival(text, args.at))
        if args.travel:
            errors.extend(round_trip(text))
        print(log.name, dict(counts), "errors", len(errors))
        for error in errors[:10]:
            print(error)
        failed |= bool(errors)
    return int(failed)


if __name__ == "__main__":
    raise SystemExit(main())
