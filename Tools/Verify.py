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
    "FOLD.Dialogue.StoredGraph",
    "FOLD.Dialogue.AuthoringScale",
    "FOLD.Dialogue.SerumStudy",
    "FOLD.Dialogue.Replay",
    "FOLD.Progression.Training",
    "FOLD.Progression.Special",
    "FOLD.Progression.SkillBudget",
    "FOLD.Progression.Perks",
    "FOLD.Character.Individual",
    "FOLD.Character.Appearance",
    "FOLD.Progression.TemporaryEffect",
    "FOLD.Progression.Experience",
    "FOLD.Inventory.Exchange",
    "FOLD.Inventory.Quote",
    "FOLD.Inventory.Mass",
    "FOLD.Inventory.Partial",
    "FOLD.Inventory.SelectedDose",
    "FOLD.Inventory.Loot",
    "FOLD.World.Schedule",
    "FOLD.World.Routines",
    "FOLD.World.Follow",
    "FOLD.Progression.Creation",
    "FOLD.Progression.Genesis",
    "FOLD.Settlement.Bindings",
    "FOLD.Settlement.Delivery",
    "FOLD.Settlement.Topics",
    "FOLD.Settlement.Access",
    "FOLD.Settlement.Recipient",
    "FOLD.Settlement.Restore",
    "FOLD.Story.Branch",
    "FOLD.Save.Recovery",
    "FOLD.Save.RoundTrip",
    "FOLD.Save.Individual",
    "FOLD.Save.Party",
    "FOLD.Save.ActorRedirect",
    "FOLD.Save.ObjectSnapshot",
    "FOLD.Save.WorldRestore",
    "FOLD.Travel.Route",
    "FOLD.Travel.Arrival",
    "FOLD.Combat.Guards",
    "FOLD.Combat.Equipment",
    "FOLD.Range.Progression",
    "FOLD.Combat.Rules",
    "FOLD.UI.Bootstrap",
    "FOLD.UI.Context",
    "FOLD.UI.ScreenState",
    "FOLD.UI.Retro.Theme",
    "FOLD.UI.Retro.Layout",
    "FOLD.UI.Experience",
    "FOLD.UI.ExtensionLifetime",
    "FOLD.Abilities.ContextCopy",
    "FOLD.Abilities.ResourceCosts",
    "FOLD.Abilities.GrantSources",
    "FOLD.Abilities.ActiveHand",
    "FOLD.Abilities.ActionPoints",
    "FOLD.Abilities.TurnBudget",
    "FOLD.Abilities.CostConfiguration",
    "FOLD.Abilities.TagRelationships",
    "FOLD.Character.PartyIdentity",
    "FOLD.Character.PartyCapacity",
    "FOLD.Character.PartyGroups",
    "FOLD.Character.Handover",
    "FOLD.Character.Registry",
    "FOLD.Character.FeatureAssembly",
    "FOLD.Character.FeatureRules",
    "FOLD.Character.FeatureDependencies",
    "FOLD.Combat.AttackOptions",
    "FOLD.Campaign.Lifetime",
    "FOLD.Entity.Identity",
    "FOLD.Entity.Ownership",
    "FOLD.Entity.Representation",
    "FOLD.Entity.Composition",
    "FOLD.Entity.CharacterRebind",
    "FOLD.Experience.Defaults",
    "FOLD.Experience.GameData",
    "FOLD.Experience.Foundation",
    "FOLD.Experience.Selection",
    "FOLD.Experience.Startup",
    "FOLD.Experience.Streaming",
    "FOLD.Experience.Cancellation",
    "FOLD.Experience.Validation",
    "FOLD.Grid.ShortestPath",
    "FOLD.Grid.Floors",
    "FOLD.Navigation.Approach",
    "FOLD.Grid.CombatPlacement",
    "FOLD.Grid.ReachableArea",
    "FOLD.Grid.Reservations",
    "FOLD.Navigation.ArrivalAndStation",
    "FOLD.Camera.Motion",
    "FOLD.PlayMode.Input",
    "FOLD.PlayMode.Transitions",
    "FOLD.Travel.Snapshot",
    "FOLD.Interaction.Availability",
    "FOLD.Interaction.ChoiceOrder",
    "FOLD.Interaction.Completion",
    "FOLD.Interaction.Treatment",
}


def commands(engine, report, system, *, setup_only=False, validate_only=False, no_unity=False):
    target, script, binary = {
        "Windows": ("Win64", "Build.bat", "UnrealEditor-Cmd.exe"),
        "Linux": ("Linux", "Linux/Build.sh", "UnrealEditor"),
        "Darwin": ("Mac", "Mac/Build.sh", "UnrealEditor.app/Contents/MacOS/UnrealEditor"),
    }[system]
    build = engine / "Build/BatchFiles" / script
    editor = engine / "Binaries" / target / binary
    steps = [
        [str(build), "FalloutOldEditor", target, "Development", f"-Project={PROJECT}", "-WaitMutex", "-NoHotReloadFromIDE"],
    ]
    steps[0].append(f"-Log={report / 'Build.log'}")
    if no_unity:
        # Installed UE 5.8 shares the editor makefile across build modes.
        # -DisableUnity alone is consumed before UBT compares target arguments.
        # The adaptive flag also invalidates a cached unity plan on mode changes.
        steps[0].extend(("-DisableUnity", "-DisableAdaptiveUnity"))
    launch = [str(editor), str(PROJECT), "-unattended", "-nop4", "-nosplash", "-NullRHI", "-nosound"]
    foundation = [*launch, "-run=FOLDFoundation", "-stdout", "-FullStdOutLogOutput"]
    if not validate_only:
        steps.append([*foundation, f"-abslog={report / 'Foundation.log'}"])
        # Bind the theme only once its gameplay definitions have been created.
        steps.append([*launch, "-run=FOLDRetroImport", f"-abslog={report / 'RetroImport.log'}"])
    # Reload serialized packages in a fresh process, including on first install.
    steps.append([*foundation, "-ValidateOnly", f"-abslog={report / 'Validate.log'}"])
    if not setup_only:
        steps.append([
            *launch, "-ExecCmds=Automation RunTests FOLD.", "-TestExit=Automation Test Queue Empty",
            "-stdout", "-FullStdOutLogOutput", f"-ReportExportPath={report}",
            f"-abslog={report / 'Automation.log'}",
        ])
    return steps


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
    parser.add_argument("--setup-only", action="store_true", help="Build and check startup assets, skip automation")
    parser.add_argument("--validate-only", action="store_true", help="Never generate missing packages")
    parser.add_argument("--source-only", action="store_true", help="Check project sources without the engine")
    parser.add_argument("--no-unity", action="store_true", help="Compile individual translation units")
    args = parser.parse_args()
    from VerifySource import check_source
    check_source(PROJECT.parent / "Source", EXPECTED_TESTS)
    if args.source_only:
        return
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
    print(f"Build and editor logs in {report}", flush=True)
    for command in commands(engine, report, platform.system(), setup_only=args.setup_only,
                            validate_only=args.validate_only, no_unity=args.no_unity):
        if not Path(command[0]).is_file():
            parser.error(f"Missing tool {command[0]}")
        subprocess.run(command, cwd=PROJECT.parent, check=True, timeout=3600)
    if not args.setup_only:
        check_report(report)


if __name__ == "__main__":
    main()
