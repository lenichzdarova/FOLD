"""Build the editor target, run FOLD automation and fail on missing/incomplete reports."""
import argparse
import json
import os
from pathlib import Path
import platform
import subprocess
import tempfile

PROJECT = Path(__file__).resolve().parents[1] / "FalloutOld.uproject"


EXPECTED_TESTS = {
    "FOLD.Rules.Inputs",
    "FOLD.Rules.LegacyConditions",
    "FOLD.Rules.QuestStart",
    "FOLD.Rules.ItemOperations",
    "FOLD.Rules.ActionAndTarget",
    "FOLD.Rules.Transaction",
    "FOLD.Dialogue.Session",
    "FOLD.Dialogue.Flow",
    "FOLD.Dialogue.Responses",
    "FOLD.Dialogue.Graph",
    "FOLD.Progression.Training",
    "FOLD.Progression.Special",
    "FOLD.Progression.SkillBudget",
    "FOLD.Progression.Perks",
    "FOLD.Progression.TemporaryEffect",
    "FOLD.Progression.Experience",
    "FOLD.Inventory.Exchange",
    "FOLD.Inventory.Loot",
    "FOLD.World.Schedule",
    "FOLD.Story.Branch",
    "FOLD.Save.RoundTrip",
    "FOLD.Save.WorldRestore",
    "FOLD.Travel.Route",
    "FOLD.Travel.Arrival",
    "FOLD.Combat.Guards",
    "FOLD.UI.Bootstrap",
    "FOLD.UI.Experience",
    "FOLD.UI.ExtensionLifetime",
    "FOLD.Abilities.ContextCopy",
    "FOLD.Abilities.ResourceCosts",
    "FOLD.Abilities.GrantSources",
    "FOLD.Abilities.ActionPoints",
    "FOLD.Abilities.TurnBudget",
    "FOLD.Abilities.CostConfiguration",
    "FOLD.Abilities.TagRelationships",
    "FOLD.Character.PartyIdentity",
    "FOLD.Character.Registry",
    "FOLD.Campaign.Lifetime",
    "FOLD.Entity.Identity",
    "FOLD.Entity.Ownership",
    "FOLD.Entity.Representation",
    "FOLD.Entity.CharacterRebind",
    "FOLD.Experience.Defaults",
    "FOLD.Experience.Selection",
    "FOLD.Experience.Startup",
    "FOLD.Experience.Streaming",
    "FOLD.Experience.Cancellation",
    "FOLD.Experience.Validation",
    "FOLD.Grid.ShortestPath",
    "FOLD.Grid.Floors",
    "FOLD.Grid.CombatPlacement",
    "FOLD.Grid.ReachableArea",
    "FOLD.Grid.Reservations",
    "FOLD.Navigation.BlueprintParents",
    "FOLD.PlayMode.Input",
    "FOLD.PlayMode.Transitions",
    "FOLD.Travel.Snapshot",
    "FOLD.Interaction.Availability",
    "FOLD.Interaction.ChoiceOrder",
    "FOLD.Interaction.Completion",
}


def commands(engine, report, system):
    target, script, binary = {
        "Windows": ("Win64", "Build.bat", "UnrealEditor-Cmd.exe"),
        "Linux": ("Linux", "Linux/Build.sh", "UnrealEditor"),
        "Darwin": ("Mac", "Mac/Build.sh", "UnrealEditor.app/Contents/MacOS/UnrealEditor"),
    }[system]
    build = engine / "Build/BatchFiles" / script
    editor = engine / "Binaries" / target / binary
    return [
        [str(build), "FalloutOldEditor", target, "Development", f"-Project={PROJECT}", "-WaitMutex", "-NoHotReloadFromIDE"],
        [str(editor), str(PROJECT), "-unattended", "-nop4", "-nosplash", "-NullRHI", "-nosound",
         "-ExecCmds=Automation RunTests FOLD.", "-TestExit=Automation Test Queue Empty",
         "-stdout", "-FullStdOutLogOutput", f"-ReportExportPath={report}"],
    ]


def check_report(report):
    result = json.loads((report / "index.json").read_text(encoding="utf-8-sig"))
    tests = [t for t in result["tests"] if t["fullTestPath"].startswith("FOLD.")]
    failures = [t["fullTestPath"] for t in tests if t["state"] != "Success"]
    missing = EXPECTED_TESTS.difference(t["fullTestPath"] for t in tests)
    if missing or failures or result.get("failed", 0):
        raise SystemExit(f"FOLD automation incomplete or failed ({len(tests)} tests): {failures}, missing {sorted(missing)}")
    print(f"Passed {len(tests)} FOLD tests. Report in {report}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--ue", default=os.environ.get("UE_ROOT"), help="UE installation, e.g. C:/Epic/UE_5.8")
    args = parser.parse_args()
    if not args.ue:
        parser.error("Set UE_ROOT or supply --ue with the UE 5.8 installation path")
    engine = Path(args.ue).resolve() / "Engine"
    version = engine / "Build/Build.version"
    if not version.is_file():
        parser.error(f"Cannot find {version}")
    values = json.loads(version.read_text(encoding="utf-8-sig"))
    if (values["MajorVersion"], values["MinorVersion"]) != (5, 8):
        parser.error("Expected Unreal Engine 5.8")
    root = PROJECT.parent / "Saved/Automation"
    root.mkdir(exist_ok=True, parents=True)
    report = Path(tempfile.mkdtemp(prefix="FOLD-", dir=root))
    for command in commands(engine, report, platform.system()):
        if not Path(command[0]).is_file():
            parser.error(f"Missing tool {command[0]}")
        subprocess.run(command, cwd=PROJECT.parent, check=True, timeout=3600)
    check_report(report)


if __name__ == "__main__":
    main()
