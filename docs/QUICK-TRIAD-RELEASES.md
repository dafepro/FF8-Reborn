# Maintaining Quick Triad

Use the `qol/quick-triad` branch of [dafepro/FF8-Reborn](https://github.com/dafepro/FF8-Reborn/tree/qol/quick-triad). For installation instructions, see [Quick Triad](QUICK-TRIAD.md).

## What the game accepts

The mod checks the [Windows](https://raw.githubusercontent.com/dafepro/FF8-Reborn/refs/heads/qol/quick-triad/quick-triad/updates/windows.txt) or [Deck](https://raw.githubusercontent.com/dafepro/FF8-Reborn/refs/heads/qol/quick-triad/quick-triad/updates/deck.txt) feed at launch, periodically and on demand. Both refer to the same fork tag with separate platform hashes. Only a higher build prompts for a download. The player chooses when to download and restart.

The base loader checks the DLL's Quick Triad identifier, platform, build and SHA-256 digest before activating it. The fork's update menu uses only release assets from `dafepro/FF8-Reborn`. The optional texture pack still uses Reborn's separate texture service. Running an original Reborn installer manually can replace the fork.

The first protected version is `v1.7.6-qt.1`. Its feeds record the locally installed baseline. Players on older versions need the Quick Triad installer once. During a later upgrade the original base DLL can remain installed for years, so retain all earlier installer hashes.

## Check an installation build

Use Python 3.10 or later and a full Git checkout with the matching upstream tags. The first command is offline. The second compares the local release files in `dist/updates` to the two committed feeds and verifies the public feeds and upstream tag.

```powershell
python quick-triad/test_release.py
python quick-triad/release.py check --built --public
```

Omit `--built` when the original binaries are unavailable. Recompiling can produce a different checksum.

## Merge the next upstream release

Run these commands from a clean checkout. Set the tag to an actual, reviewed Windows release. The example uses a hypothetical next version.

```powershell
git switch qol/quick-triad
git pull --ff-only origin qol/quick-triad
$tag = 'v1.7.7'
git fetch --no-tags upstream "refs/tags/${tag}:refs/tags/${tag}"
git merge --no-ff --no-commit $tag
```

Review the diff and resolve any conflicts before committing. Keep the official `src/update_version.h` intact. Preserve the Quick Triad gameplay hooks, menu, loader identity, fork-only URLs and tests. Check both engine layouts if upstream moved any calls. Retain an actual merge commit with the release tag as a parent. A squash or cherry-pick will fail the release check.

```powershell
git commit -m "Merge Reborn $tag into Quick Triad"
python quick-triad/release.py prepare "$tag-qt.1"
git diff -- src/quick_triad_version.h installer/Instalador.cs installer/deck.py
```

The preparation command checks the official tag on GitHub, the local merge ancestry and the upstream version. It updates both platform versions and adds previous base DLL hashes to the installers. Review the changes, update the player guide if needed, commit and push to the fork. For a correction to the same merged base, increment the final revision, for example `v1.7.6-qt.2`. The revision can range from 1 to 99.

## Build, test and publish

Use [the Windows build tools](BUILD.md), PowerShell 7, Git and Python. Publishing also needs a GitHub CLI login with release access and a configured Git author. Run from the project root. Adapt the tool paths to your machine.

```powershell
$zig = "$PWD/dist/toolchain/ziglang/zig.exe"
$glew = "$PWD/dist/toolchain/glew-2.3.1/include"
python quick-triad/release.py candidate --zig $zig --glew $glew
```

This builds both installers locally, checks the fork identity, release tag, platform, gameplay features and hashes, and runs the tests for both renderer configurations. Review the candidate in game. Check Memory, Rematch, a multi-card win, Draw, GF AP and a Garden runner at 60 FPS with the booster off and on.

**Only run the next command when ready to publish publicly.** It rebuilds and reruns the checks, verifies that the source matches the pushed branch and creates a release on the fork. It uploads exactly two named installers and two renderer DLLs. It downloads and compares every asset before committing and pushing the two feed files together.

```powershell
python quick-triad/release.py candidate --zig $zig --glew $glew --publish
python quick-triad/release.py check --built --public
```

If the public feed is cached, retry the last check after a few minutes. A failure before feed publication leaves existing players on the previous version. If a release already exists but verification failed, investigate and ship a fresh revision. Never overwrite a published tag. If only the final Git push failed, verify the committed manifests and retry a normal push after reconciling the branch. No release is scheduled automatically.

The release checks run in this local workflow. They do not restrict a GitHub administrator from changing a branch or publishing manually. Protect access to the fork and review changes to its updater and manifests.
