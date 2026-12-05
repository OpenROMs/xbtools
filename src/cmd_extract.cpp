#include <algorithm>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <vector>

#include "CLI11.hpp"

#include "xbtools/commands.h"
#include "xbtools/common.h"

#include "XGD.h"
#include "ImageReader/ImageReader.h"
#include "Formats/Xiso.h"
#include "zarchive/zarchivereader.h"

namespace {

using namespace xbtools;

bool is_system_update_path(const std::string& relative)
{
    return relative.rfind(Xiso::SYSTEM_UPDATE_DIR, 0) == 0;
}

bool path_is_safe(const std::filesystem::path& relative)
{
    if (relative.is_absolute())
    {
        return false;
    }
    for (const auto& part : relative)
    {
        if (part == "..")
        {
            return false;
        }
    }
    return true;
}

bool matches_filter(const std::string& filter, const std::string& relative, const std::string& filename)
{
    if (filter.empty())
    {
        return true;
    }
    return wildcard_match(filter, relative) || wildcard_match(filter, filename);
}

struct ExtractOptions
{
    std::filesystem::path input;
    std::filesystem::path output_dir;
    std::string filter;
    bool system_update{false};
};

int extract_zar_archive_impl(const std::filesystem::path& archive, const std::filesystem::path& out_dir,
                             const std::string& filter, bool include_system_update)
{
    std::unique_ptr<ZArchiveReader> reader(ZArchiveReader::OpenFromFile(archive));
    if (!reader)
    {
        std::cerr << "xbtools: failed to open ZAR archive: " << archive << "\n";
        return 1;
    }

    std::vector<uint8_t> buffer(XGD::BUFFER_SIZE);
    size_t extracted = 0;

    std::function<bool(const std::string&, const std::filesystem::path&)> walk =
        [&](const std::string& src_path, const std::filesystem::path& dest) -> bool {
        ZArchiveNodeHandle dir = reader->LookUp(src_path, false, true);
        if (dir == ZARCHIVE_INVALID_NODE)
        {
            return false;
        }
        const uint32_t count = reader->GetDirEntryCount(dir);
        for (uint32_t i = 0; i < count; ++i)
        {
            ZArchiveReader::DirEntry entry;
            if (!reader->GetDirEntry(dir, i, entry))
            {
                return false;
            }
            const std::string name(entry.name);
            const std::string child_src = src_path + "/" + name;
            const std::filesystem::path child_dest = dest / name;

            if (entry.isDirectory)
            {
                if (!include_system_update && is_system_update_path(name))
                {
                    continue;
                }
                std::filesystem::create_directories(child_dest);
                if (!walk(child_src, child_dest))
                {
                    return false;
                }
            }
            else if (entry.isFile)
            {
                std::string rel = child_src;
                while (!rel.empty() && rel.front() == '/')
                {
                    rel.erase(rel.begin());
                }
                if (!include_system_update && is_system_update_path(rel))
                {
                    continue;
                }
                if (!matches_filter(filter, rel, name))
                {
                    continue;
                }
                ZArchiveNodeHandle file = reader->LookUp(child_src, true, false);
                if (file == ZARCHIVE_INVALID_NODE)
                {
                    return false;
                }
                std::filesystem::create_directories(child_dest.parent_path());
                std::ofstream out(child_dest, std::ios::binary | std::ios::trunc);
                if (!out.is_open())
                {
                    std::cerr << "xbtools: cannot write " << child_dest << "\n";
                    return false;
                }
                uint64_t offset = 0;
                while (true)
                {
                    uint64_t n = reader->ReadFromFile(file, offset, buffer.size(), buffer.data());
                    if (n == 0)
                    {
                        break;
                    }
                    out.write(reinterpret_cast<const char*>(buffer.data()), static_cast<std::streamsize>(n));
                    offset += n;
                }
                ++extracted;
            }
        }
        return true;
    };

    std::filesystem::create_directories(out_dir);
    if (!walk("", out_dir))
    {
        std::cerr << "xbtools: ZAR extraction failed\n";
        return 1;
    }
    std::cout << "Extracted " << extracted << " file(s) to " << out_dir << "\n";
    return 0;
}

int run_extract(const ExtractOptions& o)
{
    if (!std::filesystem::exists(o.input))
    {
        std::cerr << "xbtools: input does not exist: " << o.input << "\n";
        return 1;
    }

    const FileType type = detect_file_type(o.input);
    if (type == FileType::DIR)
    {
        std::cerr << "xbtools: input is already a directory of loose files\n";
        return 1;
    }
    if (type == FileType::UNKNOWN || type == FileType::XBE)
    {
        std::cerr << "xbtools: unsupported input type\n";
        return 1;
    }
    if (type == FileType::ZAR)
    {
        return extract_zar_archive_impl(o.input, o.output_dir, o.filter, o.system_update);
    }

    auto reader = ImageReader::create_instance(type, resolve_input_paths(o.input));
    const int rc = extract_reader(*reader, o.output_dir, o.filter, o.system_update);
    if (rc == 0)
    {
        std::cout << "Extracted files to " << o.output_dir << "\n";
    }
    return rc;
}

} // namespace

namespace xbtools {

int extract_reader(ImageReader& reader, const std::filesystem::path& out_dir,
                   const std::string& filter, bool include_system_update)
{
    size_t extracted = 0;
    std::vector<char> buffer(XGD::BUFFER_SIZE);

    for (const auto& entry : reader.directory_entries())
    {
        if (entry.header.attributes & Xiso::ATTRIBUTE_DIRECTORY)
        {
            continue;
        }
        if (entry.path.empty() || !path_is_safe(entry.path))
        {
            std::cerr << "xbtools: skipping unsafe path: " << entry.path << "\n";
            continue;
        }

        const std::string relative = entry.path.generic_string();
        if (!include_system_update && is_system_update_path(relative))
        {
            continue;
        }
        if (!matches_filter(filter, relative, entry.filename))
        {
            continue;
        }

        const std::filesystem::path dest = out_dir / entry.path;
        std::error_code ec;
        std::filesystem::create_directories(dest.parent_path(), ec);

        std::ofstream out(dest, std::ios::binary | std::ios::trunc);
        if (!out.is_open())
        {
            std::cerr << "xbtools: cannot write " << dest << "\n";
            return 1;
        }

        uint64_t read_position = reader.image_offset() + static_cast<uint64_t>(entry.header.start_sector) * Xiso::SECTOR_SIZE;
        uint64_t remaining = entry.header.file_size;
        while (remaining > 0)
        {
            const size_t chunk = static_cast<size_t>(std::min<uint64_t>(remaining, buffer.size()));
            reader.read_bytes(read_position, chunk, buffer.data());
            out.write(buffer.data(), static_cast<std::streamsize>(chunk));
            read_position += chunk;
            remaining -= chunk;
        }
        ++extracted;
    }

    std::cout << "Extracted " << extracted << " file(s) to " << out_dir << "\n";
    return 0;
}

int extract_zar_archive(const std::filesystem::path& archive, const std::filesystem::path& out_dir,
                        const std::string& filter, bool include_system_update)
{
    return extract_zar_archive_impl(archive, out_dir, filter, include_system_update);
}

void add_extract_command(CLI::App& parent, int* exit_code)
{
    auto opts = std::make_shared<ExtractOptions>();
    auto* sub = parent.add_subcommand("extract", "Extract files from a disc image");

    sub->add_option("-i,--input", opts->input, "Input image or archive")->required();
    sub->add_option("-o,--output", opts->output_dir, "Output directory")->required();
    sub->add_option("--filter", opts->filter, "Extract only files matching this glob (e.g. \"*.xbe\")");
    sub->add_flag("--system-update", opts->system_update, "Include the $SystemUpdate directory");

    sub->callback([opts, exit_code]() {
        try
        {
            *exit_code = run_extract(*opts);
        }
        catch (const std::exception& e)
        {
            std::cerr << "xbtools: " << e.what() << "\n";
            *exit_code = 1;
        }
    });
}

} // namespace xbtools
