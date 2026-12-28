#include <CreditsLayout.h>

#include <blendiny/Credits/Credits.h>

#include <NanoTest/NanoTest.h>

using namespace nano;

namespace CreditsLayoutTests
{
using blendiny::Credits::ParagraphKind;

float widthOf(std::string_view text, const eacp::Text::Font& font)
{
    constexpr auto advancePerSize = 0.6f;
    return (float) text.size() * font.pointSize * advancePerSize;
}

auto tCreditsLayoutFits = test("CreditsLayout/keepsEveryLineWithinTheWidth") = []
{
    auto paragraphs = blendiny::Credits::getCredits();

    for (auto width: {200.f, 400.f, 756.f})
    {
        auto layout = layOutCredits(paragraphs, width, widthOf);

        for (auto& line: layout.lines)
            check(widthOf(line.text, creditsStyleOf(line.kind).font) <= width,
                  line.text);
    }
};

auto tCreditsLayoutOrder = test("CreditsLayout/putsLinesBelowEachOther") = []
{
    auto layout = layOutCredits(blendiny::Credits::getCredits(), 400.f, widthOf);
    auto bottom = 0.f;

    for (auto& line: layout.lines)
    {
        check(line.top >= bottom);
        bottom = line.top + creditsStyleOf(line.kind).lineHeight;
    }

    check(layout.height == bottom);
};

auto tCreditsLayoutWords = test("CreditsLayout/losesNoWords") = []
{
    auto layout = layOutCredits(
        {{ParagraphKind::Body, "one two three four five"}}, 80.f, widthOf);
    auto joined = std::string {};

    for (auto& line: layout.lines)
        joined.append(joined.empty() ? "" : " ").append(line.text);

    check(layout.lines.size() > 1);
    check(joined == "one two three four five");
};
} // namespace CreditsLayoutTests
