#ifndef XBTOOLS_COMMANDS_H
#define XBTOOLS_COMMANDS_H

#include <filesystem>
#include <string>

namespace CLI { class App; }

class ImageReader;

namespace xbtools {

void add_convert_command(CLI::App& parent, int* exit_code);
void add_verify_command(CLI::App& parent, int* exit_code);
void add_extract_command(CLI::App& parent, int* exit_code);
void add_list_command(CLI::App& parent, int* exit_code);
void add_rewrite_command(CLI::App& parent, int* exit_code);

// Shared by `extract` and by `convert --extract`. Returns 0 on success.
int extract_reader(ImageReader& reader, const std::filesystem::path& out_dir,
                   const std::string& filter, bool include_system_update);

// Extract a ZAR archive (optionally filtered). Returns 0 on success.
int extract_zar_archive(const std::filesystem::path& archive, const std::filesystem::path& out_dir,
                        const std::string& filter, bool include_system_update);

} // namespace xbtools

#endif // XBTOOLS_COMMANDS_H
