# CPM — C Package Manager

CPM is a command-line package manager for C. It lets you publish C modules and projects, install source dependencies, and pass the installed headers and sources to Make or CMake.

## Get CPM

Download the Linux or Windows x86-64 executable from the [CPM Registry downloads page](https://cpm.kljj04.me/downloads). On Linux, run `chmod +x cpm` before launching the downloaded file. Put the executable on your `PATH` to run it as `cpm` from any project directory.

## Quick start

Run these commands in the directory of a C project:

```sh
cpm init
cpm search cJSON --no-pager
cpm info kljj04/cJSON
cpm install kljj04/cJSON/1.0.0
```

A package reference uses `nickname/name/version` and preserves the case of the registered nickname and package name. Use `cpm install nickname/name` to install the latest published version. Pass only `nickname/name` to `cpm info` to see the latest package description and all available versions.

- `cpm list packages [--no-pager]` lists public packages.
- `cpm install` restores dependencies already declared in `CPM.cfg`. CPM records installed versions in the local `.cpm/cpm.lock` file and prefers recorded versions that still satisfy the current requirements.
- After downloading dependencies, CPM warns about duplicate header names. When a build command is configured, CPM runs a test build and rolls back the install if the build fails. Use `--check-build` to require a build check or to recheck unchanged dependencies.
- `cpm clone nickname/name/version` extracts a complete package into a new directory.
- `cpm remove nickname/name` removes an installed dependency from the current project.
- `cpm update` upgrades all direct dependencies to their latest published versions. Use `cpm update nickname/name` to upgrade just one. CPM resolves indirect dependencies against the resulting requirements.

## Install a command globally

A Project or Both package can declare a relative executable path:

```ini
[Install]
Binary = Build/Binaries/my-tool
```

Run `cpm install -g nickname/name` to build and install the executable for the current user. On Linux, CPM copies it to `~/.local/bin`; on Windows, it uses `%USERPROFILE%\.cpm\bin` and expects an `.exe`. The destination directory must be on your `PATH` to invoke the command from any directory. CPM runs the package's configured build command and refuses to overwrite an existing executable.


## Build integration

CPM installs dependencies under `CPM_PACKAGES/` and records them in `CPM.cfg`. After installation, it prints header names you can use in `#include` directives.

```sh
cpm paths headers --makefile
cpm paths sources --makefile
cpm paths headers --cmake
cpm paths sources --cmake
```

For Make, header output contains `-I` flags. Source output contains source file paths. Select the Make or CMake integration during `cpm init`, or use these commands in your own build setup. If the build file you specify does not exist, `cpm init` offers to create it and include the generated CPM configuration.

## Publish a package

Create an account on the [CPM Registry](https://cpm.kljj04.me/register), then run `cpm auth login` and `cpm publish` from your project directory. Choose **Module** for source dependencies, **Project** for a complete project that users clone, or **Both** to support both operations. For modules, declare the include directories or header files, the source paths, and any extra files. Include a root `README.md` to document the package on the registry website.

Add a root `.cpmignore` to exclude files from the publish archive. Use one path or wildcard pattern per line, such as `tests`, `scratch/notes.txt`, or `*.tmp`. Blank lines and lines beginning with `#` are ignored. Keep the package manifest in the archive.

Each published version can only be used once. To publish an update, change `Version` in `CPM.cfg`.

## Build from source

On Linux, use GNU Make, Clang, and LLD with the system development libraries used by the build, including OpenSSL. The Windows target additionally needs a MinGW-w64 toolchain and libraries.

```sh
make -f Makefiles/Makefile -j"$(nproc)" CPMLinux
make -f Makefiles/Makefile -j"$(nproc)" CPMAll
```

The outputs are `Build/Binaries/cpm` and `Build/Binaries/cpm.exe`.
