#!/usr/bin/env python3
"""Prints, for each bundled Fabric profile, the newest Modrinth version of every mod for that Minecraft
version, its size and sha512 (ready for make_seed.py), and the Fabric Loader each jar needs.
Run in CI only (it reads Modrinth and Fabric's meta service)."""
import hashlib, io, json, re, sys, urllib.parse, urllib.request, zipfile

UA = {"User-Agent": "ember-launcher-ci (github.com/dabbalotho081-alt/ember-launcher)"}

def get(url):
    return urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=120).read()

def needs(data):
    try:
        z = zipfile.ZipFile(io.BytesIO(data))
        meta = json.loads(z.read("fabric.mod.json").decode("utf-8", "replace"), strict=False)
        d = meta.get("depends", {})
        return {"id": meta.get("id"), "fabricloader": d.get("fabricloader"), "minecraft": d.get("minecraft"),
                "java": d.get("java"), "other": {k: v for k, v in d.items() if k not in ("fabricloader", "minecraft", "java")}}
    except Exception as e:
        return {"error": str(e)}

loaders = json.loads(get("https://meta.fabricmc.net/v2/versions/loader"))
print("FABRIC LOADER (newest first):", [(l["version"], l.get("stable")) for l in loaders[:8]])
games = json.loads(get("https://meta.fabricmc.net/v2/versions/game"))
print("FABRIC GAME VERSIONS (newest first):", [(g["version"], g.get("stable")) for g in games[:10]])

src = open("tools/ember/make_seed.py", encoding="utf-8").read()
# Extra projects to look up (dependencies that aren't bundled yet): "slug:minecraft version".
extra = {}
for arg in sys.argv[1:]:
    slug, gv = arg.split(":")
    extra.setdefault(gv, []).append(slug)
for listname, gv in (("MODS_26_2", "26.2"), ("MODS_26_4", "26.4"), ("MODS_1_21_11", "1.21.11")):
    block = src.split(listname + " = [", 1)[1].split("\n]", 1)[0]
    print(f"\n===== {listname} (Minecraft {gv}) =====")
    for proj, path in re.findall(r'm\("(\w+)/versions/([^"]+)"', block) + [(x, None) for x in extra.get(gv, [])]:
        if path:
            cur = get("https://cdn.modrinth.com/data/" + proj + "/versions/" + path)
            print(f"-- {proj} current {urllib.parse.unquote(path)} needs {needs(cur)}")
        else:
            print(f"-- {proj} not bundled yet")
        q = "loaders=" + urllib.parse.quote('["fabric"]') + "&game_versions=" + urllib.parse.quote(json.dumps([gv]))
        vs = json.loads(get(f"https://api.modrinth.com/v2/project/{proj}/version?{q}"))
        rel = [v for v in vs if v["version_type"] == "release"] or vs
        if not rel:
            print("   NO VERSION for", gv)
            continue
        v = rel[0]
        f = next((f for f in v["files"] if f.get("primary")), v["files"][0])
        data = get(f["url"])
        sha = hashlib.sha512(data).hexdigest()
        if sha != f["hashes"]["sha512"]:
            print("   HASH MISMATCH", f["url"])
        p = f["url"].split("/data/", 1)[1]
        print(f"   newest {v['version_number']} ({v['version_type']}, {v['date_published'][:10]}) needs {needs(data)}")
        print(f'   NEW m("{p}", {len(data)}, "{sha}"),')
