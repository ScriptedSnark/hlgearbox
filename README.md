# hlgearbox (hlgbx)

Reverse-engineered source code of Gearbox Software's PlayStation 2 port of Half-Life (WON).

Based on US version (`SLUS_200.66`) with a bit of debug stuff from beta warez (ZTX) ELF (not counting ours for better experience under emu :shhh:)
```
Protocol version 40
Exe version Playstation 2
Exe build: 19:15:23 Oct 19 2001 (1821)
```

<img src="media/Half-Life%20%5BSLUS_200%5D_SLUS-20066_20261231194130.png" width="640">

<img src="media/Half-Life%20%5BSLUS_200%5D_SLUS-20066_20261231192628.png" width="640">

## Stuff

- Restored Half-Life SDK (+Decay) code
	- [x] [Client](cl_dll/) (`libhl_client.a`)
	- [x] [GameDLL](dlls/) (`libhl_game.a`)
- Restored source code of engine itself
	- [x] [Engine](engine/)
	- [x] [Gearbox platform code](Gbx/)
	- [x] [Launcher and frontend](Launcher/)

## Getting started

Install Docker and MAKE SURE it's actually running. On Windows, use Docker Desktop.

**IMPORTANT: before building project for the first time, run setup script from the repository root.**
- On Windows, run `hlgbx_setup.bat`.
- On Linux, run `./linux_hlgbx_setup.sh`.

## Building

### Visual Studio 2022

Open the following solution in Visual Studio 2022.

```
..\hlgearbox\projects\vs2022\HLGbx.sln
```

Select `Build` -> `Build Solution` or press `Ctrl+Shift+B`. Keep in mind, this is wrapper for those .bat files, it doesn't mean you can build EXE or whatever you could think without modifying code.
### Windows command line

To build without Visual Studio, just run hlgbx_build.bat from the repository root in Command Prompt.


### Linux

Run the build script from repo root.

```sh
./linux_hlgbx_build.sh
```

## Required files for playing

You'll need US release of Half-Life for PlayStation 2 for sure.
To test your build with [PCSX2](https://pcsx2.net/), use `-elf` launch arg to boot own built executable with your disc image mounted. 
Replace this example path with the path to your own disc image.

```sh
pcsx2 -elf ./SLUS_200.66 -- "/path/to/Half-Life.idk"
```

## People involved in development of the project

- [ScriptedSnark](https://github.com/ScriptedSnark)

## Referenced projects

- [Half-Life SDK 1.0](https://github.com/ScriptedSnark/hlsdk-versions/tree/hlsdk_sp_1_0)
- Half-Life Net Test 2 (engine build 725), reverse-engineered by [\*(int\*)0 = 0xDEADBEEF](https://github.com/kvstepchenko)

## Special thanks

- [PS2DEV](https://github.com/ps2dev) for open-source [PS2SDK](https://github.com/ps2dev/ps2sdk)
- Gearbox for great port
- Valve for Half-Life

```
