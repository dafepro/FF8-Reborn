"""Prepare and publish Quick Triad from a reviewed, tagged Reborn merge (Python 3.10+)."""
import argparse
import hashlib
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
from urllib.request import urlopen

ROOT = Path(__file__).resolve().parents[1]
FORK = "dafepro/FF8-Reborn"
UPSTREAM = "Faga250885/FF8-Reborn"
BRANCH = "qol/quick-triad"
FEEDS = ROOT / "quick-triad/updates"
DIST = ROOT / "dist"
HEADER = ROOT / "src/quick_triad_version.h"
INSTALLERS = {"windows": ROOT / "installer/Instalador.cs", "deck": ROOT / "installer/deck.py"}
VERSION = re.compile(r"v([1-9][0-9]?)\.(0|[1-9][0-9]?)\.(0|[1-9][0-9]?)-qt\.([1-9][0-9]?)")
ROW = re.compile(r'channel\[\]="(windows|deck)", tag\[\]="([^"]+)";\s*constexpr unsigned build=(\d+);')
RAW = f"https://raw.githubusercontent.com/{FORK}/refs/heads/{BRANCH}/quick-triad/updates"


def require(ok, message):
    if not ok:
        raise ValueError(message)


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT, text=True).strip()


def build_number(tag):
    match = VERSION.fullmatch(tag)
    require(match, f"Invalid Quick Triad tag {tag}")
    major, minor, patch, revision = map(int, match.groups())
    return ((major * 100 + minor) * 100 + patch) * 100 + revision


def manifest(text, channel):
    lines = text.splitlines()
    require(len(lines) == 5 and lines[:2] == ["FF8-Quick-Triad-feed-1", channel]
            and text.endswith("\n") and lines[2] == str(build_number(lines[3]))
            and re.fullmatch("[a-f0-9]{64}", lines[4]), f"Invalid {channel} feed")
    return lines[3], lines[4]


def read_feeds(directory):
    data = {ch: manifest((directory / f"{ch}.txt").read_text("ascii"), ch) for ch in INSTALLERS}
    require(data["windows"][0] == data["deck"][0], "Channels have different release tags")
    return data


def source_tag():
    rows = ROW.findall(HEADER.read_text("utf8"))
    require(sorted(ch for ch, _, _ in rows) == ["deck", "windows"] and rows[0][1:] == rows[1][1:],
            "Both builds must have the same Quick Triad version")
    tag, number = rows[0][1:]
    require(number == str(build_number(tag)), "Wrong version number in Quick Triad header")
    return tag


def remote_ref(repo, ref):
    refs = git("ls-remote", "--exit-code", f"https://github.com/{repo}.git", ref, ref+"^{}")
    entries = {name: sha for sha, name in (line.split() for line in refs.splitlines())}
    return entries.get(ref + "^{}", entries[ref])


def merged(tag, online=False):
    base = tag.split("-qt.")[0]
    ref = "refs/tags/" + base
    commit = git("rev-parse", "--verify", ref+"^{commit}")
    if online:
        require(remote_ref(UPSTREAM, ref) == commit, "Upstream tag mismatch")
    # A stock branch can contain the release in its history without our merge.
    parents = git("log", "--first-parent", "--merges", "--format=%P", "HEAD").splitlines()
    require(any(commit in line.split()[1:] for line in parents), f"Merge {base} directly with --no-ff first")
    upstream = (ROOT / "src/update_version.h").read_text("utf8")
    require(f'channel[]="windows", tag[]="{base}"' in upstream, "Wrong upstream base version")
    return commit


def route_checks():
    menu = (ROOT / "src/update_menu.h").read_text("utf8")
    require(f'/{FORK}/refs/heads/{BRANCH}/quick-triad/updates/' in menu
            and f'/{FORK}/releases/download/' in menu and UPSTREAM not in menu,
            "Renderer updater must use only the fork")
    slots = (ROOT / "src/update_slots.h").read_text("utf8")
    require(slots.count('"FF8-Quick-Triad-v1"') == 2 and "FF8-Reborn-Renderer-v1" not in slots,
            "Unexpected renderer family")
    require("'update_ready'" in (ROOT / "tests/quick-triad.ps1").read_text("utf8"),
            "Updater regression tests must run")


def verify_dll(data, channel, tag, digest):
    require(len(data) <= 32*1024*1024 and hashlib.sha256(data).hexdigest() == digest,
            f"{channel} renderer size or digest mismatch")
    pe = struct.unpack_from("<I", data, 0x3c)[0]
    require(data[:2] == b"MZ" and data[pe:pe+6] == b"PE\0\0L\x01"
            and struct.unpack_from("<H", data, pe+22)[0] & 0x2000, "Expected a 32-bit DLL")
    identity = struct.pack("<24sII", b"FF8-Quick-Triad-v1", build_number(tag), 1 if channel == "windows" else 2)
    require(identity in data and tag.encode() in data, f"Wrong renderer family, platform or build for {channel}")
    for key in ("QuickRewards", "ReuseHand", "QuickRematch", "CardTarget", "Draw100", "GFAP"):
        require(key.encode("utf-16le") in data, f"Missing {key} in {channel}")
    require(b"Quick Triad: gameplay hooks and field movement correction ready" in data,
            f"Missing gameplay initialization in {channel}")


def artifacts(tag):
    generated = read_feeds(DIST / "updates")
    outputs = []
    for ch, (asset_tag, digest) in generated.items():
        require(asset_tag == tag, f"Stale build for {ch}")
        path = DIST / "updates" / f"FF8-Quick-Triad-{ch}.dll"
        verify_dll(path.read_bytes(), ch, tag, digest)
        outputs.append(path)
    return generated, outputs


def check_public():
    for ch in INSTALLERS:
        with urlopen(f"{RAW}/{ch}.txt", timeout=30) as response:
            public = response.read(513).decode("ascii")
        require(manifest(public, ch) == manifest((FEEDS / f"{ch}.txt").read_text("ascii"), ch),
                f"{ch} public feed differs. Check for GitHub cache delay.")


def prepare(tag, previous):
    number = build_number(tag)
    require(number > build_number(previous["windows"][0]), "Use a newer revision")
    merged(tag, online=True)
    # A prior release can still be the base DLL even after multiple in-game updates.
    edits = {}
    for ch, (old_tag, digest) in previous.items():
        path = INSTALLERS[ch]
        text = path.read_text("utf8")
        if digest in text.lower():
            continue
        if ch == "windows":
            needle = '            case "'
            entry = f'            case "{digest.upper()}": // Quick Triad {old_tag}\n'
        else:
            needle = '    "'
            entry = f'    "{digest}",  # Quick Triad {old_tag}\n'
        anchor = re.search(r"(?m)^" + re.escape(needle) + r'[a-fA-F0-9]{64}".*Quick Triad', text)
        require(anchor, f"Review the previous versions in {path.name}")
        edits[path] = text[:anchor.start()] + entry + text[anchor.start():]
    source_tag()
    edits[HEADER] = ROW.sub(lambda m: f'channel[]="{m[1]}", tag[]="{tag}";\nconstexpr unsigned build={number};',
                            HEADER.read_text("utf8"))
    for path, text in edits.items():
        path.write_text(text, encoding="utf8")
    print(f"Prepared {tag}. Review and commit the header and installer changes before building.")


def clean_head():
    require(git("branch", "--show-current") == BRANCH, "Use the fork's qol/quick-triad branch")
    require(not git("status", "--porcelain"), "Commit or resolve pending changes first")
    return git("rev-parse", "HEAD")


def run(*args):
    subprocess.run(args, check=True, cwd=ROOT)


def publication_guard(head):
    require(clean_head() == head, "Source changed during the build")
    # Don't discover a missing Git identity after uploading a public release.
    git("var", "GIT_AUTHOR_IDENT")
    git("var", "GIT_COMMITTER_IDENT")
    require(git("remote", "get-url", "--push", "origin") in
            (f"https://github.com/{FORK}.git", f"git@github.com:{FORK}.git"), "Unexpected push remote")
    require(remote_ref(FORK, f"refs/heads/{BRANCH}") == head, "Push and review the source branch first")


def publish(tag, head, paths):
    publication_guard(head)
    require(not git("ls-remote", f"https://github.com/{FORK}.git", f"refs/tags/{tag}"),
            "Release tag already exists. Never replace published artifacts.")
    run("gh", "release", "create", tag, "--repo", FORK, "--target", head,
        "--title", f"Quick Triad {tag}", "--notes",
        f"Reborn {tag.split('-qt.')[0]} merged with Quick Triad. Built from {head}.", *paths)
    require(remote_ref(FORK, f"refs/tags/{tag}") == head, "Release tag points to another commit")
    for path in paths:
        url = f"https://github.com/{FORK}/releases/download/{tag}/{path.name}"
        with urlopen(url, timeout=90) as response:
            data = response.read(path.stat().st_size + 1)
        require(hashlib.sha256(data).digest() == hashlib.sha256(path.read_bytes()).digest(),
                f"Published {path.name} differs. Feed unchanged.")
    publication_guard(head)
    artifacts(tag)
    names = [f"quick-triad/updates/{channel}.txt" for channel in INSTALLERS]
    for name in names:
        shutil.copyfile(DIST / "updates" / Path(name).name, ROOT / name)
    git("add", "--", *names)
    git("commit", "--only", "-m", f"Offer verified Quick Triad {tag} to both platforms", "--", *names)
    git("push", "origin", f"HEAD:refs/heads/{BRANCH}")
    print("Release feeds pushed. Run check --public once the GitHub cache refreshes.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    check = commands.add_parser("check", help="Verify the merged source and optional release files")
    check.add_argument("--built", action="store_true", help="Check local artifacts against the live manifests")
    check.add_argument("--public", action="store_true", help="Check upstream tag and both public feeds")
    new = commands.add_parser("prepare", help="After a reviewed merge, set the fork tag and previous DLL hashes")
    new.add_argument("tag")
    build = commands.add_parser("candidate", allow_abbrev=False, help="Build both variants and run the regression suite")
    build.add_argument("--zig", default="zig")
    build.add_argument("--glew", required=True)
    build.add_argument("--publish", action="store_true", help="Create a public release and advance the feeds")
    args = parser.parse_args()
    previous = read_feeds(FEEDS)
    route_checks()
    if args.command == "prepare":
        clean_head()
        prepare(args.tag, previous)
        return
    tag = source_tag()
    if args.command == "check":
        commit = merged(tag, args.public)
        if args.built:
            require(artifacts(tag)[0] == previous, "Build differs from published feeds")
        if args.public:
            check_public()
        print(f"Verified {tag}, fork routes and upstream merge {commit[:12]}")
        return
    head = clean_head()
    merged(tag, online=True)
    run(sys.executable, "-B", ROOT / "quick-triad/test_release.py")
    if args.publish:
        publication_guard(head)
        require(build_number(tag) > build_number(previous["windows"][0]), "Already offered or older")
        for ch, (_, digest) in previous.items():
            require(digest in INSTALLERS[ch].read_text("utf8").lower(), f"{ch} installer needs the previous hash")
        check_public()
    for script in ("build.ps1", "tests/quick-triad.ps1"):
        run("pwsh", "-NoProfile", "-File", ROOT / script, "-Zig", args.zig, "-GlewInclude", args.glew)
    _, paths = artifacts(tag)
    for key in ("Setup.exe", "Deck-Setup"):
        installer = DIST / f"FF8-Reborn-Quick-Triad-{key}"
        shutil.copyfile(DIST / f"FF8-Reborn-{key}", installer)
        paths.append(installer)
    require(clean_head() == head, "Source changed while testing")
    print(f"Verified {tag} built from {head[:12]}")
    if args.publish:
        publish(tag, head, paths)
    else:
        print("Local candidate only. No release or feed was published.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, struct.error, subprocess.CalledProcessError) as exc:
        sys.exit(f"Release stopped. {exc}")
