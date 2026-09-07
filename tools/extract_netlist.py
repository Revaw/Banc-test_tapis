"""Genere docs/NETLIST.md depuis l'archive EasyEDA (.epro) du repo.

L'archive de schema est la SOURCE DE VERITE du cablage. Ce script trace les
nets (fils + etiquettes de net + drapeaux d'alimentation) et liste, pour
chaque net nomme, les broches de composants connectees (designator.broche).

Usage :  py -3 tools/extract_netlist.py
Sortie :  netlist/NETLIST.md (l archive .epro vit aussi dans netlist/) (fichier genere, a ne jamais editer a la main)

Ne le "corrigez" pas pour coller a une doc : si le resultat surprend,
c'est la doc qu'il faut corriger (cf. l'enquete RS485 du 03/09/2026 :
la doc disait PA4/PB15, le schema disait PA2/PD9 - le schema avait raison).
"""

from __future__ import annotations

import collections
import datetime
import glob
import hashlib
import io
import json
import math
import os
import re
import zipfile

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NETLIST_DIR = os.path.join(REPO_ROOT, "netlist")
OUTPUT_PATH = os.path.join(NETLIST_DIR, "NETLIST.md")

# Les datasheets vivent DANS le repo (netlist/datasheets/), telechargees
# depuis les liens LCSC de l archive par tools/collecte_datasheets.py.
# Archive commune avec Tapis_chauffant : les datasheets vivent la-bas
DATASHEET_BASE_URL = "https://github.com/Revaw/Tapis_chauffant/blob/main/netlist/datasheets/"


def datasheet_filename(manufacturer_part: str) -> str:
    return re.sub(r"[^A-Za-z0-9._-]", "_", manufacturer_part) + ".pdf"

# Symboles de drapeaux d'alimentation EasyEDA : le nom de la piece donne le net.
POWER_FLAG_PARTS = {"GND", "PGND", "AGND", "VCC", "3V3", "3.3V", "5V", "12V", "42V"}


def find_epro() -> str:
    candidates = sorted(glob.glob(os.path.join(NETLIST_DIR, "*.epro")))
    if not candidates:
        raise SystemExit("Aucune archive .epro dans le dossier netlist/")
    if len(candidates) > 1:
        print("Plusieurs .epro trouvees, utilisation de la plus recente :")
    return candidates[-1]


def parse_records(text: str) -> list:
    records = []
    for line in text.splitlines():
        line = line.strip().rstrip(",")
        if not line.startswith("[\""):
            continue
        try:
            records.append(json.loads(line))
        except json.JSONDecodeError:
            pass
    return records


class Archive:
    """Acces direct au contenu du .epro (archive zip EasyEDA Pro)."""

    def __init__(self, path: str):
        self.zf = zipfile.ZipFile(path)
        names = self.zf.namelist()
        self.sheets = sorted(n for n in names if n.startswith("SHEET/") and n.endswith(".esch"))
        self.symbol_paths = {os.path.basename(n)[:-5]: n for n in names
                             if n.startswith("SYMBOL/") and n.endswith(".esym")}
        project_name = next(n for n in names if n.endswith("project.json"))
        self.project = json.loads(self.zf.read(project_name).decode("utf-8"))
        self.devices = self.project.get("devices", {})
        self._symbol_cache: dict[str, list] = {}

    def read_text(self, name: str) -> str:
        return self.zf.read(name).decode("utf-8", errors="replace")

    def symbol_for_device(self, device_hash: str) -> str | None:
        device = self.devices.get(device_hash)
        if isinstance(device, dict):
            attributes = device.get("attributes")
            if isinstance(attributes, dict) and attributes.get("Symbol"):
                return attributes["Symbol"]
        return None

    def device_value(self, device_hash: str) -> str:
        device = self.devices.get(device_hash)
        if not isinstance(device, dict):
            return ""
        attributes = device.get("attributes") if isinstance(device.get("attributes"), dict) else {}
        return (attributes.get("Resistance") or attributes.get("Capacitance")
                or attributes.get("Value") or device.get("title") or "")

    def device_attrs(self, device_hash: str) -> dict:
        device = self.devices.get(device_hash)
        if isinstance(device, dict) and isinstance(device.get("attributes"), dict):
            return device["attributes"]
        return {}

    def symbol_pins(self, symbol_hash: str) -> list:
        """[{name, number, origin(x,y), end(x,y)}] pour un symbole."""
        if symbol_hash in self._symbol_cache:
            return self._symbol_cache[symbol_hash]
        pins = []
        path = self.symbol_paths.get(symbol_hash)
        if path:
            attrs = collections.defaultdict(dict)
            raw_pins = {}
            for rec in parse_records(self.read_text(path)):
                if rec[0] == "PIN":
                    raw_pins[rec[1]] = (rec[4], rec[5], rec[6], rec[7])
                elif rec[0] == "ATTR":
                    attrs[rec[2]][rec[3]] = rec[4]
            for pin_id, (x, y, length, angle) in raw_pins.items():
                kv = attrs.get(pin_id, {})
                name = str(kv.get("NAME") or kv.get("Name") or "")
                number = str(kv.get("NUMBER") or kv.get("Number") or "")
                radians = math.radians(angle or 0)
                end = (round(x + (length or 0) * math.cos(radians)),
                       round(y + (length or 0) * math.sin(radians)))
                pins.append({"name": name, "number": number,
                             "origin": (round(x), round(y)), "end": end})
        self._symbol_cache[symbol_hash] = pins
        return pins


def transform(px: float, py: float, cx: float, cy: float, rot, mirror) -> tuple:
    x, y = px, py
    if mirror:
        x = -x
    rot = (rot or 0) % 360
    if rot == 90:
        x, y = -y, x
    elif rot == 180:
        x, y = -x, -y
    elif rot == 270:
        x, y = y, -x
    return (round(cx + x), round(cy + y))


class UnionFind:
    def __init__(self):
        self.parent = {}

    def find(self, p):
        self.parent.setdefault(p, p)
        while self.parent[p] != p:
            self.parent[p] = self.parent[self.parent[p]]
            p = self.parent[p]
        return p

    def union(self, a, b):
        ra, rb = self.find(a), self.find(b)
        if ra != rb:
            self.parent[ra] = rb


def analyze_sheet(archive: Archive, sheet_path: str) -> dict:
    attrs = collections.defaultdict(dict)
    wires = {}
    components = {}
    page_name = os.path.basename(os.path.dirname(sheet_path))
    for rec in parse_records(archive.read_text(sheet_path)):
        if rec[0] == "ATTR":
            attrs[rec[2]][rec[3]] = rec[4]
            if rec[3] == "@Page Name":
                page_name = rec[4]
        elif rec[0] == "WIRE":
            wires[rec[1]] = rec[2]
        elif rec[0] == "COMPONENT":
            components[rec[1]] = {"part": rec[2], "x": rec[3], "y": rec[4],
                                  "rot": rec[5] if len(rec) > 5 else 0,
                                  "mirror": rec[6] if len(rec) > 6 else 0}

    uf = UnionFind()
    wire_points = {}
    for wire_id, segments in wires.items():
        points = []
        for segment in segments:
            for i in range(0, len(segment) - 1, 2):
                points.append((round(segment[i]), round(segment[i + 1])))
        for i in range(1, len(points)):
            uf.union(points[0], points[i])
        wire_points[wire_id] = points
    known_points = set(p for pts in wire_points.values() for p in pts)

    def resolve_symbol(comp_id: str) -> str | None:
        kv = attrs.get(comp_id, {})
        return kv.get("Symbol") or archive.symbol_for_device(kv.get("Device") or "")

    def pin_net_point(comp_id: str, pin: dict):
        comp = components[comp_id]
        for key in ("origin", "end"):
            point = transform(pin[key][0], pin[key][1],
                              comp["x"], comp["y"], comp["rot"], comp["mirror"])
            if point in known_points:
                return point
        return None

    # Noms de nets : etiquettes NET posees sur les fils
    names_by_root = collections.defaultdict(set)
    for owner_id, kv in attrs.items():
        if "NET" in kv and wire_points.get(owner_id):
            names_by_root[uf.find(wire_points[owner_id][0])].add(str(kv["NET"]))

    # Drapeaux : composants sans designator porteurs d'un nom de net
    # (ports nommes "Name=RS485_DI" et drapeaux d'alim type GND).
    flags = set()
    for comp_id, comp in components.items():
        kv = attrs.get(comp_id, {})
        if kv.get("Designator"):
            continue
        flag_name = kv.get("Name")
        if not flag_name:
            part = str(comp.get("part") or "")
            base = part[:-2] if part.endswith(".1") else part
            if base in POWER_FLAG_PARTS:
                flag_name = base
        if not flag_name:
            continue
        symbol_hash = resolve_symbol(comp_id)
        if not symbol_hash:
            continue
        for pin in archive.symbol_pins(symbol_hash):
            point = pin_net_point(comp_id, pin)
            if point is not None:
                flags.add(comp_id)
                names_by_root[uf.find(point)].add(str(flag_name))

    # Fusion des nets partageant un meme nom (etiquettes globales)
    roots_by_name = collections.defaultdict(list)
    for root, names in names_by_root.items():
        for name in names:
            roots_by_name[name].append(root)
    for name, roots in roots_by_name.items():
        for other in roots[1:]:
            uf.union(roots[0], other)
    names_by_root = collections.defaultdict(set)
    for name, roots in roots_by_name.items():
        names_by_root[uf.find(roots[0])].add(name)

    # Membres : broches des vrais composants (designator present)
    nets = collections.defaultdict(set)
    unresolved_components = []
    unmatched_pins = 0
    values = {}
    for comp_id, comp in components.items():
        kv = attrs.get(comp_id, {})
        designator = kv.get("Designator")
        if not designator or comp_id in flags:
            continue
        attrs_bom = archive.device_attrs(kv.get("Device") or "")
        values[designator] = {
            "valeur": archive.device_value(kv.get("Device") or ""),
            "mfr_part": str(attrs_bom.get("Manufacturer Part") or ""),
            "fabricant": str(attrs_bom.get("Manufacturer") or ""),
            "lcsc": str(attrs_bom.get("Supplier Part") or ""),
            "dans_bom": str(attrs_bom.get("Add into BOM") or "yes").lower() != "no",
        }
        symbol_hash = resolve_symbol(comp_id)
        if not symbol_hash or not archive.symbol_pins(symbol_hash):
            unresolved_components.append(designator)
            continue
        for pin in archive.symbol_pins(symbol_hash):
            point = pin_net_point(comp_id, pin)
            if point is None:
                unmatched_pins += 1
                continue
            names = names_by_root.get(uf.find(point))
            if not names:
                unmatched_pins += 1
                continue
            label = pin["name"] or pin["number"] or "?"
            net_name = "/".join(sorted(names))
            nets[net_name].add(f"{designator}.{label}")

    return {"page": page_name, "nets": nets, "values": values,
            "unmatched_pins": unmatched_pins,
            "unresolved_components": sorted(set(unresolved_components)),
            "component_count": sum(1 for c in components
                                   if attrs.get(c, {}).get("Designator"))}


def main():
    epro_path = find_epro()
    digest = hashlib.sha256(open(epro_path, "rb").read()).hexdigest()
    archive = Archive(epro_path)

    out = io.StringIO()
    out.write("# NETLIST - source de verite du cablage\n\n")
    out.write("> FICHIER GENERE - NE JAMAIS EDITER A LA MAIN.\n")
    out.write("> Toute affirmation de cablage (docs, code, discussions) doit se\n")
    out.write("> conformer a ce fichier. S'il contredit une doc, c'est la doc qui a tort.\n\n")
    out.write(f"- Archive source : `{os.path.basename(epro_path)}`\n")
    out.write(f"- SHA-256 archive : `{digest}`\n")
    out.write(f"- Genere le : {datetime.date.today().isoformat()} par `tools/extract_netlist.py`\n")
    out.write("- Regenerer apres toute mise a jour du schema : `py -3 tools/extract_netlist.py`\n")
    out.write("- Datasheets (archive commune) : " + DATASHEET_BASE_URL
              + " (nom = reference fabricant ; collecte geree dans le repo Tapis_chauffant)\n")

    for sheet_path in archive.sheets:
        result = analyze_sheet(archive, sheet_path)
        out.write(f"\n## Feuille `{result['page']}`\n\n")
        out.write(f"{result['component_count']} composants, {len(result['nets'])} nets nommes.\n\n")
        out.write("| Net | Broches connectees |\n|---|---|\n")
        for net_name in sorted(result["nets"], key=str.upper):
            members = ", ".join(sorted(result["nets"][net_name]))
            out.write(f"| `{net_name}` | {members} |\n")
        out.write("\n### BOM de la feuille\n\n")
        out.write("| Ref fabricant | Fabricant | Valeur | Qte | Designators | LCSC | Datasheet |\n")
        out.write("|---|---|---|---|---|---|---|\n")
        groupes = {}
        for designator, fiche in result["values"].items():
            if not fiche["dans_bom"]:
                continue
            cle = fiche["mfr_part"] or ("(sans ref) " + str(fiche["valeur"]))
            groupes.setdefault(cle, {"fiche": fiche, "designators": []})
            groupes[cle]["designators"].append(designator)
        for cle in sorted(groupes, key=str.upper):
            fiche = groupes[cle]["fiche"]
            desigs = ", ".join(sorted(groupes[cle]["designators"], key=lambda d: (d[0], len(d), d)))
            if fiche["mfr_part"]:
                lien = "[pdf](" + DATASHEET_BASE_URL + datasheet_filename(fiche["mfr_part"]) + ")"
            else:
                lien = ""
            out.write(f"| {fiche['mfr_part'] or '-'} | {fiche['fabricant'] or '-'} | {fiche['valeur'] or '-'} "
                      f"| {len(groupes[cle]['designators'])} | {desigs} | {fiche['lcsc'] or '-'} | {lien} |\n")
        out.write("\n### Limites d'extraction sur cette feuille\n\n")
        out.write(f"- broches sans net nomme (alims via drapeaux non tracees, NC, etc.) : {result['unmatched_pins']}\n")
        if result["unresolved_components"]:
            out.write("- composants sans symbole resolu (non traces) : "
                      + ", ".join(result["unresolved_components"]) + "\n")

    os.makedirs(os.path.dirname(OUTPUT_PATH), exist_ok=True)
    with open(OUTPUT_PATH, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(out.getvalue())
    print(f"NETLIST generee : {OUTPUT_PATH}")
    print(f"Archive : {os.path.basename(epro_path)} (sha256 {digest[:16]}...)")


if __name__ == "__main__":
    main()
