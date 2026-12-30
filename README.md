# Vitria Launcher

Vitria Launcher is a Minecraft instance manager based on [Prism Launcher](https://prismlauncher.org/). Its default Glass interface provides a redesigned instance library and translucent surfaces.

The release workflow targets Windows x64, macOS Apple Silicon and Intel through a universal build, and Linux x64 and ARM64. Download available packages from [GitHub Releases](https://github.com/jcthegamer2024/PrismLauncher/releases). These targets have not all been verified in this fork.

Vitria uses its own application identity and data directory. On first startup it offers to copy data from an existing Prism Launcher profile. Explicit `--dir`, `PRISMLAUNCHER_DATA_DIR` and portable profiles continue to use their selected directories and existing configuration filename. Keep a backup before migration, especially when using custom paths.

## Build

Install the dependencies described by Prism's build infrastructure, including Qt 6 with qtimageformats, and initialize submodules. Configure and build with CMake.

```sh
git submodule update --init --recursive
cmake --preset default
cmake --build --preset default --config Release
ctest --preset default --build-config Release
```

The preset uses vcpkg and may take time to download dependencies. See [CONTRIBUTING.md](CONTRIBUTING.md) for the upstream contribution and licensing requirements.

## Releases

Push a version tag such as `v1.0.0` to run the release workflow. Alpha and beta version tags create prereleases. The workflow can also be run manually on an existing tag, with that tag supplied as the input. It builds all targets before publishing a single release with generated notes and SHA-256 checksums.

For the first release, after reviewing and committing these changes, use:

```sh
git push origin ui/modern-redesign
git tag v1.0.0
git push origin v1.0.0
```

For a manual run, select the existing tag as the workflow ref and enter the same tag in the input.

The configured packages are a Windows x64 installer and portable ZIP, a universal macOS DMG, and Linux x64 and ARM64 AppImages and portable tarballs. Builds without signing credentials are unsigned on Windows and Linux and ad-hoc signed without notarization on macOS. Operating systems may display security warnings or require additional steps before opening these downloads.

Vitria includes work from Prism Launcher, PolyMC, MultiMC and their contributors. Their copyright notices and licences are retained. Source code is distributed under GPL-3.0-only. The retained Prism artwork in `program_info` has its own [CC BY-SA 4.0 licence](program_info/LICENSE). See [COPYING.md](COPYING.md) and [LICENSE](LICENSE) for details.
