#include <iostream>

#include "CLI11.hpp"
#include "xbtools/commands.h"
#include "xbtools/version.h"

int main(int argc, char** argv)
{
    CLI::App app{"Unified CLI toolkit for Original Xbox and Xbox 360 disc images.", XBTOOLS_NAME};
    app.set_version_flag("-V,--version", XBTOOLS_VERSION);
    app.require_subcommand(1);
    app.fallthrough(false);

    int exit_code = 0;
    xbtools::add_convert_command(app, &exit_code);
    xbtools::add_verify_command(app, &exit_code);
    xbtools::add_extract_command(app, &exit_code);
    xbtools::add_list_command(app, &exit_code);
    xbtools::add_rewrite_command(app, &exit_code);

    CLI11_PARSE(app, argc, argv);
    return exit_code;
}
