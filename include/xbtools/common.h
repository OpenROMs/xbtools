#ifndef XBTOOLS_COMMON_H
#define XBTOOLS_COMMON_H

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

// XGDTool's core type definitions (Platform, FileType, ScrubType, AutoFormat,
// OutputSettings) live here. Re-export them so every command shares one set of
// types with the vendored engine.
#include "InputHelper/Types.h"

namespace xbtools {

using ::Platform;
using ::FileType;
using ::ScrubType;
using ::AutoFormat;
using ::OutputSettings;

// Physical files backing an input. Split images (.1.iso/.2.iso) resolve to both
// parts in order; everything else resolves to a single path.
std::vector<std::filesystem::path> resolve_input_paths(const std::filesystem::path& path);

// Classify an input path from its name and layout.
FileType detect_file_type(const std::filesystem::path& path);

const char* file_type_name(FileType type);
const char* file_type_extension(FileType type);

std::string to_lower(std::string value);
bool iends_with(const std::string& value, const std::string& suffix);

// Case-insensitive glob match supporting '*' and '?'.
bool wildcard_match(const std::string& pattern, const std::string& text);

std::string human_size(uint64_t bytes);
std::string hex_u32(uint32_t value);
std::string hex_u64(uint64_t value);

} // namespace xbtools

#endif // XBTOOLS_COMMON_H
