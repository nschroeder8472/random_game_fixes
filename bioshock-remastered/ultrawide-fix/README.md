# BioShock Remastered: Ultrawide Fix

BioShock Remastered runs on ultrawide monitors, but two things look wrong.
This mod fixes both:

- **Hands and weapons:** the player's sleeves look flared out, because the wider
  view shows the open ends of the arm models. The mod draws the hands with the
  same framing as on a 16:9 screen. The rest of the world is not changed.
- **HUD:** health, EVE, ammo and pickups sit in a 16:9 box in the middle of the
  screen. The mod moves them out to the real corners.

No game files are changed on disk. The mod patches the game in memory each time
it starts.

## Compatibility

| | |
|---|---|
| Game | BioShock Remastered, Steam, Windows |
| Played at | 3440x1440 |
| Other resolutions | 5120x1440 and 2560x1440 were only checked with a test program, not in the game |
| `BioshockHD.exe` SHA-256 | `18d4543e888dfac47413b3d78e389d3d52281cd72e98e9fd733b4364b77ee14d` |

On a different version of the game, any fix that cannot find the code it needs
turns itself off and says so in the log.

## Install

1. Close the game.
2. Download the `bioshock-remastered-ultrawide-fix` zip from the
   [latest release](https://github.com/nschroeder8472/random_game_fixes/releases/latest)
   and extract it.
3. In Steam, right-click BioShock Remastered and choose
   **Manage > Browse local files**. This opens the game folder.
4. Open the extracted `Copy into game folder` folder, and copy the `Build` folder
   inside it into the game folder. Windows merges it with the `Build` folder
   already there.
5. Start the game.

If Windows asks to replace an existing `dinput8.dll`, stop: another mod already
uses that file, and the two cannot be used together.

## Settings

Edit `Build\Final\UltrawideFix.ini` with Notepad, then restart the game.

| Section | Setting | Default | What it does |
|---|---|---|---|
| `[Viewmodel]` | `Enabled` | `1` | `0` turns off the hands and weapon fix |
| `[Viewmodel]` | `MaxAspect` | `1.7778` | Raise it toward your screen's ratio (`2.3889` for 3440x1440) for smaller hands. Sleeve ends may show again |
| `[HUD]` | `Enabled` | `1` | `0` turns off the HUD fix |
| `[HUD]` | `Amount` | `1.0` | How far the HUD moves: `0` is the original position, `1` is the screen edge |

## Uninstall

Delete these from `Build\Final`: `dinput8.dll`, `UltrawideFix.ini` and
`UltrawideFix.log`.

## Troubleshooting

The mod writes `Build\Final\UltrawideFix.log` each time the game starts.

| Log says | Meaning |
|---|---|
| No log file | The mod did not load. Check that `dinput8.dll` is next to `BioshockHD.exe` |
| `pattern not found or ambiguous` | This version of the game is not supported by that fix |
| `HUD: first drawn at ... widened.` | The HUD was found and moved |
| `HUD: first drawn at ... left alone.` | The HUD was found, but the screen is not wider than 16:9 or has an unexpected layout |

Menus, hacking and shops stay in the middle of the screen on purpose.

## Build

Install Visual Studio, or its free Build Tools, with the "Desktop development
with C++" workload. Then run `build.bat`. The result is in `out\Build\Final`.

## How it works

The game loads `dinput8.dll` from its own folder before the Windows one. This
mod's version passes the one call the game makes on to the real file, and finds
the code to patch by searching for byte patterns.

- **Hands:** the game projects the hands separately from the world, scaled by the
  screen's aspect ratio. The mod limits the ratio used there to `MaxAspect`.
- **HUD:** the HUD is a Flash movie drawn in a centred 16:9 viewport. The mod
  shifts the corner widgets outward and draws those, and the cinematic bars, in a
  full-width viewport. Everything else keeps the 16:9 viewport, because the HUD
  parks unused text just outside it and relies on it being cropped.

The code is in [`src/dinput8.cpp`](src/dinput8.cpp). It was written with AI
assistance.
