#!/usr/bin/env python3
"""Gera um normal map a partir de uma textura difusa.

A luminancia da imagem e tratada como altura e derivada com um filtro Sobel;
o gradiente da o declive em X e Y e a normal sai dai. Nao e fisicamente
correcto - a cor de um difuso nao e altura - mas e a tecnica habitual para dar
relevo a texturas antigas que nunca trouxeram normal map, e le muito melhor do
que uma superficie perfeitamente lisa.

Usa so Pillow (sem numpy).

    python3 tools/make_normalmap.py textura.tga
    python3 tools/make_normalmap.py textura.tga -o saida.png -s 3.0 --blur 1

Convencao de saida: tangent space OpenGL (+Y para cima), RGB = normal*0.5+0.5,
que e o que assets/shaders/standard.frag espera em uNormalTex.
"""

import argparse
import math
import os
import sys

try:
    from PIL import Image, ImageFilter
except ImportError:
    sys.exit("Precisa do Pillow:  pip install Pillow")


# Sobel 3x3. offset=128 poe o zero a meio da gama para o sinal sobreviver ao
# clamp de 0..255 do Pillow; scale comprime o maximo teorico (4*255) para
# dentro de +-127.
_SOBEL_SCALE = 8.0
_SOBEL_X = ImageFilter.Kernel((3, 3), [-1, 0, 1,
                                       -2, 0, 2,
                                       -1, 0, 1], scale=_SOBEL_SCALE, offset=128)
_SOBEL_Y = ImageFilter.Kernel((3, 3), [-1, -2, -1,
                                        0,  0,  0,
                                        1,  2,  1], scale=_SOBEL_SCALE, offset=128)


def make_normal_map(path, strength=2.0, blur=0.0, invert_y=False):
    src = Image.open(path)
    # 'L' = luminancia. Um difuso colorido vira altura: zonas claras ficam
    # altas, escuras ficam baixas.
    height = src.convert("L")

    if blur > 0.0:
        # Texturas com ruido/grao geram normais aos saltos; desfocar um pouco
        # antes de derivar da um relevo legivel em vez de areia.
        height = height.filter(ImageFilter.GaussianBlur(blur))

    gx = height.filter(_SOBEL_X).load()
    gy = height.filter(_SOBEL_Y).load()

    w, h = height.size
    out = Image.new("RGB", (w, h))
    dst = out.load()

    for y in range(h):
        for x in range(w):
            # De volta a valores com sinal, normalizados para -1..1.
            dx = (gx[x, y] - 128) / 127.0 * strength
            dy = (gy[x, y] - 128) / 127.0 * strength
            if invert_y:
                dy = -dy

            # A normal e perpendicular ao declive. Z=1 mantem a normal a
            # apontar para fora; strength inclina-a mais ou menos.
            nx, ny, nz = -dx, -dy, 1.0
            inv = 1.0 / math.sqrt(nx * nx + ny * ny + nz * nz)
            nx *= inv
            ny *= inv
            nz *= inv

            dst[x, y] = (int((nx * 0.5 + 0.5) * 255.0 + 0.5),
                         int((ny * 0.5 + 0.5) * 255.0 + 0.5),
                         int((nz * 0.5 + 0.5) * 255.0 + 0.5))
    return out


def main():
    ap = argparse.ArgumentParser(description="Difuso -> normal map")
    ap.add_argument("input", help="textura difusa (tga/png/jpg/...)")
    ap.add_argument("-o", "--output", default=None,
                    help="ficheiro de saida (por omissao: <input>_n.png)")
    ap.add_argument("-s", "--strength", type=float, default=2.0,
                    help="intensidade do relevo (1=subtil, 4=forte). 2.0 por omissao")
    ap.add_argument("--blur", type=float, default=0.0,
                    help="desfocar a altura antes de derivar, para texturas ruidosas")
    ap.add_argument("--invert-y", action="store_true",
                    help="convencao DirectX (-Y). Por omissao e OpenGL (+Y)")
    args = ap.parse_args()

    out_path = args.output
    if not out_path:
        stem, _ = os.path.splitext(args.input)
        out_path = stem + "_n.png"

    img = make_normal_map(args.input, args.strength, args.blur, args.invert_y)
    img.save(out_path)
    print("%s -> %s  (%dx%d, strength=%.1f%s)"
          % (args.input, out_path, img.size[0], img.size[1], args.strength,
             ", blur=%.1f" % args.blur if args.blur else ""))


if __name__ == "__main__":
    main()
