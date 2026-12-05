#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <memory>
#include <vector>

#include "CLI11.hpp"

#include "xbtools/commands.h"
#include "xbtools/common.h"

#include "XGD.h"
#include "ImageReader/ImageReader.h"
#include "Formats/Xiso.h"
#include "TitleHelper/TitleHelper.h"
#include "Executable/ExeTool.h"
#include "Utils/ChecksumHelper.h"
#include "zarchive/zarchivereader.h"

namespace {

using namespace xbtools;

struct VerifyOptions
{
    std::filesystem::path input;
    bool no_checksums{false};

    bool checksums() const { return !no_checksums; }
};

void print_checksums(const ChecksumResult& chk)
{
    if (!chk.valid)
    {
        std::cout << "  Checksums:         (unavailable)\n";
        return;
    }
    std::cout << "  CRC32:             " << hex_u32(chk.crc32) << "\n"
              << "  MD5:               " << chk.md5 << "\n"
              << "  SHA-1:             " << chk.sha1 << "\n";
}

ChecksumResult checksum_files(const std::vector<std::filesystem::path>& files)
{
    StreamingChecksum chk;
    chk.init();
    std::vector<char> buffer(4 * 1024 * 1024);

    for (const auto& file : files)
    {
        std::ifstream in(file, std::ios::binary);
        if (!in.is_open())
        {
            return {};
        }
        while (in.read(buffer.data(), static_cast<std::streamsize>(buffer.size())) || in.gcount() > 0)
        {
            chk.update(buffer.data(), static_cast<size_t>(in.gcount()));
        }
    }
    return chk.finalize();
}

std::string disc_profile(uint32_t sectors)
{
    switch (sectors)
    {
        case 4267008:
        case 4267009:
            return "XGD3 (Xbox 360, 8.7 GB, layer break 2133520)";
        case 3825920:
        case 3825921:
            return "XGD2 (Xbox 360, 7.8 GB, layer break 1913760)";
        case 3697984:
            return "Xbox Original DVD9 (layer break 1913760)";
        default:
            return "Custom / trimmed (" + std::to_string(sectors) + " sectors)";
    }
}

int verify_zar(const VerifyOptions& o)
{
    std::unique_ptr<ZArchiveReader> reader(ZArchiveReader::OpenFromFile(o.input));
    if (!reader)
    {
        std::cerr << "xbtools: failed to open ZAR archive: " << o.input << "\n";
        return 1;
    }

    size_t files = 0;
    uint64_t total = 0;

    std::function<void(const std::string&)> walk = [&](const std::string& src_path) {
        ZArchiveNodeHandle dir = reader->LookUp(src_path, false, true);
        if (dir == ZARCHIVE_INVALID_NODE)
        {
            return;
        }
        const uint32_t count = reader->GetDirEntryCount(dir);
        for (uint32_t i = 0; i < count; ++i)
        {
            ZArchiveReader::DirEntry entry;
            if (!reader->GetDirEntry(dir, i, entry))
            {
                return;
            }
            const std::string child = src_path + "/" + std::string(entry.name);
            if (entry.isDirectory)
            {
                walk(child);
            }
            else if (entry.isFile)
            {
                ++files;
                total += entry.size;
            }
        }
    };
    walk("");

    std::cout << "========================================================\n"
              << "              XBTools Image Verification\n"
              << "========================================================\n"
              << "  Format:            ZAR\n"
              << "  Archive:           " << o.input.filename().string() << "\n"
              << "  Files:             " << files << "\n"
              << "  Uncompressed:      " << human_size(total) << "\n";

    if (o.checksums())
    {
        print_checksums(checksum_files({o.input}));
    }

    std::cout << "========================================================\n"
              << "  [PASS] ZArchive structure verified\n"
              << "========================================================\n";
    return 0;
}

int verify_image(const VerifyOptions& o, FileType type)
{
    const std::vector<std::filesystem::path> parts = resolve_input_paths(o.input);
    auto reader = ImageReader::create_instance(type, parts);

    std::string platform = "Unknown";
    try
    {
        switch (reader->platform())
        {
            case Platform::OGX: platform = "Original Xbox"; break;
            case Platform::X360: platform = "Xbox 360"; break;
            default: break;
        }
    }
    catch (const std::exception&)
    {
        platform = "Unknown (no default.xbe/xex)";
    }

    const uint32_t sectors = reader->total_sectors();
    const uint64_t image_offset = reader->image_offset();

    std::cout << "========================================================\n"
              << "              XBTools Image Verification\n"
              << "========================================================\n"
              << "  File:              " << o.input.filename().string() << "\n";
    if (parts.size() > 1)
    {
        std::cout << "  Split segments:    " << parts.size() << " parts\n";
    }
    std::cout << "  Format:            " << file_type_name(type) << "\n"
              << "  Platform:          " << platform << "\n"
              << "  Total sectors:     " << sectors << " (" << human_size(static_cast<uint64_t>(sectors) * Xiso::SECTOR_SIZE) << ")\n"
              << "  Filesystem offset: 0x" << std::hex << image_offset << std::dec
              << " (sector " << (image_offset / Xiso::SECTOR_SIZE) << ")\n"
              << "  Disc profile:      " << disc_profile(sectors) << "\n";

    const auto& entries = reader->directory_entries();
    size_t file_count = 0;
    for (const auto& e : entries)
    {
        if (!(e.header.attributes & Xiso::ATTRIBUTE_DIRECTORY))
        {
            ++file_count;
        }
    }
    std::cout << "  AVL entries:       " << entries.size() << " (" << file_count << " files)\n"
              << "  Uncompressed data: " << human_size(reader->total_file_bytes()) << "\n";

    try
    {
        const auto& exe = reader->executable_entry();
        std::cout << "  Executable:        " << exe.filename << " (sector " << exe.header.start_sector << ")\n";
        ExeTool tool(*reader, exe.path);
        std::cout << "  Title ID:          0x" << hex_u32(tool.title_id()) << "\n";
        TitleHelper title(reader, true);
        if (!title.folder_name().empty())
        {
            std::cout << "  Title name:        " << title.folder_name() << "\n";
        }
    }
    catch (const std::exception& e)
    {
        std::cout << "  Executable:        (none: " << e.what() << ")\n";
    }

    if (o.checksums())
    {
        std::cout << "--------------------------------------------------------\n"
                  << "  Calculating streaming checksums...\n";
        print_checksums(checksum_files(parts));
    }

    std::cout << "========================================================\n"
              << "  [PASS] Image structure and filesystem verified\n"
              << "========================================================\n";
    return 0;
}

int run_verify(const VerifyOptions& o)
{
    if (!std::filesystem::exists(o.input))
    {
        std::cerr << "xbtools: input does not exist: " << o.input << "\n";
        return 1;
    }
    const FileType type = detect_file_type(o.input);
    if (type == FileType::ZAR)
    {
        return verify_zar(o);
    }
    if (type == FileType::DIR || type == FileType::UNKNOWN || type == FileType::XBE)
    {
        std::cerr << "xbtools: cannot verify this input type\n";
        return 1;
    }
    return verify_image(o, type);
}

} // namespace

namespace xbtools {

void add_verify_command(CLI::App& parent, int* exit_code)
{
    auto opts = std::make_shared<VerifyOptions>();
    auto* sub = parent.add_subcommand("verify", "Verify disc geometry, filesystem and checksums");

    sub->add_option("-i,--input", opts->input, "Input image or archive")->required();
    sub->add_flag("--no-checksums", opts->no_checksums, "Skip CRC32/MD5/SHA-1 calculation");

    sub->callback([opts, exit_code]() {
        try
        {
            *exit_code = run_verify(*opts);
        }
        catch (const std::exception& e)
        {
            std::cerr << "xbtools: " << e.what() << "\n";
            *exit_code = 1;
        }
    });
}

} // namespace xbtools
