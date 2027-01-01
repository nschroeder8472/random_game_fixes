# BioShock Remastered: Player Audio Fix

The sounds you make yourself, most noticeably your weapons, often come from a
single speaker, and the side seems random: far left, far right, sometimes behind
you. This mod centres those sounds, the way the game already does for most plasmid
sounds. It covers:

- weapons and plasmids
- footsteps, jumping and landing
- grunts, being hit, and other sounds made right where you stand

Everything else keeps its position in the world: enemies, turrets, bullet impacts,
ambient sounds, and projectiles in flight.

No game files are changed on disk. The mod patches the game in memory each time
it starts.

## Compatibility

| | |
|---|---|
| Game | BioShock Remastered, Steam, Windows |
| `BioshockHD.exe` SHA-256 | `18d4543e888dfac47413b3d78e389d3d52281cd72e98e9fd733b4364b77ee14d` |
| Ultrawide Fix | The two mods use different files and can be installed together |

On a different version of the game, the fix turns itself off if it cannot find
the code it needs, and says so in the log.

## Install

1. Close the game.
2. Download the `bioshock-remastered-player-audio-fix` zip from the
   [latest release](https://github.com/nschroeder8472/random_game_fixes/releases/latest)
   and extract it.
3. In Steam, right-click BioShock Remastered and choose
   **Manage > Browse local files**. This opens the game folder.
4. Open the extracted `Copy into game folder` folder, and copy the `Build` folder
   inside it into the game folder. Windows merges it with the `Build` folder
   already there.
5. Start the game.

If Windows asks to replace an existing `msimg32.dll`, and it is not from an older
version of this mod, stop: another mod already uses that file, and the two cannot
be used together.

There are no settings.

## Uninstall

Delete `msimg32.dll` and `PlayerAudioFix.log` from `Build\Final`.

## Troubleshooting

The mod writes `Build\Final\PlayerAudioFix.log` each time the game starts.

| Log says | Meaning |
|---|---|
| No log file | The mod did not load. Check that `msimg32.dll` is next to `BioshockHD.exe` |
| `Hook installed.` | The mod is active |
| `First player sound centred.` | You made a sound, such as a footstep, and it was fixed |
| `Pattern not found or ambiguous` | This version of the game is not supported |

## Build

Install Visual Studio, or its free Build Tools, with the "Desktop development
with C++" workload. Then run `build.bat`. The result is in `out\Build\Final`.

## How it works

The game plays these sounds as positional sounds at the player. Sideways, that is
the same point as the listener, so the sound should not lean to either side. In
practice the two differ by a rounding error of a few thousandths of a unit while
you stand still, and by a few units while you move. The game's sound library, FMOD,
pans by the direction of that difference no matter how small it is, so a tiny
sideways error can put the whole sound in one speaker.

The mod adds a check where the game starts a sound. The sound gets the game's own
"2D" flag, which turns positional panning off, if it is made by:

- the player
- something the player holds, which is not moved by physics
- anything else within 10 units sideways of the player, unless the sound loops

The game loads `msimg32.dll` from its own folder before the Windows one. This
mod's version passes every call on to the real file.

The code is in [`src/msimg32.cpp`](src/msimg32.cpp). It was written with AI
assistance.
