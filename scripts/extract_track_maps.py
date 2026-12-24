#!/usr/bin/env python3
"""Extract the per-event track map images from an extracted Need for Speed:
Most Wanted (Xbox 360) game dump:

    python3 scripts/extract_track_maps.py "<dump>/NFS"
    python3 scripts/extract_track_maps.py "<dump>/NFS" --out some/folder

Writes one 512x512 PNG per race event, named <event id>.png (e.g. 3.1.1.png,
14.2.3.png; reverse routes keep their suffix: 3.1.1.r.png), by default into
docs/track_maps. The textures are 1024x1024; the PNGs are halved to 512x512
with bilinear filtering. Needs numpy and Pillow.

Each race's map is the texture TRACK_MAP_<event id>: CalcLanguageHash(
"TRACK_MAP_", race) in the GameCube reference uiTrackMapStreamer.cpp, i.e.
FEHashUpper of the event id with '.' as '_' ("TRACK_MAP_3_1_1"). The maps are
in the streaming texture pack TRACKS\\L2RA\\TrackMaps.bin (a 0xB3300000
BCHUNK_TEXTURE_PACK, little-endian chunks):

  - 0xB3310000 TEXTURE_PACK_INFO: 0x33310001 the TexturePackHeader ("TRACKMAPS"),
    0x33310002 name-hash keys (8 bytes each), 0x33310003 the eStreamingEntry
    table (24 bytes each: NameHash, ChunkByteOffset, ChunkByteSize,
    UncompressedSize, UserFlags, Flags, RefCount, ChunkData; the offsets are
    from the start of the pack file).
  - 0xB3320000 TEXTURE_PACK_DATA: 0x33320003 is the blob the entries point into.
    An entry is a JDLZ block (the runtime's Jdlz() in texture_override.cpp):
    it unpacks to the 1024x1024 DXT1 (BC1) image, 524288 bytes, then its
    TextureInfo (0x7C bytes, Texture.hpp: DebugName, Width/Height,
    ImageCompressionType 34 = TEXCOMP_DXTC1, 1 mip level) and 0x20 more bytes.

The image bytes are in Xenos "tiled 2D" layout with 8in16 endianness: the
tiled2D() address formula and swapWord(..., 1) of the renderer's untile compute
shader (runtime/gpu/renderer.cpp), applied here on the CPU before a plain BC1
decode. Read linearly the same bytes are noise.

Only names, ids and image data are printed, no game content is embedded.
"""
import argparse
import os
import struct
import sys

import numpy as np
from PIL import Image

import extract_race_ids

CHUNK_TEXTURE_PACK = 0xB3300000
CHUNK_PACK_INFO = 0xB3310000
CHUNK_INFO_ENTRIES = 0x33310003
TEXCOMP_DXTC1 = 34
TEXTURE_INFO_SIZE = 0x7C
TEXTURE_PLAT_TAIL = 0x20  # after TextureInfo, still inside the decompressed block
DEFAULT_PACK = "TRACKS\\L2RA\\TrackMaps.bin"
OUTPUT_SIZE = 512  # the textures are 1024x1024; written halved, bilinear filtered


def jdlz(src):
    """JDLZ: header 16 bytes, u32 uncompressed size at +8, compressed size at +12."""
    if src[:4] != b"JDLZ":
        raise ValueError("not a JDLZ block")
    usize, csize = struct.unpack_from("<II", src, 8)
    if csize > len(src) or usize > (64 << 20):
        raise ValueError("bad JDLZ header")
    out = bytearray(usize)
    i, n = 16, 0
    f1 = f2 = 1
    while i < csize and n < usize:
        if f1 == 1:
            f1 = src[i] | 0x100
            i += 1
        if f2 == 1 and i < csize:
            f2 = src[i] | 0x100
            i += 1
        if i >= csize:
            break
        if f1 & 1:
            if i + 2 > csize:
                raise ValueError("JDLZ match overruns the block")
            if f2 & 1:
                length = (src[i + 1] | ((src[i] & 0xF0) << 4)) + 3
                distance = (src[i] & 0x0F) + 1
            else:
                distance = (src[i + 1] | ((src[i] & 0xE0) << 3)) + 17
                length = (src[i] & 0x1F) + 3
            i += 2
            if distance > n:
                raise ValueError("JDLZ distance before the output start")
            for _ in range(length):
                if n >= usize:
                    break
                out[n] = out[n - distance]
                n += 1
            f2 >>= 1
        else:
            out[n] = src[i]
            i += 1
            n += 1
        f1 >>= 1
    if n != usize:
        raise ValueError("JDLZ block short: %d of %d bytes" % (n, usize))
    return bytes(out)


def parse_texture_pack(blob):
    """TRACKS\\L2RA\\TrackMaps.bin: name hash -> (chunk offset, chunk size, uncompressed size)."""
    if struct.unpack_from("<I", blob, 0)[0] != CHUNK_TEXTURE_PACK:
        raise SystemExit("%s is not a 0xB3300000 texture pack" % DEFAULT_PACK)
    table = None
    pos = 8
    while pos + 8 <= len(blob):
        cid, size = struct.unpack_from("<II", blob, pos)
        if cid == CHUNK_PACK_INFO:
            p = pos + 8
            while p + 8 <= pos + 8 + size:
                ccid, csize = struct.unpack_from("<II", blob, p)
                if ccid == CHUNK_INFO_ENTRIES:
                    table = (p + 8, csize)
                p += 8 + csize
        pos += 8 + size
    if table is None:
        raise SystemExit("no 0x33310003 streaming entry table in %s" % DEFAULT_PACK)
    base, size = table
    entries = {}
    for i in range(size // 0x18):
        nh, off, csize, usize, _uflags, _flags, _refc, _ptr = struct.unpack_from("<IIiiBBHI", blob, base + i * 0x18)
        entries[nh] = (off, csize, usize)
    return entries


def tiled_offsets(bw, bh, pitch, bpp_log2):
    """tiled2D() of the renderer's untile shader: byte offset of each block of a tiled texture.

    bw, bh: blocks; pitch: pitch in blocks, 32-aligned; bpp_log2: log2 of the bytes per block."""
    x = np.arange(bw, dtype=np.uint32)[None, :]
    y = np.arange(bh, dtype=np.uint32)[:, None]
    outer = (((y >> 5) * (pitch >> 5)) + (x >> 5)) << 6
    inner = (((y >> 1) & 7) << 3) | (x & 7)
    oi = (outer | inner) << bpp_log2
    bank = (y >> 4) & 1
    pipe = ((x >> 3) & 3) ^ (((y >> 3) & 1) << 1)
    return ((y & 1) << 4) | (pipe << 6) | (bank << 11) | (oi & 0xF) | (((oi >> 4) & 1) << 5) \
        | (((oi >> 5) & 7) << 8) | ((oi >> 8) << 12)


def swap8in16(v):
    """swapWord(v, 1) of the untile shader (Xenos endianness 8in16)."""
    return ((v & 0x00FF00FF) << 8) | ((v >> 8) & 0x00FF00FF)


def decode_dxt1(image, w, h):
    """Tiled, 8in16-endian BC1 image data -> (rgb uint8 [h,w,3], opaque bool)."""
    bw, bh = w // 4, h // 4
    pitch = (bw + 31) & ~31
    words = np.frombuffer(image, dtype="<u4", count=len(image) // 4)
    at = (tiled_offsets(bw, bh, pitch, 3) >> 2).astype(np.intp)  # 8 bytes (2 words) a block
    w0 = swap8in16(words[at])
    w1 = swap8in16(words[at + 1])
    c0 = w0 & 0xFFFF
    c1 = w0 >> 16

    def rgb565(c):
        r = (c >> 11) & 31
        g = (c >> 5) & 63
        b = c & 31
        return np.stack([(r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2)], -1).astype(np.int32)

    p0 = rgb565(c0)
    p1 = rgb565(c1)
    four = (c0 > c1)[..., None]
    p2 = np.where(four, (2 * p0 + p1) // 3, (p0 + p1) // 2)
    p3 = np.where(four, (p0 + 2 * p1) // 3, 0)
    pal = np.stack([p0, p1, p2, p3], axis=2)  # [bh,bw,4,3]
    sel = (w1[..., None] >> (2 * np.arange(16, dtype=np.uint32))) & 3  # [bh,bw,16], pixel k = row k//4, col k%4
    rgb = np.take_along_axis(pal, np.broadcast_to(sel[..., None], sel.shape + (3,)).astype(np.intp), axis=2)  # [bh,bw,16,3]
    rgb = rgb.reshape(bh, bw, 4, 4, 3).transpose(0, 2, 1, 3, 4).reshape(h, w, 3).astype(np.uint8)
    # In a c0 <= c1 block index 3 is transparent (BC1 punch-through); map rows are fully opaque.
    clear = (~(c0 > c1)[..., None]) & (sel == 3)
    opaque = not bool(clear.any())
    return rgb, opaque


def decode_map(block):
    """One decompressed streaming entry -> (debug name, w, h, rgb, opaque)."""
    ti = block[len(block) - TEXTURE_PLAT_TAIL - TEXTURE_INFO_SIZE : len(block) - TEXTURE_PLAT_TAIL]
    name = ti[0xC:0x24].split(b"\0", 1)[0].decode("latin1")
    w, h = struct.unpack_from("<hh", ti, 0x44)
    comp = ti[0x4A]
    mips = struct.unpack_from("<b", ti, 0x4E)[0]
    image_size = w * h // 2  # DXT1: 8 bytes per 4x4 block
    if comp != TEXCOMP_DXTC1 or mips != 1 or image_size != len(block) - TEXTURE_PLAT_TAIL - TEXTURE_INFO_SIZE:
        raise SystemExit("%s: unexpected texture (%dx%d, compression %d, %d mips, %d bytes)" % (name, w, h, comp, mips, len(block)))
    rgb, opaque = decode_dxt1(block[:image_size], w, h)
    return name, w, h, rgb, opaque


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("nfs", help="the extracted dump's NFS folder (with ZDIR.BIN)")
    ap.add_argument("--out", default=os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "docs", "track_maps"),
                    help="output folder (default: docs/track_maps next to the script)")
    args = ap.parse_args()

    arc = extract_race_ids.Archive(args.nfs)
    races = extract_race_ids.parse_races(arc.read("GLOBAL\\GAMEPLAY.BIN"))
    pack = arc.read(DEFAULT_PACK)
    entries = parse_texture_pack(pack)
    os.makedirs(args.out, exist_ok=True)

    events = sorted({r["event_id"] for r in races}, key=lambda e: extract_race_ids.sort_key({"event_id": e}))
    written, missing, cleared = 0, [], []
    for event_id in events:
        label = "TRACK_MAP_" + event_id.upper().replace(".", "_")
        ent = entries.get(extract_race_ids.fe_hash_upper(label))
        if ent is None:
            missing.append(event_id)
            continue
        off, csize, usize = ent
        block = jdlz(pack[off : off + csize])
        if len(block) != usize:
            raise SystemExit("%s: unpacked %d bytes, entry says %d" % (event_id, len(block), usize))
        name, w, h, rgb, opaque = decode_map(block)
        if name.upper() != label:
            raise SystemExit("%s: entry is %s" % (event_id, name))
        Image.fromarray(rgb, "RGB").resize((OUTPUT_SIZE, OUTPUT_SIZE), Image.Resampling.BILINEAR) \
            .save(os.path.join(args.out, event_id + ".png"), optimize=True)
        written += 1
        if not opaque:
            cleared.append(event_id)
        print("%-10s %s %dx%d -> %dx%d%s" % (event_id, name, w, h, OUTPUT_SIZE, OUTPUT_SIZE,
                                             "" if opaque else " (has transparent texels)"), flush=True)

    total = sum(os.path.getsize(os.path.join(args.out, e + ".png")) for e in events if e not in missing)
    print("\n%d maps written to %s (%.1f MB)" % (written, args.out, total / 1048576.0))
    if cleared:
        print("with transparent texels: %s" % ", ".join(cleared))
    if missing:
        print("%d events have no TRACK_MAP texture: %s" % (len(missing), ", ".join(missing)))


if __name__ == "__main__":
    main()
