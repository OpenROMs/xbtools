# Changelog

All notable changes to XBTools are documented here.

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
