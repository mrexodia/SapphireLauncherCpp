# SapphireLauncherCpp

Super simple command line launcher for [Sapphire](https://github.com/SapphireServer/Sapphire). Developed for use on MacOS with [Whisky](https://github.com/Whisky-App/Whisky), but should work on Windows too.

# Usage

- Place `sapphire.exe` next to `ffxiv_dx11.exe` (`game` folder).
- Run `sapphire.exe` to create a template `sapphire.ini`.
- Adjust the `username` and `password` to match your setup.
- If your user does not yet exist, run `sapphire.exe -create` to create it. Otherwise run `sapphire.exe` to start the game.

The configuration file is read from the launcher's directory and uses the same base name as the executable. For example, `sapphire_account2.exe` reads `sapphire_account2.ini`. Relative executable and debugger paths are also resolved from that directory.

# Building

```sh
cmake -B build -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build build
```

You can use [zig-cross](https://github.com/mrexodia/zig-cross) with `--toolchain ~/zig-cross/x86_64-windows-gnu.cmake` when configuring CMake to cross-compile for Windows on MacOS.

# Configuration

The `sapphire.ini` file has the following fields:

```toml
[sapphire]
api = http://127.0.0.1:80
username = <username>
password = <password>
executable = ffxiv_dx11.exe
debugger =
debug = false
nostart = false
languageIndex = 1
```

Boolean values accept `true`/`false`, `yes`/`no`, `on`/`off`, or `1`/`0`, without regard to case.

## Languages
```js
日本語 = 0
English = 1
Deutsch = 2
Français = 3
```

## Debugging

- If you run `sapphire.exe -nostart` the launcher will print the command line without starting the game.
- You can set `nostart = true` for the same behavior.
- You can set `debugger = C:\x64dbg\release\x96dbg.exe` and either set `debug = true`, hold down _Ctrl_, or run `sapphire.exe -debug` to start the game under a debugger.
