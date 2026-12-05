#include <functional>
#include <iomanip>
#include <iostream>
#include <memory>

#include "CLI11.hpp"

#include "xbtools/commands.h"
#include "xbtools/common.h"

#include "XGD.h"
#include "ImageReader/ImageReader.h"
#include "Formats/Xiso.h"
#include "zarchive/zarchivereader.h"

namespace {

using namespace xbtools;

struct ListOptions
{
    std::filesystem::path input;
    bool long_format{true};
};

void print_row(const std::string& path, uint64_t size, uint64_t sector, uint64_t offset, uint8_t attrs)
{
    const char type = (attrs & Xiso::ATTRIBUTE_DIRECTORY) ? 'D' : 'F';
    std::cout << type << "  "
              << "0x" << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(attrs) << std::dec << std::setfill(' ') << "  "
              << std::setw(12) << size << "  "
              << std::setw(10) << sector << "  "
              << "0x" << std::hex << std::setw(10) << offset << std::dec << "  "
              << path << "\n";
}

int list_zar(const std::filesystem::path& archive)
{
    std::unique_ptr<ZArchiveReader> reader(ZArchiveReader::OpenFromFile(archive));
    if (!reader)
    {
        std::cerr << "xbtools: failed to open ZAR archive: " << archive << "\n";
        return 1;
    }

    std::cout << "T   Attr  " << std::setw(12) << "Size" << "  " << std::setw(10) << "Sector"
              << "  " << std::setw(12) << "Offset" << "  Path\n";

    uint64_t total = 0;
    size_t files = 0;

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
            const std::string name(entry.name);
            const std::string child = src_path + "/" + name;
            if (entry.isDirectory)
            {
                std::cout << "D  0x10  " << std::setw(12) << 0 << "  " << std::setw(10) << 0
                          << "  0x" << std::hex << std::setw(10) << 0 << std::dec << "  " << child << "\n";
                walk(child);
            }
            else if (entry.isFile)
            {
                total += entry.size;
                ++files;
                std::cout << "F  0x20  " << std::setw(12) << entry.size << "  " << std::setw(10) << 0
                          << "  0x" << std::hex << std::setw(10) << 0 << std::dec << "  " << child << "\n";
            }
        }
    };

    walk("");
    std::cout << "\n" << files << " file(s), " << human_size(total) << " total\n";
    return 0;
}

int list_image(const std::filesystem::path& input, FileType type)
{
    auto reader = ImageReader::create_instance(type, resolve_input_paths(input));

    std::cout << "T   Attr  " << std::setw(12) << "Size" << "  " << std::setw(10) << "Sector"
              << "  " << std::setw(12) << "Offset" << "  Path\n";

    const uint64_t image_offset = reader->image_offset();
    uint64_t total = 0;
    size_t files = 0;

    for (const auto& entry : reader->directory_entries())
    {
        const uint64_t offset = image_offset + static_cast<uint64_t>(entry.header.start_sector) * Xiso::SECTOR_SIZE;
        print_row(entry.path.generic_string(), entry.header.file_size, entry.header.start_sector, offset,
                  entry.header.attributes);
        if (!(entry.header.attributes & Xiso::ATTRIBUTE_DIRECTORY))
        {
            total += entry.header.file_size;
            ++files;
        }
    }

    std::cout << "\n" << files << " file(s), " << human_size(total) << " total\n";
    return 0;
}

int run_list(const ListOptions& o)
{
    if (!std::filesystem::exists(o.input))
    {
        std::cerr << "xbtools: input does not exist: " << o.input << "\n";
        return 1;
    }
    const FileType type = detect_file_type(o.input);
    if (type == FileType::ZAR)
    {
        return list_zar(o.input);
    }
    if (type == FileType::DIR || type == FileType::UNKNOWN || type == FileType::XBE)
    {
        std::cerr << "xbtools: unsupported input type for listing\n";
        return 1;
    }
    return list_image(o.input, type);
}

} // namespace

namespace xbtools {

void add_list_command(CLI::App& parent, int* exit_code)
{
    auto opts = std::make_shared<ListOptions>();
    auto* sub = parent.add_subcommand("list", "List the filesystem tree of a disc image");

    sub->add_option("-i,--input", opts->input, "Input image or archive")->required();

    sub->callback([opts, exit_code]() {
        try
        {
            *exit_code = run_list(*opts);
        }
        catch (const std::exception& e)
        {
            std::cerr << "xbtools: " << e.what() << "\n";
            *exit_code = 1;
        }
    });
}

} // namespace xbtools
