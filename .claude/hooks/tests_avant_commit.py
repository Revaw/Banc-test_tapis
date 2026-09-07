"""Hook PreToolUse : aucun commit rouge dans l'historique.

Intercepte les commandes `git commit` (meme composees : cd x && git commit)
et lance les tests unitaires natifs (`pio test -e native`). Tests rouges =
commit refuse, avec l'echec en motif. Si le repo n'a pas d'environnement
de test natif, le hook reste muet.
"""

import json
import os
import re
import subprocess
import sys


def find_pio() -> str:
    candidate = os.path.expanduser("~/.platformio/penv/Scripts/pio.exe")
    return candidate if os.path.exists(candidate) else "pio"


def main() -> None:
    try:
        payload = json.load(sys.stdin)
    except Exception:
        return
    command = str((payload.get("tool_input") or {}).get("command") or "")
    if not re.search(r"\bgit\b[^\n]*\bcommit\b", command):
        return

    project = os.environ.get("CLAUDE_PROJECT_DIR") or os.getcwd()
    ini_path = os.path.join(project, "platformio.ini")
    if not os.path.isdir(os.path.join(project, "test")) or not os.path.exists(ini_path):
        return
    with open(ini_path, encoding="utf-8", errors="replace") as handle:
        if "[env:native]" not in handle.read():
            return

    env = dict(os.environ)
    env["PATH"] = "C:\\w64devkit\\bin;" + env.get("PATH", "")
    try:
        result = subprocess.run(
            [find_pio(), "test", "-e", "native"],
            cwd=project, env=env, capture_output=True, text=True, timeout=150,
        )
    except Exception as error:
        print(json.dumps({
            "hookSpecificOutput": {
                "hookEventName": "PreToolUse",
                "permissionDecision": "deny",
                "permissionDecisionReason": "Tests natifs impossibles a lancer (" + str(error) + ") - commit refuse par principe : aucun commit rouge.",
            }
        }))
        return

    if result.returncode == 0:
        return  # tests verts : le commit suit son cours normal

    tail = ((result.stdout or "") + (result.stderr or "")).strip().splitlines()[-12:]
    print(json.dumps({
        "hookSpecificOutput": {
            "hookEventName": "PreToolUse",
            "permissionDecision": "deny",
            "permissionDecisionReason": "TESTS ROUGES - commit refuse (aucun commit rouge dans l historique). Extrait :\n" + "\n".join(tail),
        }
    }))


if __name__ == "__main__":
    main()
