#include <blendiny/Credits/Credits.h>
#include <blendiny/Credits/Notices.h>
#include <blendiny/GameData/GameData.h>

#include <eacp/Core/Utils/Strings.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <string_view>

using namespace nano;

namespace CreditsTests
{
using namespace blendiny;
using eacp::Strings::contains;

std::string textOf(const Credits::Paragraphs& paragraphs)
{
    auto text = std::string {};

    for (auto& paragraph: paragraphs)
        text.append(paragraph.text).append(" ");

    return text;
}

std::string embedded(const std::string& name)
{
    auto bytes = GameData::get(name);
    return {bytes.begin(), bytes.end()};
}

eacp::Vector<std::string> wordsOf(std::string text)
{
    std::ranges::replace(text, '\n', ' ');
    auto words = eacp::Vector<std::string> {};

    for (auto& word: eacp::Strings::split(text, ' '))
        if (!word.empty())
            words.add(word);

    return words;
}

auto tCreditsApp = test("Credits/sayWhatTheAppIsAndIsMadeWith") = []
{
    auto text = textOf(Credits::getCredits());

    for (auto* name:
         {"unofficial", "Manhattan", "Blendi", "eacp", "EACPModels", "MakeASound"})
        check(contains(text, name), name);
};

auto tCreditsSources = test("Credits/nameEverySource") = []
{
    auto text = textOf(Credits::getCredits());

    for (auto* source: {"OpenStreetMap contributors",
                        "ODbL",
                        "NYC Open Data",
                        "NYC Orthos 2024",
                        "\xC2\xA9 City of New York",
                        "CC BY 4.0",
                        "NYC Landmarks Preservation Commission",
                        "New York City Health Department",
                        "New York City Department of Transportation",
                        "PLUTO",
                        "bare-earth terrain",
                        "Metropolitan Transportation Authority",
                        "New Jersey Office of Information Technology",
                        "NJDEP",
                        "USA Structures",
                        "Oak Ridge National Laboratory",
                        "FEMA",
                        "Wikipedia",
                        "100STYLE",
                        "Ian Mason",
                        "Greg Zaal",
                        "Jarod Guest",
                        "Poly Haven",
                        "Rob Tuytel",
                        "Dario Barresi",
                        "Charlotte Baglioni",
                        "Jenelle van Heerden",
                        "Sergej Majboroda",
                        "Jan Burghardt",
                        "David Hoskins",
                        "libwebp"})
        check(contains(text, source), source);
};

auto tCreditsLicence = test("Credits/containEveryWordOfBlendisLicence") = []
{
    check(wordsOf(textOf(Credits::getBlendisLicence()))
          == wordsOf(embedded("LICENSE")));
    check(contains(textOf(Credits::getCredits()),
                   textOf(Credits::getBlendisLicence())));
};

auto tCreditsNotices = test("Credits/containBlendisNoticesWithoutMarkdown") = []
{
    auto text = textOf(Credits::getBlendisNotices());

    check(contains(textOf(Credits::getCredits()), text));

    for (auto* part: {"What travels with the game",
                      "Ian Mason's 100STYLE (https://www.ianxmason.com/100style/)",
                      "Preserve the OpenStreetMap "
                      "(https://www.openstreetmap.org/copyright) credit",
                      "establishes no right to distribute it."})
        check(contains(text, part), part);

    for (auto* mark: {"**", "](", "`", "# "})
        check(!contains(text, mark), mark);
};

auto tCreditsWebP = test("Credits/containLibwebpsLicenceAndPatentGrant") = []
{
    auto text = textOf(Credits::getWebPNotice());

    check(contains(textOf(Credits::getCredits()), text));

    for (auto* part: {"Copyright (c) 2010, Google Inc.",
                      "Redistributions in binary form must reproduce",
                      "THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS",
                      "Additional IP Rights Grant (Patents)"})
        check(contains(text, part), part);
};

auto tCreditsDataFiles = test("Credits/listTheSourcesOfTheEmbeddedFilesOnly") = []
{
    auto text = textOf(Credits::getDataFileSources());

    check(contains(text, "Metropolitan Transportation Authority: "));
    check(contains(text, "Kloofendal 48d Partly Cloudy (Pure Sky)"));
    check(contains(text, "USA Structures"));
    check(eacp::Strings::countOccurrences(text, "Building footprints") == 1);
    check(!contains(text, "Birdseye"));
};

auto tCreditsLines = test("Credits/haveNoLineBreaksOrEmptyParagraphs") = []
{
    for (auto& paragraph: Credits::getCredits())
    {
        check(!paragraph.text.empty());
        check(!contains(paragraph.text, "\n"));
    }
};
} // namespace CreditsTests
