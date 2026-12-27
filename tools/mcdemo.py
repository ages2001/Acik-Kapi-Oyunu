#!/usr/bin/env python3
"""mcdemo.py - Minecraft: Java Edition for a test of its demo mode
by the Retro Driver Consortium (initial development: ages2001)

    tools/mcdemo.py VERSION FOLDER [--sounds no]      e.g.  tools/mcdemo.py 1.8.9 /tmp/mc189
    tools/mcdemo.py --list                            the versions Mojang offers

Fetches one version from Mojang's own servers into FOLDER, the way the
official launcher lays it out - the version list, the client, the libraries
and native DLLs for 32-bit Windows, the assets; every file is compared with
the SHA-1 (and size) Mojang names for it - and writes

    MCDEMO.JAR      a jar without any class: its manifest names the client, the
                    libraries (Class-Path) and the client's own main class
    MCDEMO.BAT      java -jar MCDEMO.JAR --demo ...   (JAVA= the java.exe, OPT= more switches)
    MCDEMO.TXT      what was fetched

"--demo" is the client's own switch for people who have not bought the game:
it offers the demo world and nothing that needs an account.  No account is
asked for or used here, and nothing of the game is kept in this repository.
"""
import hashlib, io, json, os, sys, urllib.request, zipfile

LIST = "https://piston-meta.mojang.com/mc/game/version_manifest_v2.json"
ASSETS = "https://resources.download.minecraft.net/"
UA = {"User-Agent": "RetroExtender-mcdemo/1.0"}
got = [0, 0]


def fetch(url, sha=None, path=None):
    """the file's bytes; from FOLDER if it is there and right"""
    if path and os.path.exists(path):
        d = open(path, "rb").read()
        if not sha or hashlib.sha1(d).hexdigest() == sha:
            return d
    for n in range(4):
        try:
            d = urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=120).read()
            break
        except OSError as e:
            if n == 3:
                sys.exit("%s: %s" % (url, e))
    if sha and hashlib.sha1(d).hexdigest() != sha:
        sys.exit("%s: SHA-1 is not the one Mojang names" % url)
    got[0] += 1; got[1] += len(d)
    if path:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        open(path, "wb").write(d)
    return d


def allowed(rules):
    """the launcher's rules, for Windows on an x86 processor"""
    ok = not rules
    for r in rules or ():
        o = r.get("os", {})
        if o.get("name", "windows") == "windows" and o.get("arch", "x86") == "x86" and "features" not in r and "version" not in o:
            ok = r["action"] == "allow"
    return ok


def main():
    a = sys.argv[1:]
    if a == ["--list"]:
        for v in json.loads(fetch(LIST))["versions"]:
            print(v["id"], v["type"], v["releaseTime"][:10])
        return
    if len(a) < 2:
        sys.exit(__doc__)
    ver, out = a[0], os.path.abspath(a[1])
    sounds = a[a.index("--sounds") + 1] != "no" if "--sounds" in a else True
    e = [v for v in json.loads(fetch(LIST))["versions"] if v["id"] == ver]
    if not e:
        sys.exit("no such version: " + ver)
    j = json.loads(fetch(e[0]["url"], e[0]["sha1"], "%s/versions/%s/%s.json" % (out, ver, ver)))
    c = j["downloads"]["client"]
    cp = ["versions/%s/%s.jar" % (ver, ver)]
    fetch(c["url"], c["sha1"], out + "/" + cp[0])
    nat = out + "/natives"; os.makedirs(nat, exist_ok=True); names = []
    for l in j["libraries"]:
        if not allowed(l.get("rules")):
            continue
        d = l.get("downloads", {}); f = d.get("artifact")
        if f and not l["name"].endswith((":natives-windows", ":natives-windows-arm64", ":natives-windows-x86")):
            fetch(f["url"], f["sha1"], "%s/libraries/%s" % (out, f["path"]))
            if "libraries/" + f["path"] not in cp:
                cp.append("libraries/" + f["path"])
        k = l.get("natives", {}).get("windows", "").replace("${arch}", "32")
        z = d.get("classifiers", {}).get(k) if k else f if l["name"].endswith(":natives-windows-x86") else None
        if z:                                        # the DLLs of a natives jar, where java.library.path points
            q = zipfile.ZipFile(io.BytesIO(fetch(z["url"], z["sha1"], "%s/libraries/%s" % (out, z["path"]))))
            for n in q.namelist():
                if n.lower().endswith(".dll") and "/x64/" not in n and "/arm64/" not in n:
                    open(nat + "/" + os.path.basename(n), "wb").write(q.read(n)); names.append(os.path.basename(n))
    ix = j["assetIndex"]; t = json.loads(fetch(ix["url"], ix["sha1"], "%s/assets/indexes/%s.json" % (out, ix["id"])))
    legacy = t.get("virtual") or t.get("map_to_resources"); n = 0
    for name, o in sorted(t["objects"].items()):
        if not sounds and name.startswith(("sounds/", "minecraft/sounds/", "sound/", "sound3/", "music/", "newmusic/", "minecraft/sounds")) and name.endswith((".ogg", ".mus")):
            continue
        h = o["hash"]
        p = "%s/assets/objects/%s/%s" % (out, h[:2], h) if not legacy else "%s/%s/%s" % (out, "assets/virtual/legacy" if t.get("virtual") else "resources", name)
        fetch(ASSETS + h[:2] + "/" + h, h, p); n += 1
    # the manifest's lines have 72 bytes at most, a continued one begins with a space
    m = "Manifest-Version: 1.0\r\nMain-Class: %s\r\n" % j["mainClass"]; l = "Class-Path: " + " ".join(x.replace(" ", "%20") for x in cp)
    m += l[:70] + "\r\n"; l = l[70:]
    while l:
        m += " " + l[:69] + "\r\n"; l = l[69:]
    with zipfile.ZipFile(out + "/MCDEMO.JAR", "w") as z:
        z.writestr("META-INF/MANIFEST.MF", m + "\r\n")
    var = {"auth_player_name": "Player", "version_name": ver, "game_directory": ".", "assets_root": "assets", "game_assets": "assets/virtual/legacy" if t.get("virtual") else "resources",
           "assets_index_name": ix["id"], "auth_uuid": "0", "auth_access_token": "0", "auth_session": "0", "user_type": "legacy", "version_type": j.get("type", "release"), "user_properties": "{}", "clientid": "0", "auth_xuid": "0"}
    raw = j["minecraftArguments"].split() if "minecraftArguments" in j else [x for x in j["arguments"]["game"] if isinstance(x, str)]
    args = []
    for x in raw:
        for k, v in var.items():
            x = x.replace("${%s}" % k, v)
        args.append(x)
    if "minecraftArguments" not in j or j["mainClass"].endswith(".main.Main") or "--demo" not in args:
        args.append("--demo")
    b = "@echo off\r\nif \"%JAVA%\"==\"\" set JAVA=java\r\n%JAVA% -Djava.library.path=natives %OPT% -jar MCDEMO.JAR " + " ".join(args) + " %1 %2 %3 %4 %5 %6 %7 %8 %9\r\n"
    open(out + "/MCDEMO.BAT", "w", newline="").write(b)
    open(out + "/MCDEMO.TXT", "w").write("Minecraft: Java Edition %s (%s), demo mode\nmain class %s, Java %s\nclient, %d libraries, native DLLs: %s\nassets %s: %d files\n" %
        (ver, e[0]["releaseTime"], j["mainClass"], j.get("javaVersion", {}).get("majorVersion", 8), len(cp) - 1, " ".join(sorted(set(names))), ix["id"], n))
    print(open(out + "/MCDEMO.TXT").read() + "fetched now: %d files, %.1f MB" % (got[0], got[1] / 1e6))


if __name__ == "__main__":
    main()
