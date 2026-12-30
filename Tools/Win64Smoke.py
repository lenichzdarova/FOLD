"""Run a bounded offline launch check against the staged Windows Development game."""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
QA = ROOT / "Saved" / "QA"
GAME = QA / "Run" / "Windows" / "FalloutOld" / "Binaries" / "Win64" / "FalloutOld.exe"


def smoke(name, destination):
    if not re.fullmatch(r"[a-zA-Z0-9_-]+", name):
        raise ValueError("Invalid run name")
    log = QA / f"{name}.log"
    if log.exists():
        raise FileExistsError(log)
    profile = QA / "Profiles" / name
    profile.mkdir(parents=True, exist_ok=False)
    with GAME.open("rb") as binary:
        digest = hashlib.file_digest(binary, "sha256").hexdigest()
    print(f"exe={GAME} sha256={digest}", flush=True)
    # This command exercises cooked map loading, not the player's path from the menu.
    command = [str(GAME), "-unattended", "-NoTraceServer", "-NoSplash", "-NoSound",
               "-windowed", "-ResX=1024", "-ResY=576", "-RenderOffScreen", "-seconds=15",
               f"-abslog={log}", f"-UserDir={profile}", f"-ExecCmds=open /Game/Maps/{destination}"]
    with subprocess.Popen(command, cwd=GAME.parent, creationflags=subprocess.CREATE_NO_WINDOW) as game:
        print(f"pid={game.pid} log={log}", flush=True)
        try:
            game.wait(timeout=120)
        except subprocess.TimeoutExpired:
            if log.exists():
                print(log.read_text(encoding="utf-8-sig", errors="replace")[-1500:])
            game.terminate()
            raise
    text = log.read_text(encoding="utf-8-sig", errors="replace")
    sequence = ["LoadMap: /Game/Maps/Transition", f"LoadMap: /Game/Maps/{destination}",
                "LoadingScreen was visible for", "LogExit: Exiting."]
    for token in sequence:
        before, found, text = text.partition(token)
        if not found:
            raise RuntimeError(f"Missing {token}, exit={game.returncode}, see {log}")
        print(found, flush=True)
    if game.returncode:
        raise RuntimeError(f"Process exited with {game.returncode}")
    print("Cooked map smoke passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("name")
    parser.add_argument("--map", choices=["L_FOLDSettlement", "L_FOLDRange"], default="L_FOLDSettlement")
    args = parser.parse_args()
    smoke(args.name, args.map)
