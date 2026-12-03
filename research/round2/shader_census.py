#!/usr/bin/env python3
"""
shader_census.py -- Q3/JK shader-script census for the New 3DS Jedi Knight port.

Classifies every shader in a folder of .shader files and/or .pk3 archives
into MAPS / DEGRADES / DIES buckets for a PICA200 fixed-function pipeline
(<=6 TEV stages, 2-unit multitexture collapse + multipass, per the engine's
own CollapseMultitexture behaviour in OpenJK rd-vanilla tr_shader.cpp).

Classification table: task4-shader-census.md (derived from the parser-complete
keyword inventory of tr_shader.cpp, Round 1 ch.01 section 3).

Usage:
    python3 shader_census.py <path> [<path> ...] [--json out.json] [--verbose]

Each <path> may be a .shader file, a .pk3/.zip file, or a directory
(searched recursively for .shader files and .pk3 archives).

This tool is original code written for this research programme. It reads
shader *scripts* only; it does not extract or redistribute game assets.
"""
import json
import re
import sys
import zipfile
from collections import Counter, defaultdict
from pathlib import Path

# --------------------------------------------------------------------------
# Classification tables.
# Keys are lowercase keyword tokens as they appear at the start of a line
# inside a shader (global scope) or a stage (stage scope). Values are
# (bucket, note). Anything not listed is reported as UNKNOWN so the census
# never silently drops a keyword the engine might accept via a newer fork.
# --------------------------------------------------------------------------

MAPS = "MAPS"
DEGRADES = "DEGRADES"
DIES = "DIES"
IGNORED = "IGNORED"   # parsed by the engine but no renderer meaning at runtime

GLOBAL_KEYWORDS = {
    "skyparms":        (DEGRADES, "skybox renders; cloud-layer parallax approximated"),
    "fogparms":        (MAPS, "PICA fog unit"),
    "cull":            (MAPS, "face culling state"),
    "sort":            (MAPS, "draw ordering only"),
    "polygonoffset":   (MAPS, "polygon offset state"),
    "nomipmaps":       (MAPS, "texture upload policy"),
    "nopicmip":        (MAPS, "texture upload policy"),
    "notc":            (MAPS, "texture upload policy"),
    "noglfog":         (MAPS, "fog disable flag"),
    "entitymergable":  (MAPS, "batching hint"),
    "portal":          (DEGRADES, "portal surface: needs second scene pass / RT substitute"),
    "light":           (IGNORED, "map-compile time"),
    "surfaceparm":     (IGNORED, "gameplay/compile semantics, no runtime render cost"),
    "material":        (IGNORED, "footstep/material table"),
    "q3map_material":  (IGNORED, "footstep/material table"),
    "sun":             (IGNORED, "map-compile time"),
    "q3map_sun":       (IGNORED, "map-compile time"),
    "q3map_sunext":    (IGNORED, "map-compile time"),
    "surfacelight":    (IGNORED, "map-compile time"),
    "q3map_surfacelight": (IGNORED, "map-compile time"),
    "lightcolor":      (IGNORED, "parsed and skipped by engine"),
    "tesssize":        (IGNORED, "parsed and skipped by engine"),
    "clamptime":       (IGNORED, "parsed and skipped by engine"),
    "hitlocation":     (IGNORED, "Ghoul2 hit-mesh hook, ignored at renderer layer"),
    "hitmaterial":     (IGNORED, "Ghoul2 hit-mesh hook, ignored at renderer layer"),
    "deformvertexes":  (DEGRADES, "see deform sub-type classification"),
    "deform":          (DEGRADES, "see deform sub-type classification"),
}

DEFORM_SUBTYPES = {
    "wave":             (DEGRADES, "CPU tessellation deform (already CPU in-engine); cost scales with tess"),
    "normal":           (DEGRADES, "CPU tessellation deform"),
    "bulge":            (DEGRADES, "CPU tessellation deform"),
    "move":             (DEGRADES, "CPU tessellation deform"),
    "autosprite":       (DEGRADES, "billboarding: vertex work per quad, cheap but per-frame"),
    "autosprite2":      (DEGRADES, "billboarding variant"),
    "projectionshadow": (DEGRADES, "stencil exists on PICA; projected-texture form approximated"),
    "text0": (DIES, "glyph deformation: no fixed-function expression"),
    "text1": (DIES, "glyph deformation"),
    "text2": (DIES, "glyph deformation"),
    "text3": (DIES, "glyph deformation"),
    "text4": (DIES, "glyph deformation"),
    "text5": (DIES, "glyph deformation"),
    "text6": (DIES, "glyph deformation"),
    "text7": (DIES, "glyph deformation"),
}

STAGE_KEYWORDS = {
    "map":             (MAPS, "texture bind (incl. $whiteimage/$lightmap)"),
    "clampmap":        (MAPS, "texture bind, clamped"),
    "animmap":         (MAPS, "frame select by time"),
    "clampanimmap":    (MAPS, "frame select by time, clamped"),
    "oneshotanimmap":  (MAPS, "frame select by time, one-shot"),
    "videomap":        (DEGRADES, "RoQ-as-texture: per-frame texture upload, bandwidth/CPU"),
    "blendfunc":       (MAPS, "PICA blend unit covers all parser-listed factors"),
    "alphafunc":       (MAPS, "alpha test"),
    "depthfunc":       (MAPS, "depth test state"),
    "depthwrite":      (MAPS, "depth write state"),
    "detail":          (MAPS, "detail-stage flag (can be culled by policy)"),
    "glow":            (DEGRADES, "JK-specific: extra additive pass, bandwidth"),
    "surfacesprites":  (DEGRADES, "VERTIGON geometry-generation subsystem, not a TEV mapping"),
}

# rgbGen / alphaGen take a generator name as their first argument.
RGBGEN = {
    "identity": (MAPS, ""), "identitylighting": (MAPS, ""),
    "entity": (MAPS, ""), "oneminusentity": (MAPS, ""),
    "vertex": (MAPS, ""), "exactvertex": (MAPS, ""),
    "oneminusvertex": (MAPS, ""), "const": (MAPS, ""),
    "wave": (DEGRADES, "per-frame TEV constant recomputation"),
    "lightingdiffuse": (DEGRADES, "CPU per-vertex lighting (engine does this anyway)"),
    "lightingdiffuseentity": (DEGRADES, "CPU per-vertex lighting"),
}
ALPHAGEN = {
    "identity": (MAPS, ""), "entity": (MAPS, ""), "oneminusentity": (MAPS, ""),
    "vertex": (MAPS, ""), "oneminusvertex": (MAPS, ""), "const": (MAPS, ""),
    "wave": (DEGRADES, "per-frame TEV constant recomputation"),
    "lightingspecular": (DEGRADES, "no native Q3-style specular term on PICA200; additive-stage approximation"),
    "dot": (DEGRADES, "view-dependent alpha approximated per-vertex"),
    "oneminusdot": (DEGRADES, "view-dependent alpha approximated per-vertex"),
    "portal": (DEGRADES, "distance-based alpha tied to portal rendering"),
}
TCGEN = {
    "base": (MAPS, ""), "texture": (MAPS, ""), "lightmap": (MAPS, ""),
    "vector": (MAPS, ""),
    "environment": (DEGRADES, "sphere mapping: PICA env UVs differ subtly from Q3's mapping"),
}
TCMOD = {
    "scale": (MAPS, "tex-matrix"), "scroll": (MAPS, "tex-matrix / time UV offset"),
    "rotate": (MAPS, "tex-matrix"), "transform": (MAPS, "tex-matrix"),
    "entitytranslate": (MAPS, "tex-matrix"),
    "stretch": (DEGRADES, "time-varying UV warp via tex-matrix updates"),
    "turb": (DEGRADES, "per-vertex sine displacement in the original = CPU tessellation work"),
}
# surfaceSprites sub-keywords (ss*) all ride the VERTIGON subsystem.
SS_PREFIX = ("ss", DEGRADES, "VERTIGON surface-sprite parameter")

BUCKET_RANK = {MAPS: 0, IGNORED: 0, DEGRADES: 1, DIES: 2}

# --------------------------------------------------------------------------
# Parsing. Q3 shader files:  shaderName { globalLines { stage } { stage } }
# Comments are // to end of line. Tokens are whitespace separated.
# --------------------------------------------------------------------------

TOKEN_RE = re.compile(r"\{|\}|[^\s{}]+")


def tokenize(text):
    text = re.sub(r"//[^\n]*", "", text)
    return TOKEN_RE.findall(text)


class Cursor:
    def __init__(self, tokens):
        self.toks = tokens
        self.i = 0

    def peek(self):
        return self.toks[self.i] if self.i < len(self.toks) else None

    def next(self):
        tok = self.peek()
        self.i += 1
        return tok

    def eof(self):
        return self.i >= len(self.toks)


def classify_global(kw, args):
    low = kw.lower()
    if low in ("deformvertexes", "deform") and args:
        return DEFORM_SUBTYPES.get(args[0].lower(), (DEGRADES, "unknown deform sub-type"))
    if low.startswith("qer_") or low.startswith("q3map_"):
        return (IGNORED, "editor/compile-time")
    return GLOBAL_KEYWORDS.get(low, ("UNKNOWN", "not in classification table"))


def classify_stage(kw, args):
    low = kw.lower()
    if low == "rgbgen" and args:
        return RGBGEN.get(args[0].lower(), ("UNKNOWN", "rgbGen form not in table"))
    if low == "alphagen" and args:
        return ALPHAGEN.get(args[0].lower(), ("UNKNOWN", "alphaGen form not in table"))
    if low in ("tcgen", "texgen") and args:
        return TCGEN.get(args[0].lower(), ("UNKNOWN", "tcGen form not in table"))
    if low == "tcmod" and args:
        return TCMOD.get(args[0].lower(), ("UNKNOWN", "tcMod form not in table"))
    if low.startswith(SS_PREFIX[0]) and low not in STAGE_KEYWORDS:
        return (SS_PREFIX[1], SS_PREFIX[2])
    return STAGE_KEYWORDS.get(low, ("UNKNOWN", "not in classification table"))


def parse_block(cur, scope, record):
    """Parse one { ... } block. scope is 'global' or 'stage'."""
    while not cur.eof():
        tok = cur.next()
        if tok == "}":
            return
        if tok == "{":
            parse_block(cur, "stage", record)
            record["stages"] += 1
            continue
        # a keyword: gather its arguments up to the next keyword/brace.
        args = []
        while not cur.eof() and cur.peek() not in ("{", "}"):
            nxt = cur.peek()
            # Heuristic: a token that is a known keyword starts a new line-item.
            low = nxt.lower()
            known = (low in GLOBAL_KEYWORDS or low in STAGE_KEYWORDS or
                     low in ("rgbgen", "alphagen", "tcgen", "texgen", "tcmod"))
            if known and args:
                break
            args.append(cur.next())
        if scope == "global":
            bucket, note = classify_global(tok, args)
        else:
            bucket, note = classify_stage(tok, args)
        record["keywords"][tok.lower()] += 1
        record["hits"].append((scope, tok.lower(), bucket, note))


def parse_shaders(text):
    cur = Cursor(tokenize(text))
    shaders = []
    while not cur.eof():
        name = cur.next()
        if name in ("{", "}"):
            continue
        if cur.peek() == "{":
            cur.next()
            record = {"name": name, "stages": 0,
                      "keywords": Counter(), "hits": []}
            parse_block(cur, "global", record)
            # worst bucket across the shader decides its class
            worst = MAPS
            for _, _, bucket, _ in record["hits"]:
                if bucket in BUCKET_RANK and BUCKET_RANK[bucket] > BUCKET_RANK[worst]:
                    worst = bucket
                elif bucket == "UNKNOWN":
                    worst = "UNKNOWN"
            record["bucket"] = worst
            shaders.append(record)
    return shaders


# --------------------------------------------------------------------------
# Input collection: folders, .shader files, .pk3 archives (zip).
# --------------------------------------------------------------------------

def iter_shader_texts(path):
    p = Path(path)
    if p.is_dir():
        for sub in sorted(p.rglob("*")):
            yield from iter_shader_texts(sub)
    elif p.suffix.lower() == ".shader":
        yield str(p), p.read_text(errors="replace")
    elif p.suffix.lower() in (".pk3", ".zip"):
        with zipfile.ZipFile(p) as zf:
            for name in zf.namelist():
                if name.lower().endswith(".shader"):
                    yield f"{p}!{name}", zf.read(name).decode("utf-8", "replace")


def main(argv):
    args = [a for a in argv[1:] if not a.startswith("--")]
    json_out = None
    verbose = "--verbose" in argv
    for a in argv[1:]:
        if a.startswith("--json"):
            json_out = a.split("=", 1)[1] if "=" in a else argv[argv.index(a) + 1]
    if not args:
        print(__doc__)
        return 2

    all_shaders = []
    for path in args:
        for source, text in iter_shader_texts(path):
            for rec in parse_shaders(text):
                rec["source"] = source
                all_shaders.append(rec)

    hist = Counter()
    bucket_counts = Counter()
    keyword_buckets = {}
    for rec in all_shaders:
        bucket_counts[rec["bucket"]] += 1
        for scope, kw, bucket, note in rec["hits"]:
            hist[kw] += 1
            keyword_buckets.setdefault(kw, bucket)
    stage_total = sum(r["stages"] for r in all_shaders)

    print(f"shaders: {len(all_shaders)}   stages: {stage_total}")
    for b in (MAPS, DEGRADES, DIES, "UNKNOWN"):
        if bucket_counts[b]:
            print(f"  {b}: {bucket_counts[b]} shaders")
    print("\nkeyword histogram (keyword: count bucket):")
    for kw, n in hist.most_common():
        print(f"  {kw}: {n} {keyword_buckets.get(kw, '')}")
    bad = [r for r in all_shaders if r["bucket"] in (DEGRADES, DIES, "UNKNOWN")]
    if bad:
        print("\nshaders needing attention:")
        for r in bad:
            why = sorted({f"{kw}({b})" for _, kw, b, _ in r["hits"]
                          if b in (DEGRADES, DIES, "UNKNOWN")})
            print(f"  [{r['bucket']}] {r['name']} ({r['stages']} stages) "
                  f"in {r['source']}: {', '.join(why)}")
    if verbose:
        for r in all_shaders:
            print(f"\n== {r['name']} [{r['bucket']}] {r['stages']} stages")
            for scope, kw, bucket, note in r["hits"]:
                print(f"   {scope}: {kw} -> {bucket} {note}")
    if json_out:
        out = [{"name": r["name"], "source": r["source"], "stages": r["stages"],
                "bucket": r["bucket"], "keywords": dict(r["keywords"])}
               for r in all_shaders]
        Path(json_out).write_text(json.dumps(out, indent=1))
        print(f"\nwrote {json_out}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
