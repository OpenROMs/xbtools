# Changelog

All notable changes to XBTools are documented here.

## [1.0.1] - 2026-12-09

### Fixed
- GoD output read one sector past the end of the source image, so `--god` and
  the `--xbox360` preset failed on every input with a file read error.
- GoD hash tables mis-counted the data blocks in a part file, which made
  `--god` fail on small images and on the last hash table group of any image.
- `extract` could read a sector past the end of the image when an XBE
  certificate straddled the final sector.

### Changed
- CI now round-trips every writable container (CSO, CCI, GoD, ZAR) instead of
  CSO only.

## [1.0.0] - 2026-12-08

### Fixed
- `convert` failed with `Directory creation error ... Invalid argument []` when
  the output was a bare filename such as `-o game.iso`; only paths with a
  directory component worked.
- `verify` crashed on a CSO whose embedded XBE metadata pointed past the end of
  the image; the out-of-range sector is now reported as a normal error.
- The CLI build no longer pulls in wxWidgets on Windows, so the Windows binary
  is a plain CLI executable. Language files are located portably on Linux,
  macOS and Windows.

### Added
- Release workflow building Linux (x86_64, arm64), macOS (arm64, x86_64) and
  Windows (x86_64) binaries with a help-based smoke test per platform.

## [0.1.0] - 2026-12-05

### Added
- Unified `xbtools` CLI with `convert`, `verify`, `extract`, `list` and
  `rewrite` subcommands.
- Read support for XISO, CSO, CCI, GoD and DIR inputs.
- Write support for XISO, CSO, CCI, GoD, ZAR and DIR outputs.
- Emulator presets: `--xemu`, `--xenia`, `--ogxbox`, `--xbox360`.
- Full and partial scrubbing, 4 GB splitting, smart renaming and attach XBE
  generation.
- Streaming CRC32, MD5 and SHA-1 reporting in `verify` and optional output
  checksums in `convert`/`rewrite`.
- ZAR archive listing, verification and extraction.
- `rewrite` defragmentation pass ported from extract-xiso.

### Notes
- XGDTool GUI code is intentionally excluded; this is a pure CLI build.
- ZArchive's writer is vendored with a compression-level/thread parameter patch
  and a corrected parallel compression path.
