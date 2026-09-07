"""Garde-fou IoT Revaw : hook PreToolUse sur Bash/PowerShell.

Force une demande de confirmation ("ask") pour toute commande qui touche
au materiel ou a la production, meme en mode auto :
  - flash d'un device (PlatformIO upload, esptool, dfu-util)
  - publication OTA (publish_firmware, scp vers les VPS)
  - publication MQTT (mosquitto_pub, .publish( dans un script inline)
  - ssh / scp

Le hook lit le JSON du tool call sur stdin et repond en JSON sur stdout.
Aucune sortie = pas d'avis (le flux normal de permissions s'applique).
Teste : voir .claude/settings.json et le pipe-test du commit d'origine.
"""

import json
import re
import sys


RULES = [
    (r"(pio|platformio)(\.exe)?\"?\s+run\b.*\bupload\b", "flash d un device (PlatformIO upload)"),
    (r"\besptool\b|\bdfu-util\b", "flash/DFU direct d un device"),
    (r"publish_firmware", "publication OTA vers le VPS"),
    (r"\bmosquitto_pub\b", "publication MQTT"),
    (r"\.publish\s*\(", "publication MQTT (script inline)"),
    (r"(^|[\s;&|\"'])ssh(\.exe)?\b", "connexion SSH"),
    (r"(^|[\s;&|\"'])scp(\.exe)?\b", "copie SCP vers un serveur"),
]


def main() -> None:
    try:
        payload = json.load(sys.stdin)
    except Exception:
        return
    command = str((payload.get("tool_input") or {}).get("command") or "")
    for pattern, label in RULES:
        if re.search(pattern, command, re.IGNORECASE):
            print(json.dumps({
                "hookSpecificOutput": {
                    "hookEventName": "PreToolUse",
                    "permissionDecision": "ask",
                    "permissionDecisionReason": "Garde-fou IoT Revaw : " + label,
                }
            }))
            return


if __name__ == "__main__":
    main()
