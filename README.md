# random_game_fixes

Random mods and fixes I've made for games to make them run better. They are
stored here in case others find them useful.

These are small, unofficial fixes, not supported products. They are not
affiliated with the makers of the games, and you use them at your own risk.

## Fixes

| Game | Fix | What it does |
|---|---|---|
| BioShock Remastered | [Ultrawide Fix](bioshock-remastered/ultrawide-fix/README.md) | Fixes flared sleeves and moves the HUD to the corners on ultrawide screens |
| BioShock Remastered | [Player Audio Fix](bioshock-remastered/player-audio-fix/README.md) | Centres your own weapon sounds and footsteps, which otherwise come from a random speaker |

## How to download a fix

You don't need a GitHub account or any programming tools.

1. Open the [latest release](https://github.com/nschroeder8472/random_game_fixes/releases/latest).
2. Under **Assets**, click the zip named after your game and fix. Skip the two
   "Source code" files.
3. Extract the zip and open `README.txt`. It has the install steps for that fix.

Most fixes come down to copying what is inside the `Copy into game folder`
folder into the folder where the game is installed.

## How this project is organized

```
{game}/{mod}/
    README.md    what it fixes, how to install, set up and remove it
    mod.json     name, game and version
    files/       files that ship as they are
    build.bat    builds the rest, if the mod needs building
    src/         source code
```

Pushing a tag that starts with `v` builds every mod and publishes one zip for
each on the releases page. See [CONTRIBUTING.md](CONTRIBUTING.md) for details.

## Contributing

Anyone can contribute, and using AI is encouraged. Start with
[CONTRIBUTING.md](CONTRIBUTING.md).

## License

Everything here is released into the public domain under the
[Unlicense](LICENSE). Nobody here claims ownership of the code, and it comes with
no warranty: the authors accept no responsibility or liability for what it does.
Games and their trademarks belong to their owners.
