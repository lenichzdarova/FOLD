"""Check the six Night Shift PIE routes from Docs/PartyTests.md."""
import argparse
import re
from pathlib import Path


ROUTES = ("Buy", "Steal", "Trip")
SOLO = {"give": 0, "after": 0, "time": 360, "return": 360, "news": 360}
HIRED = {"give": 0, "done": 0, "repeat": 0, "due": 59, "event": 60, "late": 61, "news": 61}
GUID = r"([A-Fa-f0-9]{32})"


def check(log):
    keys = {route + step for route in ROUTES for step in (*SOLO, "judge")}
    keys.update(f"{step}{i}" for i in range(len(ROUTES)) for step in HIRED)
    snapshots = {}
    errors = []
    for block in log.split("FOLD snapshot map=")[1:]:
        marker = re.search(r"QA step Shot \w+_(\w+)\b", block)
        if not marker or marker[1] not in keys:
            continue
        key = marker[1]
        if key in snapshots:
            errors.append(f"{key}: duplicate marker")
        snapshots[key] = block[:marker.start()]

    hero = doctor = None
    checked = focused = 0
    for route_id, route in enumerate(ROUTES):
        minute = 60 if route == "Trip" else 0
        theft = -15 if route == "Steal" else 0
        for hired, steps in ((False, SOLO), (True, HIRED)):
            event_id = None
            for step, elapsed in steps.items():
                key = f"{step}{route_id}" if hired else route + step
                block = snapshots.get(key, "")
                state = re.match(r"L_FOLDSettlement minutes=(\d+) leader=" + GUID
                                 + r" karma=(-?\d+) settlers=(-?\d+) .*?quests=1 events=(\d+)", block)
                if not state:
                    errors.append(f"{key}: missing Settlement snapshot or wrong quest count")
                    continue
                checked += 1
                hero = hero or state[2]
                party = re.findall("FOLD snapshot party=" + GUID, block)
                if hired and len(party) == 2:
                    doctor = doctor or party[1]
                if state[2] != hero or party != ([hero, doctor] if hired else [hero]) or hero == doctor:
                    errors.append(f"{key}: changed player or party {party}")
                if hired and re.findall("FOLD snapshot id=" + GUID + r" name=Врач xp=", block) != [doctor]:
                    errors.append(f"{key}: missing or duplicate doctor")
                xp = re.findall(r"FOLD snapshot id=" + hero + r" name=.*? xp=(\d+)", block)
                doses = re.findall(r"FOLD snapshot owner=" + hero + r" item=DA_Serum amount=(\d+)", block)
                delivered = step != "give"
                treated = elapsed >= 60
                pending = delivered and not treated
                actual = (int(state[1]), xp, int(state[3]), int(state[4]), int(state[5]), sum(map(int, doses)))
                expected = (minute + elapsed, ["150" if delivered else "0"], theft + (5 if treated else 0),
                            theft + (10 if delivered else 0), int(pending), 0 if delivered else 1)
                if actual != expected:
                    errors.append(f"{key}: expected {expected}, got {actual}")
                events = re.findall("FOLD snapshot event=" + GUID + r" due=(\d+)", block)
                if pending and events:
                    event_id = event_id or events[0][0]
                if events != ([(event_id, str(minute + 60))] if pending else []):
                    errors.append(f"{key}: changed event or deadline {events}")

        for key in (route + "give", route + "return", route + "news", route + "judge",
                    f"give{route_id}", f"repeat{route_id}", f"news{route_id}"):
            if re.search(r"FOLD probe top=FOLDDialogueScreen_\d+ depth=1 focus=1\b", snapshots.get(key, "")):
                focused += 1
            else:
                errors.append(f"{key}: dialogue missing or unfocused")
    return checked, focused, errors


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    data = args.log.read_bytes()
    states, dialogs, failures = check(data.decode("utf-16" if data.startswith(b"\xff\xfe") else "utf-8-sig"))
    print(args.log.name, "states", states, "focused", dialogs, "errors", len(failures))
    for failure in failures:
        print(failure)
    raise SystemExit(int(bool(failures)))
