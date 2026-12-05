# Attribution

XBTools incorporates code from the following projects. The combined work is
distributed under GPL-3.0-or-later because XGDTool is the dominant source.

**XGDTool** (core engine)
Copyright (c) Ashnar2602, WiredOpposite
License: GPL-3.0-or-later
Source: https://github.com/Ashnar2602/XGDTool

The following directories are derived from XGDTool, with the GUI removed:
`AvlTree/`, `Formats/`, `ImageReader/`, `ImageWriter/`, `InputHelper/`,
`TitleHelper/`, `Utils/`, `ImageExtractor/`, `ZARExtractor/`, `Executable/`,
`SplitFStream/`, plus `XGD.h`, `XGDLog`, `XGDException`.

**ZArchive** (ZAR format library)
Copyright 2022 Exzap
License: MIT No Attribution
Source: https://github.com/Exzap/ZArchive

Vendored under `vendor/zarchive/`. The library's own license text is kept at
`vendor/zarchive/LICENSE`. A small patch adds compression-level and worker-thread
parameters to `ZArchiveWriter` and replaces its persistent thread pool with a
join-based parallel loop.

**extract-xiso** (rewrite/defrag logic)
Copyright (c) 2003 in <in@fishtank.com>
License: BSD-4-Clause
Source: https://github.com/XboxDev/extract-xiso

The `rewrite` command ports extract-xiso's rewrite mode: validate the Xbox media
magic, rebuild the AVL directory tree and lay files out sequentially. The
original license text is kept at `third_party/extract-xiso-LICENSE.TXT`.

## Bundled third-party headers

**CLI11**
Copyright (c) 2017-2024 University of Cincinnati, Intel Corporation, Henry Schreiner
License: BSD-3-Clause
Source: https://github.com/CLIUtils/CLI11
See `third_party/CLI11-LICENSE.txt`.

**nlohmann/json**
Copyright (c) 2013-2022 Niels Lohmann
License: MIT
Source: https://github.com/nlohmann/json
See `third_party/nlohmann-json-LICENSE.txt`.
