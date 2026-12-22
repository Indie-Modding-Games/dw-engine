# launcher

The launcher reads the player's disc, keeps the game up to date and starts it, on Linux, Windows, macOS and Android.
It now lives in its own repository, [dw-launcher](https://github.com/Indie-Modding-Games/dw-launcher), with its history. Its documentation is there:
[docs/launcher.md](https://github.com/Indie-Modding-Games/dw-launcher/blob/main/docs/launcher.md) (the screens, the disc, updates and channels, the beta key, the computer
requirements, add-ons, Android), the [beta gateway](https://github.com/Indie-Modding-Games/dw-launcher/blob/main/docs/beta-gateway.md) and
[MIGRATION.md](https://github.com/Indie-Modding-Games/dw-launcher/blob/main/MIGRATION.md), which explains why its files still go out in dw-engine's releases.

What stays here is the part that ships it: dw-engine's releases carry the game packages and the launcher next to them,
and installed launchers read both, the game and their own update, from those releases through the beta gateway.

## Publishing a release

Nobody picks versions or starts workflows for a test release: every change that lands in `main` (a merged pull
request) is built and published on its own as a **prerelease**, the "Testing" channel. A pull request brings together
a batch of features and fixes, so each test release is a batch ([Workflow](../../contributing.md#workflow)). A test
release that has been tried becomes the **stable** one by hand, without building anything again. The pieces:
`packages/tooling/package_release.sh --platform <computer> --out <repository folder>` builds the package (or takes one
with `--tarball`), signs it and adds it to `game-manifest.json` (one per version, with all the computers);
`--platform android-aarch64 --packs-from <the Linux package>` builds, signs and adds the phone's packs the same way
(`release_manifest.py check` takes it as `--packs-only android-aarch64`, so it is in the game manifest but not in
`latest.json`); `packages/tooling/package/release_manifest.py launcher` writes `latest.json`, the launcher's own update.
The repository is public, so the Actions minutes (macOS ones too) cost nothing.

### The versions

The game's version is **Major.Minor.Patch.Commit**: `1.2.3.1450` is Major 1, Minor 2, Patch 3, commit 1450.

| Number | Goes up when | Then |
|---|---|---|
| **Major** | A new expansion opens to players, or something old stops working: saves or mods of the previous version cannot be used as they are | Minor and Patch go back to 0 |
| **Minor** | There is something new to play or use: maps, species, a mode, a system, a screen, an option, a language | Patch goes back to 0 |
| **Patch** | Nothing new, only what was there made better: bugs, balance, speed, texts, retouched art | |
| **Commit** | Alone, with each pull request merged into `main` | Never goes back to 0 |

- **It is compared with the last stable version, and goes up once.** The first pull request after a stable version raises
  the number of what it brings; the next ones of that kind or smaller leave it alone. If something bigger arrives before
  the next stable version, that number goes up instead and the ones to its right go back to 0 (1.0.1 → 1.1.0).
- **The biggest change decides.** A new map and ten fixes are a Minor.
- **Documentation, tests, CI and refactors raise nothing.** Neither does promoting a test version to stable: it is the
  same build with the same number.
- **Before the launch it stays at 0.9.0** and only Commit grows. The launch, with everything in progress finished and
  tried, is 1.0.0.
- **Online play needs the same Major.Minor.Patch** and the same content on both
  sides; Commit may differ.
- Major, Minor and Patch are changed by hand, in the pull request that needs it: `project(dwe VERSION 0.9.0 ...)` in
  `CMakeLists.txt`. Commit is the number of commits on `main` (`packages/tooling/ci/release.py version`).
- Tags, files and manifests spell it for semantic versioning, `0.9.0-preview.1210` before 1.0.0 and
  `1.0.0-release.1310` from it on, with a `v` in the tag. The launcher shows `0.9.0.1210`. Versions up to
  `0.1.0-beta.1201` are from before these rules.
- The programs do not carry the channel inside: the stable version is the same prerelease already tried, with the same
  files, signatures and manifests. That is why a player on the "Testing" channel does not download anything again when
  that version becomes stable, and one on the "Stable" channel receives exactly what was tried.
- The launcher has its own version, set in dw-launcher. dw-engine ships the one named in
  `packages/tooling/package/launcher-version` (today `0.1.28`). An installed launcher only updates to a version
  **greater** than its own, so a release whose launcher version did not change brings no launcher update.

### Test release: every merge into `main`

`.github/workflows/release.yml` runs on every push to `main` that touches more than documentation, tests or CI
(`paths-ignore`), and also by hand (*Actions → Release → Run workflow*). Every merge gets its own run: a newer merge
does not cancel an older one. Their publish jobs go one at a time, and an older run that reaches its publish after
a newer release is out does not publish (a launcher takes the newest release it lists).

**It is built once, in the merge queue.** Pull requests go into `main` through the merge queue
([Workflow](../../contributing.md#workflow)), which squashes each one onto the newest `main` and runs `ci.yml` on that
commit before merging it. There the `package (<computer>)` jobs build the real game packages, Linux and Windows always
and Apple silicon macOS when the change touches the macOS build (the same steps as the `game` job of `release.yml`,
`.github/actions/game-package`), unsigned. The commit that lands on `main` has **the same tree**
(`git rev-parse <commit>^{tree}`) as the one the queue tested, so the packages are identified by the tree: each
artifact is called `package-<computer>-<tree>` and carries a `source.json` with the tree, the pull request number, the
commit it was built from and the package's SHA-256 (`packages/tooling/ci/packages.py`). They are kept 14 days.

**Each computer joins the release when it is ready.** Linux and Windows publish the release; the Macs are added to it as
soon as they are built and checked. A computer that fails or is slow never holds the
others back: the release goes out without it, and a launcher on that computer stays on the newest release that has
its package until it joins.

What `release.yml` does, in order:

1. **Plan** (about a minute): checks that the signing key, its public key, the gateway, the beta key and the Android
   keystore secrets are there (only whether they are); computes the version and the tag; refuses if that commit
   already has a published version or if the game's version is not greater than the newest release's. It then
   **creates the tag** on the commit, before anything is built: the publish job only uses it
   (`gh release create --verify-tag`). The tag of a run that never publishes is deleted by a later publish
   (`packages/tooling/ci/release_files.py orphan-tags`). Then it decides:
   - **Game packages.** It looks for the merge queue's `ci.yml` run with packages of `main`'s tree whose `package`
     jobs finished successfully (`packages/tooling/ci/packages.py plan`). Those packages are **promoted**, and the
     computers without one are **built**. The release ships Linux, Windows and Apple silicon macOS; the Intel Mac only
     in a full build and when the release is promoted to stable ([Stable version](#stable-version-promoting-a-prerelease)).
   - **Launcher**, from `launcher-version`: `launcher=reuse` when the previous dw-engine release already has all the
     signed launcher files of that version, built with this run's values (gateway, public key, beta key, links); the
     files go out again with the signatures they already had, so installed launchers see nothing new. Otherwise
     `launcher=fetch`: it downloads the release `v<version>` of dw-launcher (the AppImage and `.deb`, the Windows
     installer, the universal macOS bundle and one APK per Android ABI).

   The run summary says which path it took and which computers join later.
2. **Build** (only if needed): one `game` job per Linux or Windows package plan did not promote and one `game-mac` job
   per Mac one (the Intel one built on an Apple silicon runner and tested with Rosetta), in parallel and independent.
   None signs anything. The launcher and the [Android game bundle](#the-android-game-bundle) are never built here.
3. **Publish** Linux and Windows, as soon as their packages are there (it never waits for the Macs). Only
   the publish jobs have the signing key and the Android keystore. It checks that each package is from `main`'s tree
   and is the file that was built (`packages/tooling/ci/packages.py verify`); tests that the key signs and that the
   public key verifies that signature (`.github/actions/release-signer`); signs the game packages and the fetched
   launcher files with the release key, after re-signing the fetched APKs with the release keystore (`sign_apks.sh`);
   writes `game-manifest.json` with `main`'s commit (the phone's packs, `android-aarch64`, taken from the Linux
   package) and `latest.json` as before; checks each signature, the sizes, the
   computers, the commit and that no package carries disc data; writes the notes (the titles of the pull requests
   since the previous version); creates the release as a draft, uploads the files, then `latest.json` and
   `game-manifest.json`, and only then publishes it as a prerelease. A launcher never sees a half-uploaded release
   (the gateway does not show drafts); the draft of a canceled run is deleted by the next one. If Linux or Windows is
   missing, nothing is published; *Re-run failed jobs* repeats only what failed.
4. **Join**: `publish-mac` adds the Macs (`packages/tooling/ci/join_release.sh`), each when its build is done, one
   at a time. Each fetches the release's
   manifests, signs and adds its files, checks the whole release again (`release_manifest.py check --released`) and
   uploads with `packages/tooling/ci/release_join.py`: first the new files, then `latest.json`, and
   `game-manifest.json` last, so a launcher only sees a computer once its files are there. A join that fails leaves
   the release as it was; re-running its failed jobs adds the computer later.

Installed launchers see no change from the move: they still read the game and their own update from dw-engine's
releases through the beta gateway, whose `GITHUB_REPO` stays `Indie-Modding-Games/dw-engine`.

With the merge queue's packages, Linux and Windows are out in about 3–5 min; the Apple silicon Mac joins about
10–15 min later when `game-mac` builds it. The full build, with full caches, takes about 10–12 min for Linux and
Windows (the Mac jobs are the longest); cold (empty caches, or after changing `vcpkg.json`, the triplets or the
images), about 25 min. To force a full build by hand: *Run workflow* with **full build** checked (it also builds the
Intel Mac). Every Monday `release.yml` does the full build of the game without publishing, so that path does not
break unseen and the caches the `package` jobs start from are up to date.

**Which commit a package names.** `main`'s commit only exists at merge time, after building. That is why, in CI,
the package (its `VERSION` file, its folder name and the F12 failure reports) names the **tree** it was
built from, `tree-<12 digits>` (`DWE_PACKAGE_SOURCE`, read by `package_linux.sh`, `package_windows.sh` and
`package_macos.sh`; on a PC they keep using `git describe`), and `game-manifest.json` names `main`'s commit
(`package_release.sh --commit`). To go from a tree in a report to its commit:
`git log --format='%h %T' origin/main | grep ' <tree>'`. Rewriting `VERSION` when publishing would force unpacking and
repacking each package and would not change what the game carries compiled inside, so it is not done.

### The Android game bundle

The game for Android is built in its own repository,
[dw-android](https://github.com/Indie-Modding-Games/dw-android), which pins this engine and publishes
`dwe-android-game-<version>.tar.xz` in its releases: `jniLibs/<abi>/libdwe-game.so` and `jniLibs/<abi>/libdwx.so`
for each ABI, `assets/EXTRACTOR_VERSION`, `assets/packs/*.pak` and the game's Java (`game-java/`). dw-launcher's
release puts it into its APKs, and this repository's release re-signs those APKs with the release keystore
([Android](../../architecture/android.md)).

The phone's packs (the `android-aarch64` package in `game-manifest.json`) still come from every dw-engine release, so
the packs on a phone update with each release. The game code inside the APK only changes when dw-android and then
dw-launcher publish a new release.

### Shipping a new launcher

1. In dw-launcher, raise the launcher's version, merge, and run its **Release**: it builds the unsigned installers and
   the debug-signed APKs and publishes them as `v<version>`.
2. Here, set `packages/tooling/package/launcher-version` to that version and merge. The next release fetches,
   signs and publishes it with the game, and installed launchers update from there.

### Publishing from this PC

`packages/tooling/release_local.sh --tag <vX.Y.Z-...>` builds the Linux and Windows game packages here, fetches the
launcher of `launcher-version` from dw-launcher, signs everything with the release key (a `tauri` program on the
`PATH`, or `DWE_TAURI_CLI`) and checks it as the publish job does; `--upload` puts it in a draft prerelease to review
and publish by hand. `--help` lists the options.

### Stable version: promoting a prerelease

When a test release has been tried: *Actions → Promote → Run workflow* with its tag
(`.github/workflows/promote.yml`). In a couple of minutes, plus the Intel Mac build when it is missing:

1. It checks that it is a published prerelease, newer than the current stable one, with Linux, Windows, Apple
   silicon macOS and Android in it (if a computer is missing, re-run the failed jobs of its `Release` run first).
2. If it has no Intel Mac package (merges do not build it), it builds it from the release's commit and adds it to
   the release the way the Macs join a test release (`join_release.sh`), about 15–25 min; the launcher's universal
   macOS bundle already serves Intel Macs. So every stable release has every computer.
3. It downloads its files and checks, as a launcher would, each signature, `game-manifest.json` and the URLs of
   `latest.json`.
4. It marks it as a normal release and as the repository's latest (`releases/latest`), gives it the title
   `<tag> (estable)` and notes with the changes since the previous stable one.

Apart from the Intel Mac package it builds and signs nothing: the files, signatures and manifests are the same ones
that were tried. A tester with an Intel Mac on "Testing" gets new versions from the full builds and the stable ones. An
urgent fix follows the same path: a pull request to `main`, its test release, and promoting it.

### CI caches

Each `main` job saves to the Actions cache what the next run can reuse, and
pull requests read them. Pull requests save none: with the precompiled headers (`DWE_PCH`) ccache caches nothing, so
`ci.yml`'s `linux`, `windows` and `perf` jobs build clean, in unity batches (`DWE_UNITY`). The package ones (vcpkg, ccache and xwin for each computer) are saved by the `game` job, which with
promotion runs in the full builds and every Monday:

| Cache | Key | What it saves |
|---|---|---|
| vcpkg dependencies, per computer | `vcpkg.json`, `vendors/vcpkg-ports/`, `packages/tooling/triplets/`, toolchains and the image (on macOS, also the pinned LLVM) | 6–8 min per computer; it is saved even if packaging fails. Before saving it, `packages/tooling/ci/prune_vcpkg_cache.sh` deletes the packages the build no longer uses, so it does not grow with each dependency change, and the sources' downloads over 20 MB. The Windows one is also read by the pull requests' `windows` check |
| vcpkg dependencies and xwin of the Linux and Windows packages, again after eviction | those of their rows | `release-caches` saves them on each merge when their exact key is missing, instead of waiting for the next full build; while they were missing, each pull request built them from source (6–8 min more, and the `windows` check all of Windows'). `pr-caches` saves only the `linux` check's. Before saving a new vcpkg cache the earlier copies of its prefix are deleted (`.github/actions/trim-caches`), so two copies for one computer do not coexist |
| vcpkg dependencies of the `linux` check (`vcpkg-ci-linux-x86_64`) | the same | its triplet (`x64-linux-libcxx-release`) is not the package's: `pr-caches` saves it so each pull request does not build the 44 dependencies. |
| Game objects (ccache), per computer | one per run; the earlier ones are deleted before saving it, and it only saves the objects that run built or reused (those from earlier commits filled the limit and evicted the vcpkg ones) | 12–20 min of building, except the files that changed. The package's tree (`DWE_BUILD_COMMIT`) is received only by `bug_reporter.cpp`, so it does not invalidate the rest of the game. The pull requests' `package` jobs start from it |
| MSVC libraries and Windows SDK (xwin) | the image's Dockerfile | ~1 min of download |
| libc++ and Intel MoltenVK for the Intel Mac package (`macos-cross-x64`) | the LLVM version and `packages/tooling/package/macos_cross_libs.sh` | building Intel's libc++ on every run; `.github/actions/macos-tools` saves it on `main`, the `package` jobs only read it |

**Cache budget.** GitHub keeps 10 GB of caches per repository and past that evicts the least recently used, whatever
they hold: a merge's Android caches, saved last, once evicted the `linux` check's and every pull request's `linux` job
ran out of time. So every cache is saved through `.github/actions/save-cache`, and `packages/tooling/ci/cache_budget.py`
lets it in only if it fits in 9 GB, first deleting the caches that matter less: the `linux` and `windows` checks' come
first, then `perf`'s and the Linux and Windows packages', the pull requests' own, and last the Mac ones
(these only up to 7 GB, as several jobs save them at once). A missing cache of the first two groups keeps
its space free until it is saved again. `cleanup.yml` sweeps once a day and lists the caches in its summary.

When the vcpkg cache is missing (the 10 GB limit evicts it), the job downloads the dependency sources again from their
servers. vcpkg downloads them with `packages/tooling/ci/fetch_source.sh` (`X_VCPKG_ASSET_SOURCES`, set by
`packages/tooling/dev.sh` and by the vcpkg installs on macOS): it retries on any error and, for kernel.org, also tries
its other servers, because `mirrors.edge.kernel.org` went down twice in November 2026 and the Linux package
failed because of it. If everything fails, vcpkg still tries the port's addresses.

The development Docker image is stored in GitHub's container registry (`ghcr.io/indie-modding-games/dwe-dev`, tagged
with the hash of `.devcontainer/`): `packages/tooling/ci/image.sh` pulls it instead of building it, and builds and
pushes it when `.devcontainer/` changes.
