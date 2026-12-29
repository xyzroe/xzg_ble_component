"""Checks devices/*.png, keeps status.json and the device list of README.md.

A replaced picture stays only if it fails no check the previous one passed; otherwise the previous file is restored
(push) or the check fails (pull request). status.json: "sha" = git blob of the accepted file, "problems" = found by
this script, "notes" = written by hand (dropped when the picture is replaced).
"""
import io, json, os, re, subprocess, sys
from PIL import Image

SIZE, FILL = 400, 368
PR = os.environ.get("GITHUB_EVENT_NAME") == "pull_request"


def git(*a):
    return subprocess.run(["git", *a], check=True, capture_output=True).stdout


def problems(data):
    try:
        im = Image.open(io.BytesIO(data))
        im.load()
    except Exception:
        return ["broken file"]
    bad = []
    if im.format != "PNG":
        bad.append("not a PNG")
    if im.size != (SIZE, SIZE):
        bad.append("not 400 x 400")
    a = im.convert("RGBA").getchannel("A")
    w, h = a.size
    if max(a.getpixel(p) for p in ((0, 0), (w - 1, 0), (0, h - 1), (w - 1, h - 1))) > 8:
        bad.append("background is not transparent")
    else:
        box = a.point(lambda v: 255 if v > 8 else 0).getbbox()
        if not box:
            bad.append("empty picture")
        elif im.size == (SIZE, SIZE):
            if abs(max(box[2] - box[0], box[3] - box[1]) - FILL) > 8:
                bad.append("device is not 368 px on its longer side")
            if abs(box[0] + box[2] - w) > 12 or abs(box[1] + box[3] - h) > 12:
                bad.append("device is not centred")
    if len(data) > 200 * 1024:
        bad.append("larger than 200 KB")
    return bad


def models():
    src = {f: open(".main/parse/" + f).read() for f in os.listdir(".main/parse") if f.endswith(".c")}
    found = set(re.findall(r'"([^"]+)"\}', src["ble_mibeacon.c"].split("MODEL[] = {")[1].split("\n};")[0]))
    for s in src.values():
        found |= set(re.findall(r'model = "([^"]+)"', s))
    assert len(found) > 50, "the model table of main was not found"
    return sorted(found, key=str.lower)


old = json.load(open("status.json")) if os.path.exists("status.json") else {}
new, events, rejected = {}, [], False
for f in sorted(os.listdir("devices")):
    path = "devices/" + f
    data = open(path, "rb").read()
    sha = git("hash-object", path).decode().strip()
    bad, prev = problems(data), old.get(f)
    notes = prev.get("notes", []) if prev and prev["sha"] == sha else []
    if prev and prev["sha"] != sha:
        worse = [p for p in bad if p not in prev["problems"]]
        if worse:
            rejected = True
            events.append(f"{f}: the new picture is worse ({', '.join(worse)}), the previous one stays")
            if not PR:
                data = git("cat-file", "blob", prev["sha"])
                open(path, "wb").write(data)
                sha, bad, notes = prev["sha"], problems(data), prev.get("notes", [])
        else:
            events.append(f"{f}: replaced")
    new[f] = {"sha": sha, "problems": bad, "notes": notes}

json.dump(new, open("status.json", "w"), indent=1)
open("status.json", "a").write("\n")

rows, why, used, count = [], [], set(), {"✅": 0, "⚠️": 0, "❌": 0}
for m in models():
    f = re.sub(r"[^A-Za-z0-9_.-]+", "-", m) + ".png"
    mark = "❌"
    if f in new:
        used.add(f)
        issues = new[f]["problems"] + new[f]["notes"]
        mark = "⚠️" if issues else "✅"
        if issues:
            why.append(f"- {m}: {', '.join(issues)}")
    count[mark] += 1
    rows.append(f"| {m} | {mark} |")

out = [f"✅ picture is there ({count['✅']}) · ⚠️ there, but something is wrong ({count['⚠️']}) · ❌ no picture ({count['❌']})",
       "", "| Model | Picture |", "|---|:---:|", *rows]
if why:
    out += ["", "<details><summary>What is wrong with ⚠️</summary>", "", *why, "", "</details>"]
unknown = sorted(set(new) - used)
if unknown:
    out += ["", "**Files that match no model (check the name):** " + ", ".join(f"`{f}`" for f in unknown)]

a, b = "<!-- list:start -->", "<!-- list:end -->"
head, rest = open("README.md", encoding="utf-8").read().split(a)
open("README.md", "w", encoding="utf-8").write(head + a + "\n" + "\n".join(out) + "\n" + b + rest.split(b)[1])
if os.environ.get("GITHUB_STEP_SUMMARY"):
    open(os.environ["GITHUB_STEP_SUMMARY"], "a").write("\n".join(events + [""] + out) + "\n")
print("\n".join(events))
sys.exit(1 if PR and rejected else 0)
