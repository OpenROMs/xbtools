#include <algorithm>
#include <cctype>
#include <iomanip>
#include <sstream>

#include "xbtools/common.h"

namespace xbtools {

std::string to_lower(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

bool iends_with(const std::string& value, const std::string& suffix)
{
    if (suffix.size() > value.size())
    {
        return false;
    }
    return to_lower(value.substr(value.size() - suffix.size())) == to_lower(suffix);
}

bool wildcard_match(const std::string& pattern, const std::string& text)
{
    const std::string p = to_lower(pattern);
    const std::string t = to_lower(text);

    size_t pi = 0, ti = 0, star = std::string::npos, mark = 0;
    while (ti < t.size())
    {
        if (pi < p.size() && (p[pi] == '?' || p[pi] == t[ti]))
        {
            ++pi;
            ++ti;
        }
        else if (pi < p.size() && p[pi] == '*')
        {
            star = pi++;
            mark = ti;
        }
        else if (star != std::string::npos)
        {
            pi = star + 1;
            ti = ++mark;
        }
        else
        {
            return false;
        }
    }
    while (pi < p.size() && p[pi] == '*')
    {
        ++pi;
    }
    return pi == p.size();
}

std::string human_size(uint64_t bytes)
{
    static const char* units[] = {"B", "KiB", "MiB", "GiB", "TiB"};
    double value = static_cast<double>(bytes);
    int unit = 0;
    while (value >= 1024.0 && unit < 4)
    {
        value /= 1024.0;
        ++unit;
    }
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(unit == 0 ? 0 : 2) << value << ' ' << units[unit];
    return oss.str();
}

std::string hex_u32(uint32_t value)
{
    std::ostringstream oss;
    oss << std::uppercase << std::hex << std::setfill('0') << std::setw(8) << value;
    return oss.str();
}

std::string hex_u64(uint64_t value)
{
    std::ostringstream oss;
    oss << std::uppercase << std::hex << std::setfill('0') << std::setw(16) << value;
    return oss.str();
}

std::vector<std::filesystem::path> resolve_input_paths(const std::filesystem::path& path)
{
    std::error_code ec;
    if (std::filesystem::is_directory(path, ec))
    {
        return {path};
    }

    const std::string extension = path.extension().string();
    const std::string stem = path.stem().string();
    if (stem.size() > 2)
    {
        const std::string sub = stem.substr(stem.size() - 2);
        if (sub == ".1" || sub == ".2")
        {
            const std::filesystem::path base = path.parent_path() / stem.substr(0, stem.size() - 2);
            const std::filesystem::path part1 = base.string() + ".1" + extension;
            const std::filesystem::path part2 = base.string() + ".2" + extension;
            if (std::filesystem::exists(part1, ec) && std::filesystem::exists(part2, ec))
            {
                return {part1, part2};
            }
        }
    }
    return {path};
}

namespace {

bool has_ext_ci(const std::filesystem::path& path, const char* ext)
{
    return to_lower(path.extension().string()) == ext;
}

bool is_god_dir(const std::filesystem::path& path, int depth = 0, int max_depth = 5)
{
    if (depth > max_depth)
    {
        return false;
    }
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(path, ec))
    {
        if (ec)
        {
            break;
        }
        if (entry.is_regular_file(ec))
        {
            // GoD parts are named Data, Data0000, Data0001, ... at varying depth.
            const std::string name = to_lower(entry.path().filename().string());
            if (name == "data")
            {
                return true;
            }
            if (name.size() > 4 && name.rfind("data", 0) == 0 &&
                std::all_of(name.begin() + 4, name.end(), [](unsigned char c) { return std::isdigit(c) != 0; }))
            {
                return true;
            }
        }
        else if (entry.is_directory(ec))
        {
            if (is_god_dir(entry.path(), depth + 1, max_depth))
            {
                return true;
            }
        }
    }
    return false;
}

} // namespace

FileType detect_file_type(const std::filesystem::path& path)
{
    std::error_code ec;
    if (std::filesystem::is_directory(path, ec))
    {
        return is_god_dir(path) ? FileType::GoD : FileType::DIR;
    }
    if (!std::filesystem::is_regular_file(path, ec))
    {
        return FileType::UNKNOWN;
    }

    if (has_ext_ci(path, ".iso")) return FileType::ISO;
    if (has_ext_ci(path, ".cso")) return FileType::CSO;
    if (has_ext_ci(path, ".cci")) return FileType::CCI;
    if (has_ext_ci(path, ".zar")) return FileType::ZAR;
    if (has_ext_ci(path, ".xbe")) return FileType::XBE;
    return FileType::UNKNOWN;
}

const char* file_type_name(FileType type)
{
    switch (type)
    {
        case FileType::ISO: return "XISO";
        case FileType::CSO: return "CSO";
        case FileType::CCI: return "CCI";
        case FileType::GoD: return "GoD";
        case FileType::ZAR: return "ZAR";
        case FileType::DIR: return "DIR";
        case FileType::XBE: return "XBE";
        default: return "UNKNOWN";
    }
}

const char* file_type_extension(FileType type)
{
    switch (type)
    {
        case FileType::ISO: return "iso";
        case FileType::CSO: return "cso";
        case FileType::CCI: return "cci";
        case FileType::ZAR: return "zar";
        default: return "";
    }
}

} // namespace xbtools
