#include <chrono>
#include <iostream>
#include <memory>
#include <thread>

#include "CLI11.hpp"

#include "xbtools/commands.h"
#include "xbtools/common.h"

#include "XGD.h"
#include "TitleHelper/TitleHelper.h"
#include "ImageReader/ImageReader.h"
#include "ImageWriter/XisoWriter/XisoWriter.h"
#include "ImageWriter/CSOWriter/CSOWriter.h"
#include "ImageWriter/CCIWriter/CCIWriter.h"
#include "ImageWriter/GoDWriter/GoDWriter.h"
#include "ImageWriter/ZARWriter/ZARWriter.h"
#include "Executable/AttachXbeTool.h"
#include "Utils/ChecksumHelper.h"

namespace {

using namespace xbtools;

struct ConvertOptions
{
    std::filesystem::path input;
    std::filesystem::path output;

    bool xiso{false};
    bool cso{false};
    bool cci{false};
    bool god{false};
    bool zar{false};
    bool extract{false};

    bool xemu{false};
    bool xenia{false};
    bool ogxbox{false};
    bool xbox360{false};

    bool scrub{false};
    bool partial_scrub{false};
    bool attach_xbe{false};
    bool split{false};
    bool smart_rename{false};
    bool trim{false};
    bool online{false};
    bool checksum{false};

    int threads{0};
    int compression_level{0};
};

FileType requested_output_type(const ConvertOptions& o)
{
    if (o.xiso) return FileType::ISO;
    if (o.cso) return FileType::CSO;
    if (o.cci) return FileType::CCI;
    if (o.god) return FileType::GoD;
    if (o.zar) return FileType::ZAR;
    if (o.extract) return FileType::DIR;

    // Emulator presets only pick a default when no explicit format is given.
    if (o.xemu || o.xenia) return FileType::ISO;
    if (o.ogxbox) return FileType::DIR;
    if (o.xbox360) return FileType::GoD;
    return FileType::UNKNOWN;
}

OutputSettings build_settings(const ConvertOptions& o, FileType out_type)
{
    OutputSettings s;
    s.file_type = out_type;
    s.split = o.split;
    s.attach_xbe = o.attach_xbe;
    s.smart_rename = o.smart_rename;
    s.calculate_checksum = o.checksum;
    s.compression_level = o.compression_level;

    if (o.scrub)
    {
        s.scrub_type = ScrubType::FULL;
    }
    else if (o.partial_scrub || o.trim)
    {
        s.scrub_type = ScrubType::PARTIAL;
    }
    else if (o.xemu || o.xenia || o.xbox360)
    {
        s.scrub_type = ScrubType::FULL;
    }

    s.threads = (o.threads > 0) ? o.threads : static_cast<int>(std::thread::hardware_concurrency());
    if (s.threads <= 0)
    {
        s.threads = 1;
    }
    s.offline_mode = !o.online;
    return s;
}

std::string title_base_name(const std::filesystem::path& in_path, TitleHelper* title, bool smart_rename)
{
    if (title)
    {
        if (smart_rename)
        {
            uint32_t tid = title->xex_cert().title_id ? title->xex_cert().title_id : title->xbe_cert().title_id;
            std::string name = title->folder_name();
            if (tid != 0)
            {
                return "[" + hex_u32(tid) + "] " + name;
            }
            if (!name.empty())
            {
                return name;
            }
        }
        if (!title->iso_name().empty())
        {
            return title->iso_name();
        }
    }
    std::string stem = in_path.stem().string();
    return stem.empty() ? std::string("output") : stem;
}

std::filesystem::path compute_output_path(FileType out_type, const std::filesystem::path& out_arg,
                                          const std::filesystem::path& in_path, TitleHelper* title,
                                          const OutputSettings& settings)
{
    const std::string name = title_base_name(in_path, title, settings.smart_rename);
    const std::string ext = file_type_extension(out_type);

    if (!ext.empty() && !std::filesystem::is_directory(out_arg))
    {
        if (to_lower(out_arg.extension().string()) == "." + ext)
        {
            return out_arg;
        }
    }

    switch (out_type)
    {
        case FileType::DIR:
            return out_arg / (title && !title->folder_name().empty() ? title->folder_name() : name);
        case FileType::GoD:
            return out_arg / (title && !title->god_folder_name().empty() ? title->god_folder_name() : name);
        case FileType::ZAR:
            return out_arg / (name + ".zar");
        case FileType::ISO:
            return out_arg / (name + ".iso");
        case FileType::CSO:
            return out_arg / (name + ".cso");
        case FileType::CCI:
            return out_arg / (name + ".cci");
        default:
            return out_arg / name;
    }
}

int run_convert(const ConvertOptions& o)
{
    if (!std::filesystem::exists(o.input))
    {
        std::cerr << "xbtools: input does not exist: " << o.input << "\n";
        return 1;
    }

    const FileType in_type = detect_file_type(o.input);
    if (in_type == FileType::UNKNOWN)
    {
        std::cerr << "xbtools: unrecognised input type: " << o.input << "\n";
        return 1;
    }
    if (in_type == FileType::XBE)
    {
        std::cerr << "xbtools: XBE input is not a disc image\n";
        return 1;
    }

    const FileType out_type = requested_output_type(o);
    if (out_type == FileType::UNKNOWN)
    {
        std::cerr << "xbtools: no output format selected (use --xiso/--cso/--cci/--god/--zar/--extract "
                     "or an emulator preset)\n";
        return 2;
    }
    if (out_type == FileType::DIR && in_type == FileType::DIR)
    {
        std::cerr << "xbtools: input is already loose files; nothing to extract\n";
        return 2;
    }

    const OutputSettings settings = build_settings(o, out_type);

    // ZAR archives are not exposed through ImageReader; unpack to a temp dir first.
    std::filesystem::path temp_dir;
    std::filesystem::path effective_in = o.input;
    FileType read_type = in_type;
    if (in_type == FileType::ZAR)
    {
        const auto stamp = std::chrono::high_resolution_clock::now().time_since_epoch().count();
        temp_dir = std::filesystem::temp_directory_path() / ("xbtools_zar_" + std::to_string(stamp));
        std::filesystem::create_directories(temp_dir);
        if (extract_zar_archive(o.input, temp_dir, "", true) != 0)
        {
            std::error_code ec;
            std::filesystem::remove_all(temp_dir, ec);
            return 1;
        }
        effective_in = temp_dir;
        read_type = FileType::DIR;
    }

    std::shared_ptr<ImageReader> reader;
    if (read_type != FileType::DIR)
    {
        reader = ImageReader::create_instance(read_type, resolve_input_paths(effective_in));
    }

    // Title metadata is optional: some images have no default.xbe/xex.
    std::unique_ptr<TitleHelper> title;
    try
    {
        if (read_type == FileType::DIR)
        {
            title = std::make_unique<TitleHelper>(effective_in, settings.offline_mode);
        }
        else
        {
            title = std::make_unique<TitleHelper>(reader, settings.offline_mode);
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << "xbtools: continuing without title metadata (" << e.what() << ")\n";
    }

    if (out_type == FileType::GoD && !title)
    {
        std::cerr << "xbtools: GoD output requires readable title metadata\n";
        return 1;
    }

    const std::filesystem::path out_path = compute_output_path(out_type, o.output, o.input, title.get(), settings);

    std::vector<std::filesystem::path> produced;
    if (out_type == FileType::DIR)
    {
        if (extract_reader(*reader, out_path, "", true) != 0)
        {
            std::cerr << "xbtools: extraction failed\n";
            return 1;
        }
        produced = {out_path};
    }
    else
    {
        std::unique_ptr<ImageWriter> writer;
        switch (out_type)
        {
            case FileType::ISO:
                writer = reader ? std::unique_ptr<ImageWriter>(new XisoWriter(reader, settings.scrub_type, settings.split, settings.calculate_checksum))
                                : std::unique_ptr<ImageWriter>(new XisoWriter(effective_in, settings.split, settings.calculate_checksum));
                break;
            case FileType::CSO:
                writer = reader ? std::unique_ptr<ImageWriter>(new CSOWriter(reader, settings.scrub_type, settings.compression_level))
                                : std::unique_ptr<ImageWriter>(new CSOWriter(effective_in, settings.compression_level));
                break;
            case FileType::CCI:
                writer = reader ? std::unique_ptr<ImageWriter>(new CCIWriter(reader, settings.scrub_type, settings.compression_level))
                                : std::unique_ptr<ImageWriter>(new CCIWriter(effective_in, settings.compression_level));
                break;
            case FileType::ZAR:
                writer = reader ? std::unique_ptr<ImageWriter>(new ZARWriter(reader, settings.compression_level, settings.threads))
                                : std::unique_ptr<ImageWriter>(new ZARWriter(effective_in, settings.compression_level, settings.threads));
                break;
            case FileType::GoD:
                writer = reader ? std::unique_ptr<ImageWriter>(new GoDWriter(reader, *title, settings.scrub_type))
                                : std::unique_ptr<ImageWriter>(new GoDWriter(effective_in, *title));
                break;
            default:
                break;
        }

        produced = writer->convert(out_path);

        if (settings.attach_xbe && title && title->platform() == Platform::OGX)
        {
            AttachXbeTool attach(*title);
            attach.generate_attach_xbe(produced.front().parent_path() / "default.xbe");
            std::cout << "Wrote attach XBE: " << (produced.front().parent_path() / "default.xbe") << "\n";
        }
    }

    for (const auto& p : produced)
    {
        std::cout << "Output: " << p << "\n";
    }

    if (settings.calculate_checksum)
    {
        for (const auto& p : produced)
        {
            std::error_code ec;
            if (!std::filesystem::is_regular_file(p, ec))
            {
                continue;
            }
            ChecksumResult chk = calculate_file_checksums(p);
            if (chk.valid)
            {
                std::cout << "  " << p.filename().string() << "\n"
                          << "    CRC32: " << hex_u32(chk.crc32) << "\n"
                          << "    MD5:   " << chk.md5 << "\n"
                          << "    SHA-1: " << chk.sha1 << "\n";
            }
        }
    }

    if (!temp_dir.empty())
    {
        std::error_code ec;
        std::filesystem::remove_all(temp_dir, ec);
    }
    return 0;
}

} // namespace

namespace xbtools {

void add_convert_command(CLI::App& parent, int* exit_code)
{
    auto opts = std::make_shared<ConvertOptions>();
    auto* sub = parent.add_subcommand("convert", "Convert between disc image formats");

    sub->add_option("-i,--input", opts->input, "Input image, archive or directory")->required();
    sub->add_option("-o,--output", opts->output, "Output file or directory")->required();

    auto* formats = sub->add_option_group("Output format (choose one)");
    formats->add_flag("--xiso,--iso", opts->xiso, "Write XISO (.iso)");
    formats->add_flag("--cso", opts->cso, "Write CSO");
    formats->add_flag("--cci", opts->cci, "Write CCI");
    formats->add_flag("--god", opts->god, "Write GoD");
    formats->add_flag("--zar", opts->zar, "Write ZAR");
    formats->add_flag("--extract", opts->extract, "Extract to loose files (DIR)");

    auto* presets = sub->add_option_group("Emulator presets");
    presets->add_flag("--xemu", opts->xemu, "xemu preset (XISO, full scrub)");
    presets->add_flag("--xenia", opts->xenia, "Xenia preset (XISO, full scrub)");
    presets->add_flag("--ogxbox", opts->ogxbox, "Original Xbox preset (loose files)");
    presets->add_flag("--xbox360", opts->xbox360, "Xbox 360 preset (GoD, full scrub)");

    sub->add_flag("--scrub", opts->scrub, "Full scrub: zero unused sectors");
    sub->add_flag("--partial-scrub", opts->partial_scrub, "Partial scrub: keep only used sectors");
    sub->add_flag("--trim", opts->trim, "Trim unused sectors (partial scrub)");
    sub->add_flag("--attach-xbe", opts->attach_xbe, "Generate attach.xbe for OGX output");
    sub->add_flag("--split", opts->split, "Split output at the 4 GB boundary");
    sub->add_flag("--smart-rename", opts->smart_rename, "Name output as [TitleID] GameName");
    sub->add_flag("--checksum", opts->checksum, "Print CRC32/MD5/SHA-1 of output");
    sub->add_flag("--online", opts->online, "Allow online title lookups");
    sub->add_option("--threads", opts->threads, "Worker thread count (default: all cores)");
    sub->add_option("-l,--compression-level", opts->compression_level, "Compression level (1-19)");

    sub->callback([opts, exit_code]() {
        try
        {
            *exit_code = run_convert(*opts);
        }
        catch (const std::exception& e)
        {
            std::cerr << "xbtools: " << e.what() << "\n";
            *exit_code = 1;
        }
    });
}

} // namespace xbtools
