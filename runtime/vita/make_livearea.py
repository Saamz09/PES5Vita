"""
Génère les images LiveArea du paquet Vita (sce_sys/) : icône 128x128, fond 840x500,
image de démarrage 280x158 et template.xml. Visuels originaux et sobres (texte seul),
en PNG à palette 8 bits comme l'attend la Vita.

Usage : python -I runtime/vita/make_livearea.py <dossier de sortie sce_sys>
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont


def font(size):
    for name in ("arialbd.ttf", "arial.ttf", "DejaVuSans-Bold.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default()


def card(w, h, lines, out):
    im = Image.new("RGB", (w, h), (18, 70, 40))
    d = ImageDraw.Draw(im)
    for y in range(0, h, 16):                                   # bandes de tonte stylisées
        if (y // 16) % 2:
            d.rectangle([0, y, w, y + 15], fill=(22, 82, 47))
    total = sum(s for _, s in lines) + 8 * (len(lines) - 1)
    y = (h - total) // 2
    for text, size in lines:
        f = font(size)
        tw = d.textlength(text, font=f)
        d.text(((w - tw) / 2, y), text, font=f, fill=(240, 240, 230))
        y += size + 8
    im.convert("P", palette=Image.ADAPTIVE, colors=256).save(out, optimize=True)


def main():
    out = sys.argv[1]
    os.makedirs(os.path.join(out, "livearea", "contents"), exist_ok=True)
    card(128, 128, [("PES 5", 34), ("portage", 18)], os.path.join(out, "icon0.png"))
    card(840, 500, [("PES 5", 96), ("portage PS2VITA", 40)], os.path.join(out, "livearea", "contents", "bg.png"))
    card(280, 158, [("PES 5", 44), ("portage", 22)], os.path.join(out, "livearea", "contents", "startup.png"))
    with open(os.path.join(out, "livearea", "contents", "template.xml"), "w", encoding="utf-8") as f:
        f.write('<?xml version="1.0" encoding="utf-8"?>\n'
                '<livearea style="a1" format-ver="01.00" content-rev="1">\n'
                '  <livearea-background>\n    <image>bg.png</image>\n  </livearea-background>\n'
                '  <gate>\n    <startup-image>startup.png</startup-image>\n  </gate>\n'
                '</livearea>\n')
    print("LiveArea ->", out)


if __name__ == "__main__":
    main()
