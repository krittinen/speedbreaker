#!/usr/bin/env python3
"""Extract the game's track numbers and race event ids from an extracted
Need for Speed: Most Wanted (Xbox 360) game dump:

    python3 scripts/extract_race_ids.py "<dump>/NFS"            # markdown tables
    python3 scripts/extract_race_ids.py "<dump>/NFS" --csv      # one line per race

The argument is the folder holding the disc's NFS/ZDIR.BIN (the dump's
NFS folder, or SpeedBreaker's data/game/NFS in a portable install).

NFSMW_SKIPFE_TRACK is a TrackInfo number; NFSMW_SKIPFE_RACE is a race event
id (the GRaceDatabase name, e.g. "3.1.1"). The data comes from three files
inside the big-file archive (ZDIR.BIN: one 24-byte little-endian record per
file -- file name hash, ZZDATA number, first 2048-byte sector, size):

  - GLOBAL\\GLOBALB.BUN  bChunk 0x00034201, the TrackInfo table (18 entries of
                         0x120 bytes, little-endian fields -- the game's loader
                         byte-swaps them). See TrackInfo.hpp in the GameCube
                         reference decompilation for the field layout.
  - GLOBAL\\GAMEPLAY.BIN  AttribSys VPAK of 272 gameplay vaults ("3_1_1_circuit",
                         "race_bin_01", ...). A vault's .vlt holds "gameplay"
                         class attribute collections (CollectionLoadData and
                         AttribEntry, AttribCollection.cpp) whose pointers are
                         fixed up by the .vlt's PtrN chunk against the vault's
                         .bin ("StrE") string blob. The collections with an
                         EventID attribute are the races. Attribute keys are
                         the Hash::gameplay constants of gameplay.h.
  - LANGUAGES\\ENGLISH.BIN the localisation table (LoaderLanguage,
                         Localize.cpp). CalcLanguageHash("TRACKNAME_", race) is
                         FEHashUpper("TRACKNAME_" + event id with '.' -> '_'),
                         and the strings are WideCharHistogram-packed.

Only names, ids and numbers are printed, no game content.
"""
import argparse
import mmap
import os
import re
import struct

# Hash::gameplay attribute keys (GameCube reference gameplay.h).
ATTR_EVENT_ID = 0xA78403EC
ATTR_NAME = 0x3E225EC1
ATTR_REGION = 0xCB01E454
ATTR_EVENT_ICON_TYPE = 0x0F6BCDE1
ATTR_NUM_LAPS = 0x0EBDC165
ATTR_RACE_LENGTH = 0x7C11C52E
ATTR_GAMEPLAY_VAULT = 0x93FD9FDA

# CollectionLoadData type keys (the "types" array of a collection).
TYPE_TEXT = 0xA3F0C234
TYPE_INT32 = 0x5763DA41
TYPE_FLOAT = 0x3C16EC5E
TYPE_BOOL = 0x064BEC37

# Chunk ids.
CHUNK_TRACK_INFOS = 0x00034201
CHUNK_LANGUAGE = 0x00039000

# Race template keys (gameplay_hash.h key_*): the collection's parent.
RACE_CLASSES = {
    0x164A86F5: "p2p",
    0x1B298A8B: "lapknockout",
    0x2118EFDB: "circuit",
    0x45E21DDD: "basicrace",
    0x489DACC5: "drag",
    0x63FAF9C3: "tollboothrace",
    0x77106534: "challengerace",
    0x8D217DC7: "speedtraprace",
}

TRACK_USAGE = [
    (1, "circuit"), (2, "drag"), (4, "sprint"), (8, "drift"), (16, "free run"),
    (32, "tournament"), (64, "lap knockout"), (128, "smokeshow"),
    (256, "cash knockout"), (512, "party"), (1024, "carshow"),
    (2048, "short track"), (4096, "street cross"), (8192, "racing league"),
]


def name_hash(path):
    """bFileGetFilenameHash: upper-case, '/' -> '\\', h = h * 33 + c."""
    h = 0xFFFFFFFF
    for ch in path.encode("ascii"):
        if ch == 0x2F:
            ch = 0x5C
        if 0x61 <= ch <= 0x7A:
            ch -= 32
        h = (h * 33 + ch) & 0xFFFFFFFF
    return h


def fe_hash_upper(text):
    """FEHashUpper (FEList.cpp)."""
    h = 0xFFFFFFFF
    for ch in text.encode("latin1"):
        if 0x61 <= ch <= 0x7A:
            ch -= 32
        h = (h + ((h << 5) & 0xFFFFFFFF) + ch) & 0xFFFFFFFF
    return h


class Archive:
    """The disc's NFS/ZDIR.BIN + ZZDATA<n>.BIN files."""

    def __init__(self, folder):
        with open(os.path.join(folder, "ZDIR.BIN"), "rb") as f:
            directory = f.read()
        self.entries = {}
        for i in range(len(directory) // 24):
            h, fileno, local, total, size, checksum = struct.unpack_from("<IiiiiI", directory, i * 24)
            self.entries[h] = (fileno, local, size)
        self.folder = folder
        self._mm = {}

    def _map(self, fileno):
        if fileno not in self._mm:
            f = open(os.path.join(self.folder, "ZZDATA%d.BIN" % fileno), "rb")
            self._mm[fileno] = (f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ))
        return self._mm[fileno][1]

    def read(self, path):
        fileno, local, size = self.entries[name_hash(path)]
        mm = self._map(fileno)
        return mm[local * 2048 : local * 2048 + size]


def parse_track_infos(blob):
    """TrackInfo::LoaderTrackInfo: bChunk { u32 id, u32 size } then TrackInfo entries."""
    pat = struct.pack("<I", CHUNK_TRACK_INFOS)
    pos = 0
    while True:
        i = blob.find(pat, pos)
        if i < 0:
            raise SystemExit("no TrackInfo chunk in GLOBAL\\GLOBALB.BUN")
        pos = i + 1
        size = struct.unpack_from("<I", blob, i + 4)[0]
        if size and size % 0x120 == 0 and all(32 <= b < 127 or b == 0 for b in blob[i + 8 : i + 8 + 32]):
            break
    data = blob[i + 8 : i + 8 + size]

    def cstr(b):
        return b.split(b"\0", 1)[0].decode("latin1", "replace")

    tracks = []
    for n in range(size // 0x120):
        e = data[n * 0x120 : (n + 1) * 0x120]
        track = {
            "name": cstr(e[0:32]),
            "directory": cstr(e[0x20:0x40]),
            "region": cstr(e[0x40:0x48]),
            "region_dir": cstr(e[0x48:0x68]),
            "location_number": struct.unpack_from("<i", e, 0x68)[0],
            "location_dir": cstr(e[0x6C:0x7C]),
            "location_name": struct.unpack_from("<i", e, 0x7C)[0],
            "is_valid": e[0x84],
            "point2point": e[0x85],
            "reverse_exists": e[0x86],
            "track_number": struct.unpack_from("<h", e, 0x8A)[0],
            "same_as": struct.unpack_from("<h", e, 0x8C)[0],
            "usage_flags": struct.unpack_from("<I", e, 0x94)[0],
            "length": struct.unpack_from("<I", e, 0x98)[0],
            "time_fwd": struct.unpack_from("<f", e, 0x9C)[0],
            "time_rev": struct.unpack_from("<f", e, 0xA0)[0],
        }
        tracks.append(track)
    return tracks


def parse_vault(vpak, entry):
    """One VPAK entry: .vlt chunks -> exports -> CollectionLoadData collections."""
    nmoff, binsize, vltsize, binoff, vltoff = entry
    base = vltoff
    chunks = {}
    pos = 0
    while pos < vltsize:
        t, s = struct.unpack_from(">II", vpak, base + pos)
        chunks[struct.pack(">I", t).decode("latin1")] = (pos, s)
        if s < 8:
            break
        pos += s
    fix = {}
    if "PtrN" in chunks:
        pp, ps = chunks["PtrN"]
        for i in range((ps - 8) // 12):
            fo, ptype, pidx, ex = struct.unpack_from(">IHHI", vpak, base + pp + 8 + i * 12)
            fix[fo] = (ptype, pidx, ex)
    cols = []
    if "ExpN" not in chunks:
        return cols
    ep, _ = chunks["ExpN"]
    count = struct.unpack_from(">I", vpak, base + ep + 8)[0]
    for k in range(count):
        ee = struct.unpack_from(">IIIII", vpak, base + ep + 12 + k * 0x14)
        doff, dlen = ee[4], ee[3]
        if doff + dlen > vltsize:
            continue
        key, cls, parent, reserve, shift, ne, nt, layout = struct.unpack_from(">IIIIIIII", vpak, base + doff)
        if nt > 64 or ne > 512:
            continue
        pp = doff + 0x20
        types = struct.unpack_from(">%dI" % nt, vpak, base + pp)
        pp += nt * 4
        attrs = {}
        for j in range(ne):
            fo = pp + j * 12
            k2, dval, mtype, nf, ef = struct.unpack_from(">IIHBB", vpak, base + fo)
            tkey = types[mtype] if mtype < nt else 0
            fx = fix.get(fo + 4)
            if tkey == TYPE_TEXT:
                if fx and fx[0] == 3 and fx[1] == 1:
                    p = binoff + fx[2]
                    attrs[k2] = vpak[p:].split(b"\0", 1)[0].decode("latin1", "replace")
                else:
                    attrs[k2] = ""
            elif tkey == TYPE_FLOAT:
                attrs[k2] = struct.unpack(">f", struct.pack(">I", dval))[0]
            elif tkey == TYPE_INT32:
                attrs[k2] = struct.unpack(">i", struct.pack(">I", dval))[0]
            elif tkey == TYPE_BOOL:
                attrs[k2] = dval & 0xFF
            else:
                attrs[k2] = dval
        cols.append({"vault": k, "key": key, "parent": parent, "attrs": attrs})
    return cols


def parse_races(blob):
    """The gameplay vault pack: every collection with an EventID is a race."""
    magic, num, stroff, strsize = struct.unpack_from("<4sIII", blob, 0)
    if magic != b"VPAK":
        raise SystemExit("GLOBAL\\GAMEPLAY.BIN is not a VPAK")
    races = []
    seen = set()
    for i in range(num):
        entry = struct.unpack_from("<IIIII", blob, 16 + i * 0x14)
        for col in parse_vault(blob, entry):
            ev = col["attrs"].get(ATTR_EVENT_ID, "")
            if not isinstance(ev, str) or not ev:
                continue
            if col["key"] in seen:
                continue
            seen.add(col["key"])
            a = col["attrs"]
            races.append({
                "event_id": ev,
                "name": a.get(ATTR_NAME, ""),
                "vault": a.get(ATTR_GAMEPLAY_VAULT, ""),
                "region": a.get(ATTR_REGION, ""),
                "icon": a.get(ATTR_EVENT_ICON_TYPE, ""),
                "laps": a.get(ATTR_NUM_LAPS),
                "length": a.get(ATTR_RACE_LENGTH),
                "parent": col["parent"],
            })
    return races


def parse_language(blob):
    """LoaderLanguage: chunk 0x39000, LanguageChunkHeader at +8."""
    if struct.unpack_from("<I", blob, 0)[0] != CHUNK_LANGUAGE:
        raise SystemExit("not a language chunk")
    hpos, nrec, recpos, strpos = struct.unpack_from("<IIII", blob, 8)
    hist = 8 + hpos
    nent = struct.unpack_from("<i", blob, hist)[0]
    entries = struct.unpack_from("<%dH" % nent, blob, hist + 4)
    rec = 8 + recpos
    strbase = 8 + strpos
    records = {}
    for i in range(nrec):
        h, off = struct.unpack_from("<II", blob, rec + i * 8)
        records[h] = strbase + off

    def unpack(p):
        out = []
        i = 0
        while True:
            ch = p[i]
            nxt = i + 1
            res = ch
            if ch & 0x80:
                lookup = entries[ch]
                res = lookup
                if lookup < 0x80 and lookup != 0:
                    nb = p[nxt]
                    nxt = i + 2
                    res = entries[lookup * 0x80 + nb - 0x80] if nb & 0x80 else 0
                if res == 0:
                    res = 0x5F
            out.append(res)
            if res == 0:
                break
            i = nxt
            if i >= len(p):
                break
        return "".join(chr(c) for c in out[:-1])

    def lookup(label):
        p = records.get(label)
        return None if p is None else unpack(blob[p : p + 400])

    return lookup


def kind_of(vault_name, event_id):
    """Route kind from the gameplay vault name (3_1_1_circuit -> circuit)."""
    rest = re.sub(r"^\d+_\d+_\d+_", "", vault_name)
    reverse = event_id.endswith(".r") or rest.lower().startswith("r_")
    if reverse and rest.lower().startswith("r_"):
        rest = rest[2:]
    rest = rest.lower()
    for suffix, kind in (("lap_ko", "lap knockout"), ("lapknockout", "lap knockout"),
                         ("knockout", "knockout"), ("speedtraprace", "speedtrap"),
                         ("speedtrap_race", "speedtrap"), ("speedtrap", "speedtrap"),
                         ("tollbooth", "tollbooth"), ("circuit", "circuit"),
                         ("sprint", "sprint"), ("p2p", "p2p"), ("drag", "drag")):
        if rest.startswith(suffix) or rest.endswith(suffix):
            return kind + (" (reverse)" if reverse else "")
    return rest + (" (reverse)" if reverse else "") if rest else ("reverse" if reverse else "")


def sort_key(race):
    m = re.match(r"(\d+)\.(\d+)\.(\d+)(\.r)?$", race["event_id"])
    if not m:
        return (1, 0, 0, 0, race["event_id"])
    return (0, int(m.group(1)), int(m.group(2)), int(m.group(3)), 1 if m.group(4) else 0)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("nfs", help="the extracted dump's NFS folder (with ZDIR.BIN)")
    ap.add_argument("--csv", action="store_true", help="one line per race instead of markdown tables")
    args = ap.parse_args()

    arc = Archive(args.nfs)
    tracks = parse_track_infos(arc.read("GLOBAL\\GLOBALB.BUN"))
    races = parse_races(arc.read("GLOBAL\\GAMEPLAY.BIN"))
    lookup = parse_language(arc.read("LANGUAGES\\ENGLISH.BIN"))
    for r in races:
        label = "TRACKNAME_" + r["event_id"].upper().replace(".", "_")
        r["track_name"] = lookup(fe_hash_upper(label)) or ""
        r["kind"] = kind_of(r["vault"], r["event_id"])
    races.sort(key=sort_key)

    if args.csv:
        print("event_id,track_name,route,kind,region,laps,length_m,parent_class")
        for r in races:
            parent = RACE_CLASSES.get(r["parent"], "%08x" % r["parent"])
            print(",".join(str(x) for x in (
                r["event_id"], r["track_name"], r["vault"], r["kind"], r["region"],
                "" if r["laps"] is None else r["laps"],
                "" if r["length"] is None else round(r["length"], 1), parent)))
        return

    print("## TrackInfo table (`NFSMW_SKIPFE_TRACK`, `GLOBAL\\GLOBALB.BUN` chunk 0x00034201)\n")
    print("| TrackNumber | Name | Directory | Region | Usage | P2P | Length | Time fwd | Time rev |")
    print("|---|---|---|---|---|---|---|---|---|")
    for t in tracks:
        usage = ", ".join(n for bit, n in TRACK_USAGE if t["usage_flags"] & bit) or "-"
        print("| %d | %s | %s | %s | %s | %d | %d | %.0f | %.0f |" % (
            t["track_number"], t["name"].replace("|", "\\|"), t["directory"].replace("|", "\\|"),
            t["region"], usage, t["point2point"], t["length"], t["time_fwd"], t["time_rev"]))
    print("\n## Race events (`NFSMW_SKIPFE_RACE`)\n")
    print("| Event id | Track name | Route (gameplay vault) | Kind | Region | Laps | Length m |")
    print("|---|---|---|---|---|---|---|")
    for r in races:
        print("| %s | %s | %s | %s | %s | %s | %s |" % (
            r["event_id"], r["track_name"] or "—", r["vault"] or "—", r["kind"] or "—",
            r["region"] or "—", "" if r["laps"] is None else r["laps"],
            "" if r["length"] is None else "%.0f" % r["length"]))


if __name__ == "__main__":
    main()

