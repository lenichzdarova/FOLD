"""Capture the 37 Retro views in a new, unattended UE 5.8 PIE process on Win64."""
import argparse
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import time
import traceback

SIZES = "1024x768 1280x720 1280x800 1366x768 1920x1080 1920x1200 2560x1440 3440x1440 3840x2160".split()
SPECIAL = {
    "HUD": None, "Context": "FOLDInteractionPopup", "Menu": "FOLDStartMenu", "Confirm": "FOLDRetroConfirm",
    "Dialogue": "FOLDDialogueScreen", "SceneTalk": "FOLDDialogueScreen", "Review": "FOLDDialogueScreen",
    "Loot": "FOLDCharacterScreen", "Barter": "FOLDCharacterScreen",
}


def commands(views, sizes):
    # The first resize of a decorated PIE window can still include its border.
    yield "Left 530 614"
    yield "Key Escape"
    yield "Size 1280 720"
    for size in sizes:
        yield "Size " + size.replace("x", " ")
        yield "Capture HUD " + size
        for page in views:
            if page in SPECIAL:
                continue
            yield page
            yield f"Capture {page} {size}"
            if page == "Inventory":
                yield "Confirm"
                yield "Capture Confirm " + size
                yield "Key Escape"
                yield "State"
            yield "Key Escape"
        yield "Menu"
        yield "Capture Menu " + size
        yield "Close"
        yield "Context 1"
        yield "Capture Context " + size
        yield "Key Escape"
        yield "State"
    for page, action in [("Dialogue", "Врач Interaction.Type.Talk"), ("SceneTalk", "Врач Interaction.Type.Talk"),
                         ("Barter", "First Interaction.Type.Trade"), ("Loot", "First Interaction.Type.Loot")]:
        yield "Size 1280 720"
        if page == "SceneTalk":
            yield "HidePortrait"
        yield action
        for size in sizes:
            yield "Size " + size.replace("x", " ")
            yield f"Capture {page} {size}"
            if page == "Dialogue":
                yield "Review"
                yield "Capture Review " + size
                yield "Key Escape"
        yield "Key Escape"
        yield "Close"
        if page == "SceneTalk":
            yield "RestorePortrait"
        yield "State"


def capture(settings):
    import unreal

    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    execute = unreal.SystemLibrary.execute_console_command

    def play():
        yield 4
        if editor.get_game_world():
            raise RuntimeError("Unexpected active game world")
        execute(editor.get_editor_world(), "FOLD.PIE.Start 1280 720")
        yield 10
        theme = original = None
        try:
            for cmd in commands(settings["views"], settings["sizes"]):
                world = editor.get_game_world()
                if not world:
                    raise RuntimeError("Lost PIE world before " + cmd)
                pc = unreal.GameplayStatics.get_player_controller(world, 0)
                if cmd == "HidePortrait":
                    # The temporary process never saves the package.
                    theme = unreal.load_asset("/Game/UI/Retro/DA_Retro.DA_Retro")
                    original = theme.get_editor_property("artwork").copy()
                    reduced = original.copy()
                    for key, value in original.items():
                        if str(value) == "Medic":
                            del reduced[key]
                    if len(reduced) == len(original):
                        raise RuntimeError("Test requires a medic portrait in DA_Retro")
                    theme.set_editor_property("artwork", reduced)
                    continue
                if cmd == "RestorePortrait":
                    theme.set_editor_property("artwork", original)
                    original = None
                    continue
                if cmd.startswith("Capture "):
                    _, page, size = cmd.split()
                    execute(world, "FOLD.PIE.Probe State", pc)
                    name = f'{settings["prefix"]}_{size}_{page}'
                    unreal.log("FOLD QA Shot " + name)
                    execute(world, "FOLD.PIE.Probe Shot " + name, pc)
                    yield 0.55
                    continue
                execute(world, "FOLD.PIE.Probe " + cmd, pc)
                yield 7 if "Interaction.Type." in cmd else 1.25 if cmd.startswith("Size ") else 0.28
        finally:
            if original is not None:
                theme.set_editor_property("artwork", original)
            levels.editor_request_end_play()
        yield 5
        unreal.log("FOLD QA done")

    queue = play()
    due = 0

    def tick(_dt):
        nonlocal due
        if time.monotonic() < due:
            return
        try:
            delay = next(queue, None)
            if delay is not None:
                due = time.monotonic() + delay
                return
        except Exception:
            unreal.log_error(traceback.format_exc())
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.SystemLibrary.quit_editor()

    handle = unreal.register_slate_post_tick_callback(tick)


def check(log, images, prefix, views, sizes):
    expected = {f"{prefix}_{size}_{page}": (size, page) for size in sizes for page in views}
    failures = []
    state = None
    for line in log.splitlines():
        if any(marker in line for marker in ("LogPython: Error:", "Ensure condition failed", "Fatal error:",
                                             "FOLD probe: no matching offer", "FOLD probe key=Escape handled=0")):
            failures.append(line)
        if "FOLD probe top=" in line or "FOLD probe map=" in line:
            state = line.split("FOLD probe ", 1)[1]
        if "FOLD QA Shot " + prefix + "_" not in line:
            continue
        name = line.split("FOLD QA Shot ", 1)[1].strip()
        if name not in expected:
            failures.append("Duplicate or unknown screenshot " + name)
            continue
        size, page = expected.pop(name)
        widget = SPECIAL.get(page, "FOLDCharacterScreen")
        pattern = (rf"top={widget}_\d+ depth=1 focus=1$" if widget else
                   "map=L_FOLDSettlement size=X=" + size.replace("x", " Y=") + " ")
        if not state or not re.match(pattern, state):
            failures.append(f"{name} unexpected state {state}")
        state = None
        try:
            with (images / (name + ".png")).open("rb") as png:
                signature, width, height = struct.unpack(">8s8xII", png.read(24))
                png.seek(-8, 2)
                if (signature != b"\x89PNG\r\n\x1a\n" or f"{width}x{height}" != size
                        or png.read(8) != b"IEND\xaeB\x60\x82"):
                    failures.append(f"{name} invalid PNG or size {width}x{height}")
        except (OSError, struct.error) as error:
            failures.append(f"{name} {error}")
    if expected:
        failures.append(f"Missing {len(expected)} captures, starting at {next(iter(expected))}")
    if "FOLD QA done" not in log:
        failures.append("Incomplete PIE run")
    if failures:
        raise SystemExit("\n".join(failures))
    return len(views) * len(sizes)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ue", default=os.environ.get("UE_ROOT"), help="UE 5.8 installation")
    parser.add_argument("--project", type=Path, default=Path(__file__).resolve().parents[1] / "FalloutOld.uproject")
    parser.add_argument("--size", action="append", choices=[*SIZES, "1280x1024"], help="Repeat to limit the run to selected sizes")
    args = parser.parse_args()
    project = args.project.resolve()
    editor = Path(args.ue or "") / "Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
    if not editor.is_file() or not project.is_file():
        parser.error("Provide --ue and a built --project")
    layout = Path(__file__).resolve().parents[1] / "ArtSource/UI/FieldConsole/Retro/FullHD/Layout.json"
    views = list(json.loads(layout.read_text(encoding="utf-8-sig"))["views"])
    sizes = list(dict.fromkeys(args.size or SIZES))
    root = project.parent / "Saved/Automation"
    root.mkdir(exist_ok=True, parents=True)
    report = Path(tempfile.mkdtemp(prefix="Retro_", dir=root))
    log = report / "PIE.log"
    settings = dict(views=views, sizes=sizes, prefix=report.name)
    print(f"PIE log: {log}", flush=True)
    subprocess.run([str(editor), str(project), "/Game/Maps/L_FOLDSettlement", "-unattended", "-RenderOffScreen",
                    "-Multiprocess", "-nop4", "-nosplash", "-nosound", "-NoLiveCoding", "-NoRestoreOpenAssetTabs",
                    "-EnablePlugins=PythonScriptPlugin", "-ExecCmds=py __import__('runpy').run_path(__import__('os').environ['FOLD_RETRO_SCRIPT'])",
                    f"-abslog={log}", f"-ini:Game:[/Script/FalloutOld.FOLDCampaignSettings]:QuickSlotName={report.name}"],
                   env=dict(os.environ, FOLD_PIE_RUN=json.dumps(settings), FOLD_RETRO_SCRIPT=str(Path(__file__).resolve())),
                   timeout=2400, check=True)
    count = check(log.read_text(encoding="utf-8-sig"), root / "PIE", report.name, views, sizes)
    print(f"Checked {count} PIE captures in {root / 'PIE'} ({report.name})")


if __name__ == "<run_path>" and "FOLD_PIE_RUN" in os.environ:
    capture(json.loads(os.environ.pop("FOLD_PIE_RUN")))
elif __name__ == "__main__":
    main()
