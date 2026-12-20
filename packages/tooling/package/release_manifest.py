#!/usr/bin/env python3
"""Writes the manifests a release carries for the launcher (apps/docs/modules/apps/launcher.md).

    release_manifest.py game --package <file> --signature <file.sig> --version <v> --commit <c>
                             --extractor-version <n> [--platform linux-x86_64] [--merge <manifest>]
    release_manifest.py launcher --version <v> --notes <text> --platform <key> <file.sig> <url> ...
                                 [--merge <latest.json>]
    release_manifest.py check --folder <dist> --pubkey <key.pub> --platform <key> ...
                              [--packs-only <key> ...] [--launcher-only <key> ...] [--latest <latest.json>]
                              [--repo <owner/name>] [--commit <sha>]
                              [--released <names.txt>]
    release_manifest.py verify --pubkey <key.pub> <file> ...
    release_manifest.py has-package --manifest <game-manifest.json> <key>

game: game-manifest.json for a game package (its name, size, SHA-256 and signature); --merge adds
the package to an existing manifest of the same version (one manifest, several computers).
launcher: latest.json for the launcher's own updater (the Tauri updater format), one
--platform per bundle; the URL is the file's download URL by release and name
(https://github.com/<repo>/releases/download/<tag>/<name>), which the beta gateway
(dw-launcher's apps/beta-gateway) rewrites to its own address before a launcher sees it. Unlike the API URL
(.../releases/assets/<id>, still accepted), it stays right when a file is uploaded again.
--merge adds the bundles to the latest.json of a published release of the same launcher version
(release.yml adds computers to a release one at a time). The manifest goes to the standard output.
check: the checks before a release is uploaded (packages/tooling/release_local.sh): every file of the folder
but the manifests has its .sig, which the public key verifies (minisign, as the launcher checks
it), and a sane size; game-manifest.json and latest.json parse, name exactly the --platform keys and
match the files (size, SHA-256, signature); latest.json's URLs name a file of the folder by its
download URL, or have the API form. --packs-only
names a package of the game manifest that has no launcher (android-aarch64: the team's packs for the
phone, whose engine ships in the APK): game-manifest.json names the --platform keys and these,
latest.json only the --platform ones. --launcher-only names a computer whose launcher updates from
this release without a game package in it (an Intel Mac before promote.yml adds its package: the
universal macOS bundle serves both Macs): latest.json names it, game-manifest.json does not. latest.json may
also name a computer's installer kinds (<key>-<installer>, such as linux-x86_64-deb): Tauri's
updater takes that entry first, so a launcher installed from the .deb updates with a .deb, and
falls back to the plain key. It prints what it
checked and fails on the first list of problems. --released lists, one per line, the files a
published release already has: computers are added to a release later (release.yml), so the folder
then holds only the new files, and a package or bundle of a released file was checked when it was
uploaded.
verify: checks each file's .sig with the public key. Verifying needs the cryptography module.
has-package: exits 0 when the game manifest names the package <key>, else 1.
"""
import argparse
import base64
import datetime
import hashlib
import json
import re
import sys
from pathlib import Path

SEMVER = re.compile(r"^\d+\.\d+\.\d+(-[0-9A-Za-z.-]+)?(\+[0-9A-Za-z.-]+)?$")
# A release file below this size is a broken build; GitHub refuses files of 2 GiB or more.
MIN_ASSET_SIZE = 1 << 20
MAX_ASSET_SIZE = (2 << 30) - 1


def signature_text(path: Path) -> str:
    # tauri signer sign writes the .sig file already in base64, as latest.json wants it.
    return path.read_text(encoding="utf-8").strip()


def game(args) -> dict:
    if not SEMVER.match(args.version):
        sys.exit(f"release_manifest: {args.version} is not a semantic version")
    package = Path(args.package)
    digest = hashlib.sha256(package.read_bytes()).hexdigest()
    manifest = {"schema": 1, "version": args.version, "commit": args.commit,
                "extractor_version": args.extractor_version,
                "date": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
                "packages": {}}
    if args.merge:
        manifest = json.loads(Path(args.merge).read_text(encoding="utf-8"))
        if manifest.get("version") != args.version:
            sys.exit("release_manifest: --merge names a manifest of another version")
    manifest["packages"][args.platform] = {"asset": package.name, "size": package.stat().st_size,
                                           "sha256": digest, "signature": signature_text(Path(args.signature))}
    return manifest


def launcher(args) -> dict:
    manifest = {"version": args.version, "notes": args.notes,
                "pub_date": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
                "platforms": {}}
    if args.merge:
        manifest = json.loads(Path(args.merge).read_text(encoding="utf-8"))
        if manifest.get("version") != args.version:
            sys.exit("release_manifest: --merge names a launcher manifest of another version")
    for key, sig, url in args.platform:
        manifest["platforms"][key] = {"signature": signature_text(Path(sig)), "url": url}
    return manifest


# The installer kinds Tauri's updater looks for before the plain <os>-<arch> key.
INSTALLERS = ("appimage", "deb", "rpm", "nsis", "msi", "app")


def latest_key_problems(keys, platforms) -> list[str]:
    """Why latest.json's keys do not fit the release's computers: every computer has its plain
    key, and an installer key (<key>-<installer>) only for one of them."""
    problems = []
    plain = set()
    for key in keys:
        base, _, installer = key.rpartition("-")
        if installer in INSTALLERS and base in platforms:
            continue
        plain.add(key)
    if plain != set(platforms):
        problems.append(f"latest.json: names {sorted(plain)}, not {sorted(platforms)}")
    return problems


def bundle_url_problem(key: str, url: str, repo: str, files) -> str | None:
    """Why a latest.json bundle URL is not one of the release's files: the download URL of one
    of the folder's files by name, or an API asset URL."""
    if re.match(rf"^https://api\.github\.com/repos/{re.escape(repo)}/releases/assets/\d+$", url):
        return None
    download = re.match(rf"^https://github\.com/{re.escape(repo)}/releases/download/[^/]+/([^/?#]+)$", url)
    if download is None:
        return f"latest.json: {key}'s URL {url} is neither a download URL nor an API asset URL"
    if download.group(1) not in files:
        return f"latest.json: {key}'s URL names {download.group(1)}, not in the folder"
    return None


def minisign_lines(text: str) -> list[str]:
    # Tauri's .sig and .pub files are base64 of minisign's text files.
    return base64.b64decode(text.strip()).decode("utf-8").splitlines()


def verify_signature(public_key: str, path: Path, signature: str) -> str:
    """Returns why the minisign signature (a .sig file's text) does not verify path, or ""."""
    from cryptography.exceptions import InvalidSignature
    from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PublicKey
    try:
        key = base64.b64decode(minisign_lines(public_key)[1])
        lines = minisign_lines(signature)
        sig = base64.b64decode(lines[1])
        trusted = lines[2].removeprefix("trusted comment: ").encode("utf-8")
        global_sig = base64.b64decode(lines[3])
    except (ValueError, IndexError) as error:
        return f"unreadable signature or key ({error})"
    if len(key) != 42 or key[:2] != b"Ed" or len(sig) != 74 or sig[:2] not in (b"Ed", b"ED"):
        return "not a minisign Ed25519 signature or key"
    if sig[2:10] != key[2:10]:
        return "signed by another key (key ids differ)"
    data = path.read_bytes()
    # "ED" signs the BLAKE2b-512 of the file (what Tauri writes), "Ed" the file itself.
    message = hashlib.blake2b(data).digest() if sig[:2] == b"ED" else data
    verifier = Ed25519PublicKey.from_public_bytes(key[10:])
    try:
        verifier.verify(sig[10:], message)
        verifier.verify(global_sig, sig[10:] + trusted)
    except InvalidSignature:
        return "the signature does not verify with the public key"
    return ""


def check_asset(path: Path, public_key: str, signatures: dict[str, str]) -> list[str]:
    """A release file's problems: a signature without its file, a size that is not sane, no signature or one that
    does not verify. Keeps each signature it reads in signatures."""
    if path.suffix == ".sig":
        return [] if path.with_suffix("").is_file() else [f"{path.name}: a signature without its file"]
    if path.suffix == ".json":
        return []
    problems = []
    size = path.stat().st_size
    if not MIN_ASSET_SIZE <= size <= MAX_ASSET_SIZE:
        problems.append(f"{path.name}: {size} bytes is not a sane size")
    sig = path.with_name(path.name + ".sig")
    if not sig.is_file():
        return [*problems, f"{path.name}: no {sig.name}"]
    signatures[path.name] = signature_text(sig)
    why = verify_signature(public_key, path, signatures[path.name])
    if why:
        return [*problems, f"{path.name}: {why}"]
    print(f"release_manifest: {path.name} ({size} bytes) signature verified")
    return problems


def package_problems(folder: Path, key: str, package: dict, signatures: dict[str, str],
                     released: set[str] = frozenset()) -> list[str]:
    """What a package the game manifest names gets wrong against the file in the folder (none for a file the
    release already has and the folder does not)."""
    path = folder / package["asset"]
    if not path.is_file() and package["asset"] in released:
        return []
    if not path.is_file():
        return [f"game-manifest.json: {key} names {package['asset']}, not in the folder"]
    problems = []
    if package["size"] != path.stat().st_size:
        problems.append(f"game-manifest.json: {key} has the wrong size")
    if package["sha256"] != hashlib.sha256(path.read_bytes()).hexdigest():
        problems.append(f"game-manifest.json: {key} has the wrong SHA-256")
    if package["signature"] != signatures.get(path.name):
        problems.append(f"game-manifest.json: {key} has another signature than {path.name}.sig")
    return problems


def manifest_problems(folder: Path, wanted_commit: str, packages_wanted: set[str],
                      signatures: dict[str, str], released: set[str] = frozenset()) -> list[str]:
    problems = []
    try:
        manifest = json.loads((folder / "game-manifest.json").read_text(encoding="utf-8"))
        if manifest.get("schema") != 1 or not SEMVER.match(str(manifest.get("version"))):
            problems.append("game-manifest.json: no schema 1 or no semantic version")
        if not isinstance(manifest.get("extractor_version"), int):
            problems.append("game-manifest.json: no extractor_version")
        commit = str(manifest.get("commit", ""))
        if wanted_commit and (len(commit) < 7 or not wanted_commit.startswith(commit)):
            problems.append(f"game-manifest.json: commit {commit!r} is not {wanted_commit}")
        packages = manifest.get("packages", {})
        if set(packages) != packages_wanted:
            problems.append(f"game-manifest.json: names {sorted(packages)}, not {sorted(packages_wanted)}")
        for key, package in packages.items():
            problems += package_problems(folder, key, package, signatures, released)
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        problems.append(f"game-manifest.json: unreadable ({error!r})")
    return problems


def bundle_problems(key: str, bundle: dict, repo: str, signatures: dict[str, str], names: set[str],
                    released: set[str]) -> list[str]:
    name = bundle["url"].rsplit("/", 1)[-1]
    # A bundle the release already has was checked when it was uploaded.
    if name in released and name not in names:
        problem = bundle_url_problem(key, bundle["url"], repo, released)
        return [problem] if problem else []
    problems = []
    if bundle["signature"] not in signatures.values():
        problems.append(f"latest.json: {key}'s signature is not one of the folder's files")
    problem = bundle_url_problem(key, bundle["url"], repo, names)
    return problems + ([problem] if problem else [])


def latest_problems(args, platforms: set[str], signatures: dict[str, str], names: set[str],
                    released: set[str] = frozenset()) -> list[str]:
    problems = []
    try:
        latest = json.loads(Path(args.latest).read_text(encoding="utf-8"))
        if not SEMVER.match(str(latest.get("version"))):
            problems.append("latest.json: no semantic version")
        bundles = latest.get("platforms", {})
        problems += latest_key_problems(bundles, platforms)
        for key, bundle in bundles.items():
            problems += bundle_problems(key, bundle, args.repo, signatures, names, released)
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        problems.append(f"latest.json: unreadable ({error!r})")
    return problems


def check(args) -> None:
    folder = Path(args.folder)
    public_key = Path(args.pubkey).read_text(encoding="utf-8")
    platforms = set(args.platform)
    packages_wanted = platforms | set(args.packs_only)
    problems = []
    signatures = {}
    released = set()
    if getattr(args, "released", None):
        released = set(Path(args.released).read_text(encoding="utf-8").split())
    files = sorted(p for p in folder.iterdir() if p.is_file())
    for path in files:
        problems += check_asset(path, public_key, signatures)

    problems += manifest_problems(folder, args.commit, packages_wanted, signatures, released)
    if args.latest:
        launchers = platforms | set(getattr(args, "launcher_only", []))
        problems += latest_problems(args, launchers, signatures, {f.name for f in files}, released)

    if problems:
        sys.exit("release_manifest: the release is not ready:\n  " + "\n  ".join(problems))
    print(f"release_manifest: {len(signatures)} files signed and verified, manifests name "
          f"{', '.join(sorted(packages_wanted))}")


def has_package(manifest: Path, key: str) -> bool:
    return key in json.loads(manifest.read_text(encoding="utf-8")).get("packages", {})


def main():
    parser = argparse.ArgumentParser()
    commands = parser.add_subparsers(dest="command", required=True)
    g = commands.add_parser("game")
    g.add_argument("--package", required=True)
    g.add_argument("--signature", required=True)
    g.add_argument("--version", required=True)
    g.add_argument("--commit", default="")
    g.add_argument("--extractor-version", type=int, required=True)
    g.add_argument("--platform", default="linux-x86_64")
    g.add_argument("--merge")
    l = commands.add_parser("launcher")
    l.add_argument("--version", required=True)
    l.add_argument("--notes", default="")
    l.add_argument("--platform", nargs=3, action="append", default=[], metavar=("KEY", "SIG", "URL"))
    l.add_argument("--merge")
    c = commands.add_parser("check")
    c.add_argument("--folder", required=True)
    c.add_argument("--pubkey", required=True)
    c.add_argument("--platform", action="append", required=True)
    c.add_argument("--packs-only", action="append", default=[])
    c.add_argument("--launcher-only", action="append", default=[])
    c.add_argument("--latest")
    c.add_argument("--repo", default="Indie-Modding-Games/dw-engine")
    c.add_argument("--commit", default="")
    c.add_argument("--released")
    v = commands.add_parser("verify")
    v.add_argument("--pubkey", required=True)
    v.add_argument("files", nargs="+")
    h = commands.add_parser("has-package")
    h.add_argument("--manifest", required=True)
    h.add_argument("key")
    args = parser.parse_args()
    if args.command == "has-package":
        sys.exit(0 if has_package(Path(args.manifest), args.key) else 1)
    if args.command == "check":
        check(args)
        return
    if args.command == "verify":
        public_key = Path(args.pubkey).read_text(encoding="utf-8")
        for name in args.files:
            path = Path(name)
            sig = path.with_name(path.name + ".sig")
            if not sig.is_file():
                sys.exit(f"release_manifest: {path.name}: no {sig.name}")
            why = verify_signature(public_key, path, signature_text(sig))
            if why:
                sys.exit(f"release_manifest: {path.name}: {why}")
        return
    manifest = game(args) if args.command == "game" else launcher(args)
    json.dump(manifest, sys.stdout, indent=2)
    sys.stdout.write("\n")


if __name__ == "__main__":
    main()
