# Contributing

Anyone can contribute: a new fix, an improvement to an existing one, or better
instructions.

## Rules

- **Every change goes through a pull request.** Do not push to `main`.
- **A trusted contributor must approve it.** Trusted contributors are the people
  listed in [`.github/CODEOWNERS`](.github/CODEOWNERS).
- **Don't include game files.** No game executables, assets or other
  copyrighted material, even modified. Ship only what you made.
- **Don't commit compiled files.** Include the source and a `build.bat`, so that
  releases are built from code people can read.
- **No cracks, DRM removal, or cheats for online play.**

## Using AI

AI is encouraged. Say in the pull request that you used it.

You are still responsible for what you submit. Test it in the actual game, and
say what you tested. Depending on how deep the mod goes, a reviewer may ask for
an explanation of the code written by a human, in your own words. A settings
change probably won't need one. A mod that patches memory, hooks functions or
loads a DLL probably will.

## Adding a mod

Create a folder at `{game}/{mod}`. Use lowercase letters, numbers and hyphens
for both names, such as `bioshock-remastered/ultrawide-fix`. Any top-level folder
other than `scripts` and `dist` is treated as a game.

| Path | Required | Purpose |
|---|---|---|
| `README.md` | Yes | What it fixes, supported game versions, install, uninstall |
| `mod.json` | Yes | `name`, `game` and `version`, such as `1.0.0` |
| `files/` | One of these two | Files that ship as they are |
| `build.bat` | One of these two | Builds the mod into `out/` |
| `src/` | No | Source code |

`files/` and `out/` mirror the game's install folder. A file that belongs in
`Build\Final` in the game goes in `files/Build/Final/`.

`build.bat` must exit with a non-zero code if it fails. Keep temporary files out
of `out/`, because everything in it ships. Git ignores `out/` and `obj/`.

Then add a row for the mod to the table in the main [README](README.md).

## Updating a mod

Raise `version` in `mod.json`. There are no folders for each version: Git keeps
the old source, and each release keeps its old zips. If two versions of a game
need different fixes, make them separate mods.

## Testing the package

On Windows, from the main folder of the project:

```
powershell -ExecutionPolicy Bypass -File scripts\package.ps1
```

This builds every mod and puts the zips in `dist/`. Add
`-Mod bioshock-remastered/ultrawide-fix` to build only one. The same script runs
on every pull request.

## Publishing a release

For trusted contributors. The date makes a good tag, since a release covers every
mod:

```
git tag v2026.12.30
git push origin v2026.12.30
```

GitHub then builds all the mods and publishes the release.

## License

By contributing, you agree to release your work into the public domain under the
[Unlicense](LICENSE), and you confirm that you have the right to do so.
