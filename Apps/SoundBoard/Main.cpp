#include "Board.h"

#include <blendiny/SoundOutput/WavFiles.h>

#include <eacp/Core/App/Args.h>
#include <eacp/Core/Utils/Logging.h>

#include <optional>
#include <stdexcept>

using namespace eacp;
namespace SoundOutput = blendiny::SoundOutput;

namespace
{
int writeSounds(const FilePath& folder)
{
    try
    {
        auto numFiles =
            SoundOutput::writeAllSounds(folder, SoundOutput::makeClipCatalogue());
        LOG("Wrote ", numFiles, " files to ", folder.str());
        return 0;
    }
    catch (const std::runtime_error& error)
    {
        LOG(error.what());
        return 1;
    }
}
} // namespace

int main(int argc, char* argv[])
{
    auto wavFolder = std::optional<FilePath> {};
    auto cli = Args::Parser {"SoundBoard", "Plays each of BlendiNY's sounds."};
    cli.option("--write-wavs",
               wavFolder,
               "write every clip and a mixed scene to this folder, then quit");

    if (auto exitCode = cli.exitCodeFor(cli.parse(argc, argv)))
        return *exitCode;

    if (wavFolder)
        return writeSounds(*wavFolder);

    return Graphics::runWindowedApp<UI::HostFor<SoundBoard::Board>>(
        argc,
        argv,
        {.title = "BlendiNY sounds",
         .width = 720,
         .height = 760,
         .minWidth = 640,
         .minHeight = 400},
        UI::HostOptions {.focusRoot = true});
}
