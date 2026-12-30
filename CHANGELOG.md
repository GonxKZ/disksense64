# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

No version has been published yet. The entry of 1.0.0, below, is the one that the project was born with, and it
describes more than the programs do. The guides in `docs/guia/` say what each function does today.

### Added
- The files under `core/` that `.gitignore` kept out of the repository, and later versions of the window and of the YARA
  wrapper. Without them, nothing could be built.
- One build for both programs, with presets for the console, the window, the sanitizers, the coverage and the release.
  The console does not need Qt.
- The console and its tests can be built for Windows from Linux with MinGW-w64. Nobody has run them on Windows yet.
- `--version` in the console, and `--help` in it and in each of its commands.
- Exit codes for scripts in the console: 0 if it has done what it was asked, 1 if it could not, 2 if the arguments are
  wrong and 3 if it could not read everything. No command returns 3 yet.
- `--json` in `scan`, `cleanup` and `export` writes a JSON document, and `--quiet` leaves out the messages.
- `export` writes to the standard output if the file is `-`.
- Tests that check the scan, the export, the cleanup and the window as a person uses them. Each one runs in an empty
  home of its own.
- A CI workflow, in place of six that could not pass. It also runs the commands of the README in an empty Ubuntu.
- A security workflow, which looks for secrets, for unsafe code, and for advisories of the code copied from other
  projects.
- A guide for each function, in `docs/guia/`.

### Changed
- Both programs keep their data in `$XDG_DATA_HOME/disksense64`, `~/.local/share/disksense64` or
  `%LOCALAPPDATA%\DiskSense64`. Before, there were five folders, and one depended on where the program started.
- The index is only in memory, and each file has one entry. What it saved on disk was never read again.
- `scan` no longer says that it saves the index.
- The console refuses an option that does not exist, a value that is not valid or an argument too many. Before, it
  ignored them, or read `--min-size=-5` as an enormous number and `10abc` as 10.
- The options of the console can go before the folder.
- The CSV of `export` in the console has one more column, `path_base64`, with the exact path when it cannot be written
  as text. The JSON has it only for those files.
- `dedupe` and "Find Duplicates" say that the search is not finished, in place of saying that there are no duplicates.

### Removed
- `similar` and `treemap` in the console, which only said that they were not finished.
- What can overwrite or lose files is off until it is fixed. In the window: "Apply Action", "Apply Cleanup", "Undo
  Cleanup...", "Restore from Trash..." and "Secure Delete File...". In the console: `dedupe --action`,
  `cleanup --simulate=0`, `cleanup --quarantine`, `cleanup --undo-quarantine` and `secure-delete`.

### Fixed
- A scan of more than 64 MiB of files never ended.
- A second scan in the window closed the program.
- `export` in the console said that it had exported an empty list. Now it ends with 1, says why and creates no file.
- `export` in the console wrote a JSON and a CSV that no program could read if the name of a file had quotes, and said
  that all had gone well even if the disk was full. Now the file appears when it is whole, or it is an error.
- `scan` and `cleanup` ended well with a folder that does not exist, or that they could not open.
- The hash of each file read and wrote outside its memory.
- `cleanup --older-than` listed every file when the days were not a number. Now it is an error.

### Security
- The name of a file could give orders to the terminal, be read as HTML in the window, look like another file in a
  list, or add one to what "Export Results..." writes. The console and the panels of the window now show it as it is,
  with `?` in place of its control characters, and the JSON and the CSV quote it.

## [1.0.0] - 2023-09-02

### Added
- Initial release of DiskSense64
- Cross-platform support for Windows (32/64-bit) and Linux (32/64-bit)
- Exact file deduplication with hardlinks
- Disk space visualization with treemap charts
- Residue detection and cleanup of orphaned files
- Perceptual duplicate detection for images and audio
- Command-line interface (CLI) application
- Graphical user interface (GUI) application
- Comprehensive build system with CMake
- Unit tests and performance benchmarks
- Documentation including README, BUILDING, CONTRIBUTING, and LICENSE files

### Changed
- None

### Deprecated
- None

### Removed
- None

### Fixed
- None

### Security
- None
