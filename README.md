# XBTools

> Unified CLI toolkit for Original Xbox and Xbox 360 disc images.
> Convert, verify, extract, inspect, and optimize.

Maintained under [OpenROMs](https://github.com/OpenROMs). GPL-3.0.

XBTools merges the engine behind XGDTool with extract-xiso's rewrite/defrag
behaviour and the ZArchive container library, exposing everything through one
small command-line program. There is no GUI code in this project.

## Sources merged

| Project | License | Contribution |
|---------|---------|--------------|
| [XGDTool](https://github.com/Ashnar2602/XGDTool) | GPL-3.0 | Core engine, all formats |
| [ZArchive](https://github.com/Exzap/ZArchive) | MIT-No-Attribution | ZAR format library |
| [extract-xiso](https://github.com/XboxDev/extract-xiso) | BSD-4-Clause | Rewrite/defrag logic |

See [ATTRIBUTION.md](ATTRIBUTION.md) for full notices.

## Supported formats

| Format | Read | Write |
|--------|------|-------|
| XISO (ISO) | Yes | Yes |
| CCI | Yes | Yes |
| CSO | Yes | Yes |
| GoD | Yes | Yes |
| ZAR | Yes | Yes |
| DIR | Yes | Yes |

## Commands

- `convert` - convert between formats and apply emulator presets
- `verify`  - integrity check plus CRC32/MD5/SHA-1
- `extract` - extract files from a disc image
- `list`    - list the file tree with sizes, sectors and attributes
- `rewrite` - defragment an image and rebuild its AVL tree

## Build

Requirements: CMake 3.20+, a C++17 compiler, OpenSSL, zlib, zstd, lz4 and
libcurl development packages. CLI11 and nlohmann/json are vendored under
`third_party/`; ZArchive is vendored under `vendor/zarchive/`.

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/xbtools --help
```

On Debian/Ubuntu:

```sh
sudo apt-get install build-essential cmake libssl-dev zlib1g-dev \
    libzstd-dev liblz4-dev libcurl4-openssl-dev
```

A `vcpkg.json` manifest is provided for vcpkg-based builds.

## Usage

```sh
# Inspect and verify
xbtools list   -i game.iso
xbtools verify -i game.iso

# Convert
xbtools convert -i game.iso -o out/ --cci
xbtools convert -i game.iso -o out/ --zar --threads 4
xbtools convert -i game.iso -o out/ --extract

# Emulator presets
xbtools convert -i game.iso -o out/ --xemu
xbtools convert -i game.iso -o out/ --xbox360

# Extract matching files only
xbtools extract -i game.iso -o files/ --filter '*.xbe'

# Defragment / rebuild the AVL tree
xbtools rewrite -i game.iso -o game.optimized.iso --checksum
```

`convert` accepts `--xiso`, `--cso`, `--cci`, `--god`, `--zar` and `--extract`
for the output format. `--scrub` zeroes unused sectors, `--partial-scrub` /
`--trim` keeps only used sectors, `--split` splits at 4 GB, and `--smart-rename`
writes `[TitleID] GameName` names.

## Licence

GPL-3.0-or-later. See [LICENSE](LICENSE).
