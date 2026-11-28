#!/usr/bin/env python3
"""Converte um .mtl de Wavefront num <nome>.materials.json de Aurora.

O .mtl e um formato de 1992 com nomes que ja nao querem dizer o que dizem -
'map_bump' costuma apontar para um normal map autorado, 'Ns' e um expoente de
brilho Phong e nao rugosidade. Este script traduz para o vocabulario de roles
que o motor usa, em vez de o motor ter de perceber .mtl.

    python3 tools/mtl_to_materials.py assets/models/sponza/sponza.mtl

Escreve <mesmo caminho>.materials.json ao lado do .mtl, que e onde o
MeshManager o procura.
"""

import argparse
import json
import math
import os
import sys


def shininess_to_roughness(ns):
    """Ns (expoente especular Phong) -> roughness aproximada.

    Conversao habitual: alpha = sqrt(2/(Ns+2)). Nao e exacta - sao modelos
    diferentes - mas poe cada superficie na zona certa em vez de deixar tudo
    no mesmo valor.
    """
    ns = max(float(ns), 0.0)
    return max(0.04, min(1.0, math.sqrt(2.0 / (ns + 2.0))))


def parse_mtl(path):
    materials = []
    current = None
    with open(path, "r", errors="replace") as fh:
        for raw in fh:
            line = raw.strip()
            if not line or line.startswith("#"):
                continue
            parts = line.split(None, 1)
            key = parts[0]
            val = parts[1].strip() if len(parts) > 1 else ""

            if key == "newmtl":
                current = {"name": val}
                materials.append(current)
            elif current is None:
                continue
            elif key in ("Kd", "Ks", "Ke"):
                try:
                    current[key] = [float(v) for v in val.split()[:3]]
                except ValueError:
                    pass
            elif key == "Ns":
                try:
                    current["Ns"] = float(val.split()[0])
                except ValueError:
                    pass
            elif key in ("map_Kd", "map_bump", "bump", "map_Ks", "map_d", "map_Ka"):
                # Alguns exportadores metem opcoes antes do ficheiro
                # (ex: "map_bump -bm 1.0 textura.tga"); o nome e o ultimo campo.
                current[key] = val.split()[-1].replace("\\", "/")
    return materials


def convert(mtl_path, texture_dir="textures"):
    out = []
    for m in parse_mtl(mtl_path):
        entry = {"name": m["name"]}

        kd = m.get("Kd", [1.0, 1.0, 1.0])
        entry["diffuse"] = [round(c, 4) for c in kd]

        ke = m.get("Ke")
        if ke and any(c > 0.0 for c in ke):
            entry["emissive"] = [round(c, 4) for c in ke]

        entry["metallic"] = 0.0     # Sponza nao tem metais
        entry["roughness"] = round(shininess_to_roughness(m.get("Ns", 10.0)), 3)

        units = []
        albedo = m.get("map_Kd") or m.get("map_Ka")
        if albedo:
            units.append({"texture": "%s/%s" % (texture_dir, albedo), "role": "albedo"})

        # 'map_bump' aqui aponta para _ddn, que ja e tangent-space normal map.
        normal = m.get("map_bump") or m.get("bump")
        if normal:
            units.append({"texture": "%s/%s" % (texture_dir, normal), "role": "normal"})

        spec = m.get("map_Ks")
        if spec:
            units.append({"texture": "%s/%s" % (texture_dir, spec), "role": "specular"})

        if units:
            entry["texture_units"] = units

        # map_d = mascara de recorte (folhas, correntes). Registado para o dia
        # em que houver alpha testing; hoje o motor ainda nao o consome.
        if m.get("map_d"):
            entry["_alpha_mask"] = "%s/%s" % (texture_dir, m["map_d"])

        out.append(entry)
    return {"materials": out}


def main():
    ap = argparse.ArgumentParser(description=".mtl -> .materials.json")
    ap.add_argument("mtl")
    ap.add_argument("-o", "--output", default=None)
    ap.add_argument("--texture-dir", default="textures",
                    help="prefixo das texturas, relativo ao .obj (por omissao: textures)")
    args = ap.parse_args()

    data = convert(args.mtl, args.texture_dir)
    out_path = args.output or (os.path.splitext(args.mtl)[0] + ".materials.json")
    with open(out_path, "w") as fh:
        json.dump(data, fh, indent=2)

    masked = sum(1 for m in data["materials"] if "_alpha_mask" in m)
    print("%s -> %s  (%d materiais, %d com mascara de alpha)"
          % (args.mtl, out_path, len(data["materials"]), masked))


if __name__ == "__main__":
    main()
