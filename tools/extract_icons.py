"""Extract the weapon HUD tiles from your own GTA Vice City PS2 disc.

Usage:  python extract_icons.py <MODELS folder of the mounted ISO> <output folder>
        e.g. python extract_icons.py F:\\MODELS Assets\\Weapons

Reads GTA3.DIR / GTA3.IMG and HUD.TXD, decodes the PS2-native 64x64 8-bit textures
(PSMT8 unswizzle + CLUT reorder, alpha 0-128 -> 0-255) and writes one PNG per weapon.
Needs Pillow.
"""
import os
import re
import struct
import sys

from PIL import Image

WEAPONS = ("brassknuckle screwdriver golfclub nitestick knifecur bat hammer cleaver machete katana "
           "chnsaw grenade teargas molotov colt45 python chromegun shotgspa buddyshot tec9 uzi "
           "ingramsl mp5lng m4 ruger sniper laser rocketla flame m60 minigun bomb camera").split()


def unswizzle8(src, w, h):
    out = bytearray(w * h)
    for y in range(h):
        for x in range(w):
            block = (y & ~0xF) * w + (x & ~0xF) * 2
            swap = (((y + 2) >> 2) & 1) * 4
            row = (((y & ~3) >> 1) + (y & 1)) & 7
            col = row * w * 2 + ((x + swap) & 7) * 4
            byte = ((y >> 1) & 1) + ((x >> 2) & 2)
            out[y * w + x] = src[block + col + byte]
    return out


def textures(data):
    """Yield (name, RGBA image) for each 64x64 8-bit texture in a PS2 TXD."""
    p = 0
    sig = struct.pack("<III", 64, 64, 8)
    while True:
        p = data.find(sig, p + 1)
        if p < 0:
            return
        names = re.findall(rb"[A-Za-z0-9_]{2,}", data[p - 0x50:p])
        name = names[-2].decode() if len(names) >= 2 else "?"   # texture name, then its mask name
        dsz = struct.unpack_from("<I", data, p + 0x30)[0]
        base = p + 0x4C
        pix = unswizzle8(data[base + 0x50:base + 0x50 + 0x1000], 64, 64)
        pal = data[base + dsz + 0x50:base + dsz + 0x450]
        cols = []
        for k in range(256):
            kk = (k & 0xE7) | ((k & 8) << 1) | ((k & 0x10) >> 1)
            r, g, b, a = pal[kk * 4:kk * 4 + 4]
            cols.append((r, g, b, min(255, a * 2)))
        im = Image.new("RGBA", (64, 64))
        im.putdata([cols[c] for c in pix])
        yield name, im


def main(models, out):
    os.makedirs(out, exist_ok=True)
    d = open(os.path.join(models, "GTA3.DIR"), "rb").read()
    entries = {}
    for i in range(0, len(d), 32):
        off, size = struct.unpack_from("<II", d, i)
        entries[d[i + 8:i + 32].split(b"\0")[0].decode("latin1").lower()] = (off, size)
    with open(os.path.join(models, "GTA3.IMG"), "rb") as img:
        for w in WEAPONS:
            if w + ".txd" not in entries:
                print("missing", w)
                continue
            off, size = entries[w + ".txd"]
            img.seek(off * 2048)
            for name, im in textures(img.read(size * 2048)):
                if name.lower() == w:
                    im.save(os.path.join(out, w + ".png"))
                    print("ok", w)
                    break
    for name, im in textures(open(os.path.join(models, "HUD.TXD"), "rb").read()):
        if name == "fist":
            im.save(os.path.join(out, "fist.png"))
            print("ok fist")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
