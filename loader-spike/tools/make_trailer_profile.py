#!/usr/bin/env python3
"""G15.1: builds the trailer profile. Writes ONLY inside loader-spike/profiles/trailer/ and refuses anything else.

  py -I tools/make_trailer_profile.py create [--from run/data/internal/data.fm]   copy the source (read only) and unlock the copy
  py -I tools/make_trailer_profile.py unlock                                     unlock the profile that is already there
  py -I tools/make_trailer_profile.py restore                                    put the newest .bak back
  py -I tools/make_trailer_profile.py show                                       print a summary, writes nothing

data.fm = base64(zlib("key\\0value\\0...")). Origin.Player.player1::data holds a second block of the same kind and many of its values are
a third one: int32 count + pairs. A key that is expected and missing is an error: nothing is created silently, except the generated items.
"""
import argparse, base64, hashlib, os, pathlib, re, shutil, struct, sys, zlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
TRAILER = ROOT / "profiles" / "trailer"
TARGET = TRAILER / "internal" / "data.fm"
P = "Origin.Player.player1::"

RANK = 20                 # the highest rank any unit asks for (UnitData +0x218); technologies ask for 10 at most
CLASS_LEVEL = 5           # HeroClassData +0x30; shown as L.6; the last weapon of every class opens here
WEAPON_UPGRADE = 10       # the smallest of the caps in getWeaponStatUpgradeMaxLevel (20, 20, 10, 10)
MONEY = 999999            # the game allows 2147483647
STARS = 3
OFFICER_TYPES = {18000: 1042, 18001: 1009, 18002: 1021, 18003: 1042, 18005: 1027}   # type -> base unit to start from; generate() picks its own
ARMOR_TYPES = (1, 2)
RARITIES = range(5)


def die(msg):
    sys.exit("REFUSED: " + msg)


def guard(path):
    """the only door to the disk for writing"""
    path = pathlib.Path(path)
    for q in (TRAILER.parent, TRAILER, TRAILER / "internal", path):
        if q.is_symlink() or (q.exists() and os.path.realpath(q).lower() != str(q.absolute()).lower()):
            die(f"{q} is a link")
    if TRAILER not in path.absolute().parents or ".." in path.parts:
        die(f"{path} is outside {TRAILER}")
    return path


class Block:
    """ordered pairs; keeps the odd tail of the original so that the round trip is exact"""

    def __init__(self, raw, record=False):
        data = zlib.decompress(base64.b64decode(raw, validate=True))
        self.record = record
        if record:
            self.count = struct.unpack("<i", data[:4])[0]
            data = data[4:]
        s = data.split(b"\0")
        self.tail = s[len(s) // 2 * 2:]
        self.keys = s[: len(s) // 2 * 2: 2]
        self.map = dict(zip(self.keys, s[1::2]))
        if len(self.map) != len(self.keys):
            die("duplicate keys in the profile")
        if record and self.count != len(self.keys):
            die("record count does not match")
        self.plain_in = (struct.pack("<i", self.count) if record else b"") + data
        if self.plain() != self.plain_in:
            die("round trip failed on reading")

    def plain(self):
        s = [x for k in self.keys for x in (k, self.map[k])] + self.tail
        head = struct.pack("<i", len(self.keys)) if self.record else b""
        return head + b"\0".join(s)

    def raw(self):
        return base64.b64encode(zlib.compress(self.plain()))

    def get(self, k):
        k = k.encode()
        if k not in self.map:
            die(f"key not found: {k.decode()}")
        return self.map[k]

    def set(self, k, v, new=False):
        kb = k.encode()
        if kb not in self.map:
            if not new:
                die(f"key not found: {k}")
            self.keys.append(kb)
        self.map[kb] = v if isinstance(v, bytes) else str(v).encode()


def record(pairs):
    return base64.b64encode(zlib.compress(struct.pack("<i", len(pairs)) + b"".join(f"{k}\0{v}\0".encode() for k, v in pairs)))


def unlock(raw):
    out = Block(raw)
    inn = Block(out.get(P + "data"))
    log = []

    def put(b, k, v, quiet=False):
        old = b.get(k)
        b.set(k, v)
        if old != b.get(k) and not quiet:
            log.append(f"{k}: {old.decode()[:40]} -> {v}")

    def rec(key, changes):
        r = Block(inn.get(key), record=True)
        for k, v in changes.items():
            put(r, k, v, quiet=True)
        inn.set(key, r.raw())

    # rank, money, battle points
    put(inn, "globalRank", RANK); put(inn, "globalRankProgress", "0.000000")
    put(inn, "techPoints", max(3, int(inn.get("techPoints")))); put(inn, "specialCharacterCapUpgrades", 5)
    for c in ("silver", "gold"):
        put(out, f"{P}currency{c}", MONEY); put(out, f"{P}currency{c}.loops", 0)
    for a in range(500, 504):
        rec(f"ammo.{a}", {"playerCount": 999})
    # everything that has an on/off flag
    names = [k.decode() for k in inn.keys]
    n = dict(cards=0, units=0, tutorials=0)
    for k in names:
        if k.startswith("cardUnlocked."):
            n["cards"] += inn.get(k) != b"1"; inn.set(k, 1)
        elif re.fullmatch(r"unit\.\d+", k):
            n["units"] += Block(inn.get(k), True).get("unlocked") != b"1"; rec(k, {"unlocked": 1})
        elif re.fullmatch(r"tutorial\d+", k):
            if int(inn.get(k)) < 1:
                n["tutorials"] += 1; inn.set(k, 1)
    log.append("newly unlocked: " + ", ".join(f"{v} {k}" for k, v in n.items()))
    for c in range(19000, 19005):
        r = Block(inn.get(f"heroClass.{c}"), True)
        ch = {"level": CLASS_LEVEL, "experience": "0.000000", "deathStartTime": -1, "deathDuration": 0}
        ch.update({k.decode(): max(WEAPON_UPGRADE, int(r.map[k])) for k in r.keys if k.startswith(b"wUp.")})
        rec(f"heroClass.{c}", ch)
    log.append(f"5 hero classes: level {CLASS_LEVEL} (L.{CLASS_LEVEL + 1}), weapon upgrades {WEAPON_UPGRADE}")
    for s in range(22000, 22004):
        rec(f"hsk.{s}", {"unlocked": 1})
    log.append("4 hero skins")
    maps = int(out.get(P + "mapDifficulties.length"))
    for i in range(maps):
        out.set(f"{P}mapDifficulties{i}", STARS)
    log.append(f"{maps} campaign maps: {STARS} stars")
    # armours and officers: only the recipe is written (kind, rarity, seed); ArmorData::generate / SpecialCharacterData::generate do the rest on load
    def grow(prefix, items, idkey):
        i = 0; seen = set(); ids = set()
        while (P + prefix + str(i)).encode() in out.map:
            r = Block(out.get(P + prefix + str(i)), True)
            seen.add((int(r.get("type")), int(r.get("rarity")), int(r.get("randSeed")))); ids.add(int(r.get(idkey))); i += 1
        add = 0
        for it in items:
            d = dict(it)
            if (d["type"], d["rarity"], d["randSeed"]) in seen:
                continue
            while d[idkey] in ids:
                d[idkey] += 1
            ids.add(d[idkey])
            out.set(P + prefix + str(i), record(sorted(d.items())), new=True); i += 1; add += 1
        log.append(f"{prefix}: {add} new, {i} in total")

    grow("heroArmor", [dict(armorId=90000 + t * 10 + r, dismantled=0, equipped=0, experience="0.000000", highDrawChanceMapsRemaining=0, level=1,
                            mapUses=0, name="", randSeed=15100000 + t * 1000 + r, rarity=r, toDelete=0, type=t, version=1)
                       for t in ARMOR_TYPES for r in RARITIES], "armorId")
    grow("specialCharacter", [dict(activated=0, armyGenerationCount=0, attachedToSquadId=-1, baseUnit=b, characterId=91000 + (t - 18000) * 10 + r,
                                   deathDuration=0, deathStartTime=-1, description="", descriptionIndex=-1, dismantled=0, experience="0.000000",
                                   highDrawChanceMapsRemaining=0, level=1, mapUses=0, meleeWeaponType=-1, name="", ownerPlayerId="",
                                   randSeed=15200000 + (t - 18000) * 1000 + r, rangedWeaponType=-1, rarity=r, toDelete=0, type=t, unlocked=0, version=2)
                              for t, b in OFFICER_TYPES.items() for r in RARITIES], "characterId")
    out.set(P + "data", inn.raw())
    new = out.raw()
    if Block(new).map != out.map or Block(Block(new).get(P + "data")).map != inn.map:
        die("round trip failed on writing")
    return new, log


def backup():
    n = 1
    while (b := TARGET.with_name(f"data.fm.trailer-{n}.bak")).exists():
        n += 1
    shutil.copyfile(TARGET, guard(b))
    return b


def sha(b):
    return hashlib.sha256(b).hexdigest()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("action", choices=("create", "unlock", "restore", "show"))
    ap.add_argument("--from", dest="src", default=str(ROOT / "run/data/internal/data.fm"))
    ap.add_argument("--target", default=str(TARGET), help="kept only to be refused when it is not the trailer profile")
    a = ap.parse_args()
    if pathlib.Path(os.path.abspath(a.target)) != TARGET:
        die(f"{a.target} is not {TARGET}")
    guard(TARGET)
    if a.action == "create":
        if TARGET.exists():
            die("the trailer profile already exists: use unlock or restore")
        src = pathlib.Path(a.src).read_bytes()
        TARGET.parent.mkdir(parents=True, exist_ok=True)
        TARGET.write_bytes(src)
        print(f"copied {a.src} {sha(src)}")
        for f in ("controls.ini", "startup.ini", "graphics.ini"):   # so that a trailer session never writes to the real ones
            q = guard(TRAILER / f)
            if (ROOT / "run" / f).exists() and not q.exists():
                shutil.copyfile(ROOT / "run" / f, q); print(f"copied run/{f}")
    if not TARGET.exists():
        die("there is no trailer profile yet: use create")
    raw = TARGET.read_bytes()
    if a.action == "show":
        o = Block(raw); i = Block(o.get(P + "data"))
        print("rank", i.get("globalRank").decode(), "silver", o.get(P + "currencysilver").decode(), "gold", o.get(P + "currencygold").decode())
        for pre, fields in (("heroArmor", "type rarity level name equipped"), ("specialCharacter", "type rarity level baseUnit name activated")):
            j = 0
            while (P + pre + str(j)).encode() in o.map:
                r = Block(o.get(P + pre + str(j)), True); print(pre, j, *(r.get(f).decode() or "-" for f in fields.split()), sep=" | "); j += 1
        return
    if a.action == "restore":
        baks = sorted(TARGET.parent.glob("data.fm.trailer-*.bak"), key=lambda p: int(re.search(r"-(\d+)\.bak", p.name)[1]))
        if not baks:
            die("no .bak")
        TARGET.write_bytes(baks[-1].read_bytes()); print("restored", baks[-1].name, sha(TARGET.read_bytes())); return
    new, log = unlock(raw)
    b = backup()
    tmp = guard(TARGET.with_name("data.fm.new")); tmp.write_bytes(new)
    if tmp.read_bytes() != new:
        die("the disk gave back something else")
    os.replace(tmp, TARGET)
    print("\n".join(log)); print(f"backup {b.name} {sha(raw)}\nwritten {TARGET} {sha(new)} ({len(new)} bytes)")


if __name__ == "__main__":
    main()
