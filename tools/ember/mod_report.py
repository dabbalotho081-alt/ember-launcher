#!/usr/bin/env python3
"""Prints, for each bundled Fabric profile, the newest Modrinth version of every mod for that Minecraft
version, its size and sha512 (ready for make_seed.py), and what each jar needs.
Extra arguments "slug:version" look up mods that aren't bundled yet. Run in CI only."""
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
                "other": {k: v for k, v in d.items() if k not in ("fabricloader", "minecraft", "java")},
                "breaks": meta.get("breaks", {}), "conflicts": meta.get("conflicts", {}), "env": meta.get("environment")}
    except Exception as e:
        return {"error": str(e)}

def report(proj, gv):
    info = json.loads(get(f"https://api.modrinth.com/v2/project/{proj}"))
    q = "loaders=" + urllib.parse.quote('["fabric"]') + "&game_versions=" + urllib.parse.quote(json.dumps([gv]))
    vs = json.loads(get(f"https://api.modrinth.com/v2/project/{proj}/version?{q}"))
    rel = [v for v in vs if v["version_type"] == "release"] or vs
    print(f"   [{info.get('title')}] license {info.get('license', {}).get('id')} client {info.get('client_side')} downloads {info.get('downloads')}")
    if not rel:
        print("   NO VERSION for", gv)
        return
    v = rel[0]
    f = next((f for f in v["files"] if f.get("primary")), v["files"][0])
    data = get(f["url"])
    sha = hashlib.sha512(data).hexdigest()
    if sha != f["hashes"]["sha512"]:
        print("   HASH MISMATCH", f["url"])
    p = f["url"].split("/data/", 1)[1]
    print(f"   newest {v['version_number']} ({v['version_type']}, {v['date_published'][:10]}) needs {needs(data)}")
    print(f'   NEW m("{p}", {len(data)}, "{sha}"),')

loaders = json.loads(get("https://meta.fabricmc.net/v2/versions/loader"))
print("FABRIC LOADER (newest first):", [(l["version"], l.get("stable")) for l in loaders[:4]])

src = open("tools/ember/make_seed.py", encoding="utf-8").read()
extra = {}
shaders = [a.split(":", 1)[1] for a in sys.argv[1:] if a.startswith("shader:")]
for slug in shaders:
    try:
        info = json.loads(get(f"https://api.modrinth.com/v2/project/{slug}"))
        vs = json.loads(get(f"https://api.modrinth.com/v2/project/{slug}/version"))
        v = vs[0] if vs else {}
        print(f"SHADER {slug}: [{info.get('title')}] type {info.get('project_type')} license {info.get('license', {}).get('id')} "
              f"downloads {info.get('downloads')} newest {v.get('version_number')} loaders {v.get('loaders')} "
              f"games {v.get('game_versions', [])[-4:]} files {[f['filename'] for f in v.get('files', [])][:2]} "
              f"size {[f['size'] for f in v.get('files', [])][:1]}")
    except Exception as e:
        print(f"SHADER {slug}: LOOKUP FAILED {e}")
for arg in sys.argv[1:]:
    if arg.startswith("shader:"):
        continue
    slug, gv = arg.split(":")
    extra.setdefault(gv, []).append(slug)
only_extra = bool(extra)
for listname, gv in (("MODS_26_2", "26.2"), ("MODS_26_4", "26.4"), ("MODS_1_21_11", "1.21.11")):
    if only_extra and gv not in extra:
        continue
    block = src.split(listname + " = [", 1)[1].split("\n]", 1)[0]
    print(f"\n===== {listname} (Minecraft {gv}) =====")
    todo = [(x, None) for x in extra.get(gv, [])] if only_extra else re.findall(r'm\("(\w+)/versions/([^"]+)"', block)
    for proj, path in todo:
        print(f"-- {proj}" + (f" current {urllib.parse.unquote(path)}" if path else " not bundled"))
        try:
            report(proj, gv)
        except Exception as e:
            print(f"   LOOKUP FAILED {proj}: {e}")
