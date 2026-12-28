# Building

## Requirements

- Windows 10/11 x64
- Visual Studio 2026 with the **Desktop development with C++** workload (platform toolset **v145**, MSVC 14.50)
- A GPU and driver with OpenGL 3.3 Core Profile support
- Optional: the **.NET SDK 10** or later, for the scripts in C#. Without it everything else builds and works the same

## C#

A target of `Engine.vcxproj` builds `Scripting/` into `binaries/<Configuration>/csharp/` when `%ProgramFiles%\dotnet\sdk` is there (another folder: `/p:DotnetRoot=...`). It uses no packages and no network. The project is not in the solution; open the `.csproj` to edit it. After changing the list of functions of `Cs_Table.cpp`, run `Genesis_Engine_Tests.exe --write-bindings Scripting`; a test fails while it is not done.

## Steps

1. Clone the repository.
2. Open `Genesis_Engine.sln`.
3. Pick the `x64` platform and `Debug` or `Release`.
4. Press **F5**. To run the launcher, start the `Launcher` project, or `binaries/<Configuration>/Genesis_Launcher.exe`. `Game` is the startup project; it references `Engine`, which references `Bullet`, so the libraries build first. The first build compiles Bullet (about 150 files); later ones reuse it.

## Manifest

`Game/project/Genesis_Engine.manifest` is embedded in `Genesis_Engine.exe` by the linker. It makes the program DPI aware: without it, Windows with a scale other than 100 % stretches the window and everything looks blurry. Another program that links `Engine` needs the same manifest.

## Tests

`Tests` is a console project in the same solution. It links `Engine` and its post-build step runs the test executable, so building the solution runs the tests, and a failing test makes the build fail with the test's name, file and line in the Output window. To run them by hand: `binaries/<Configuration>/Genesis_Engine_Tests.exe`. The ones that need the .NET SDK are skipped without it, unless `GENESIS_NEEDS_DOTNET` is set, as in CI.

## Benchmark

`Genesis_Engine.exe --benchmark`, with `Game/` as working directory, fills the view with 0, 1,000, 10,000 and 50,000 moving cubes without vsync, writes the time of each system to `benchmark.csv` and quits. Use Release.

## Continuous integration

Every push to `main` runs [`.github/workflows/build.yml`](../.github/workflows/build.yml) on a GitHub Windows runner with Visual Studio 2026: Debug and Release builds plus the unit tests. The badge at the top of the README shows the result of the last run.

## Version

The version of the engine is in one place, [`props/Version.props`](../props/Version.props). It goes in the properties of the `.exe`, in *About* and in the first line of the log. A build for another version gives it on the command line: `/p:GenesisVersion=3.1.0`.

## Publishing a release

1. Choose the version number, `major.minor.patch`. Set it in [`props/Version.props`](../props/Version.props) so that local builds say it too, and commit.
2. Make the tag and push it:

```text
git tag v3.0.0
git push origin v3.0.0
```

The tag has to be a version (`v3.0.0`, `v3.0.0-rc.1`), and that is the version of the build. The workflow builds Release and [`tools/package.ps1`](../tools/package.ps1) packs `Genesis_Engine.exe`, `SDL2.dll`, `project.json`, `assets/`, `templates/`, the README, the license, the third-party licenses and `version.json` into `Genesis_Engine-windows-x64.zip`. A second job, the only one that can write in the repository, leaves a **draft** release with it and with `Genesis_Launcher.exe` (a preview if the tag has a `-`). The launcher only installs a release whose zip has that exact name. 

3. When the workflow ends, open the **draft** on the releases page and check that both files are there.
4. Write the notes. The launcher shows them as *What is new*.
5. Publish it. Until then nobody sees it, the launcher included.

To get the same files from a local Release build, without publishing anything:

```text
powershell -ExecutionPolicy Bypass -File tools/make_test_release.ps1 -Out <folder>
```

The launcher installs from that folder, without the network and without a release, with `Genesis_Launcher.exe --releases <folder>`; a yellow strip says so. To try it without touching your own projects and versions, set the environment variable `GENESIS_USER` to an empty folder first: everything that the launcher and the engine write goes inside it.

## Where things go

| Path | Content |
|---|---|
| `build/lib/<Configuration>/Engine.lib` | The engine static library |
| `build/lib/<Configuration>/Bullet.lib` | Bullet, built by `libraries/bullet/project/Bullet.vcxproj` |
| `build/<Project>/<Configuration>/` | Intermediate files (`.obj`, logs) |
| `binaries/<Configuration>/` | `Genesis_Engine.exe`, `Genesis_Launcher.exe`, `Genesis_Engine_Tests.exe`, `SDL2.dll` and a copy of `Game/assets/` |

Both `build/` and `binaries/` are ignored by Git.

Asset paths are relative to the working directory (`assets/...`). When you press F5, Visual Studio runs the game with `Game/` as working directory, so it reads `Game/assets/` directly: an edited shader or texture shows up on the next run without rebuilding. The post-build step also copies `assets/` next to the executable, so `binaries/<Configuration>/Genesis_Engine.exe` runs on its own too.

## Configurations

| | Debug | Release |
|---|---|---|
| Subsystem | Console (log output visible) | Windows (no console) |
| Optimization | Off | Full, with link-time code generation |
| OpenGL context | Debug flag on | Normal |

## Shared settings

Compiler settings live in [`props/Common.props`](../props/Common.props) and are imported by every project: C++20, `/W4`, `/permissive-`, `/utf-8`, the static C++ runtime (`/MT`, `/MTd` in Debug), so the programs need no redistributable, multi-processor compilation and the include paths for `Engine` and `libraries/`. Headers included with `<...>` are treated as external, so SDL and GLM do not add warnings.

## Troubleshooting

| Problem | Fix |
|---|---|
| `The build tools for v145 cannot be found` | Install the C++ workload of Visual Studio 2026, or right-click the solution → **Retarget solution** to an installed toolset. |
| `LNK2016` when linking in Release, after an update of the compiler settings | The incremental link kept files of before: **Build → Rebuild Solution**. |
| `SDL2.dll was not found` | Build again: the post-build step copies it next to the executable. |
| Message box: `OpenGL 3.3 is not available` | Update the GPU driver. Remote desktop sessions and some VMs only expose OpenGL 1.1. |
