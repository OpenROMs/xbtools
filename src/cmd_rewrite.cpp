#include <cstring>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>

#include "CLI11.hpp"

#include "xbtools/commands.h"
#include "xbtools/common.h"

#include "XGD.h"
#include "ImageReader/ImageReader.h"
#include "ImageWriter/XisoWriter/XisoWriter.h"
#include "Formats/Xiso.h"
#include "Utils/ChecksumHelper.h"

namespace {

using namespace xbtools;

struct RewriteOptions
{
    std::filesystem::path input;
    std::filesystem::path output;
    bool checksum{false};
};

// Ported from extract-xiso's verify_xiso(): the volume must start with the
// Xbox media magic before any rewrite is attempted.
bool has_xbox_magic(ImageReader& reader)
{
    std::vector<char> magic(Xiso::MAGIC_DATA_LEN);
    reader.read_bytes(reader.image_offset() + Xiso::MAGIC_OFFSET, magic.size(), magic.data());
    return std::memcmp(magic.data(), Xiso::MAGIC_DATA, Xiso::MAGIC_DATA_LEN) == 0;
}

std::filesystem::path output_path_for(const RewriteOptions& o)
{
    std::filesystem::path out = o.output;
    if (to_lower(out.extension().string()) == ".iso")
    {
        return out;
    }
    if (!out.has_extension() || std::filesystem::is_directory(out))
    {
        return out / (o.input.stem().string() + ".iso");
    }
    return out.string() + ".iso";
}

int run_rewrite(const RewriteOptions& o)
{
    if (!std::filesystem::exists(o.input))
    {
        std::cerr << "xbtools: input does not exist: " << o.input << "\n";
        return 1;
    }

    const FileType type = detect_file_type(o.input);
    if (type == FileType::DIR || type == FileType::ZAR || type == FileType::UNKNOWN || type == FileType::XBE)
    {
        std::cerr << "xbtools: rewrite needs an XISO/CSO/CCI/GoD image\n";
        return 1;
    }

    const std::vector<std::filesystem::path> parts = resolve_input_paths(o.input);
    auto reader = ImageReader::create_instance(type, parts);

    if (!has_xbox_magic(*reader))
    {
        std::cerr << "xbtools: input has no Xbox media magic; refusing to rewrite\n";
        return 1;
    }

    uint64_t original_bytes = 0;
    for (const auto& part : parts)
    {
        std::error_code ec;
        original_bytes += std::filesystem::file_size(part, ec);
    }

    const std::filesystem::path out = output_path_for(o);

    // FULL scrub builds a fresh AVL tree and lays files out sequentially, which
    // is the defrag pass: junk sectors and linked-list directory layouts are
    // discarded rather than copied.
    XisoWriter writer(reader, ScrubType::FULL, false, o.checksum);
    const std::vector<std::filesystem::path> produced = writer.convert(out);

    std::error_code ec;
    uint64_t new_bytes = 0;
    for (const auto& part : produced)
    {
        new_bytes += std::filesystem::file_size(part, ec);
    }

    std::cout << "Rewrote " << o.input << " -> " << produced.front() << "\n"
              << "  Input:  " << human_size(original_bytes) << "\n"
              << "  Output: " << human_size(new_bytes) << "\n";
    if (new_bytes < original_bytes)
    {
        std::cout << "  Saved:  " << human_size(original_bytes - new_bytes) << "\n";
    }
    else if (new_bytes > original_bytes)
    {
        std::cout << "  Delta:  +" << human_size(new_bytes - original_bytes)
                  << " (output is uncompressed XISO)\n";
    }

    if (o.checksum)
    {
        ChecksumResult chk = calculate_file_checksums(produced.front());
        if (chk.valid)
        {
            std::cout << "  CRC32: " << hex_u32(chk.crc32) << "\n"
                      << "  MD5:   " << chk.md5 << "\n"
                      << "  SHA-1: " << chk.sha1 << "\n";
        }
    }
    return 0;
}

} // namespace

namespace xbtools {

void add_rewrite_command(CLI::App& parent, int* exit_code)
{
    auto opts = std::make_shared<RewriteOptions>();
    auto* sub = parent.add_subcommand("rewrite", "Defragment an image and rebuild its AVL tree");

    sub->add_option("-i,--input", opts->input, "Input image")->required();
    sub->add_option("-o,--output", opts->output, "Output XISO path or directory")->required();
    sub->add_flag("--checksum", opts->checksum, "Print CRC32/MD5/SHA-1 of the rewritten image");

    sub->callback([opts, exit_code]() {
        try
        {
            *exit_code = run_rewrite(*opts);
        }
        catch (const std::exception& e)
        {
            std::cerr << "xbtools: " << e.what() << "\n";
            *exit_code = 1;
        }
    });
}

} // namespace xbtools
