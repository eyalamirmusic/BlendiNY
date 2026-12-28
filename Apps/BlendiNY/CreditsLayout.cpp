#include "CreditsLayout.h"

#include <eacp/Core/Utils/Strings.h>
#include <eacp/UI/Common.h>
#include <eacp/UI/Widgets/EditorLines.h>

using namespace eacp;
using blendiny::Credits::ParagraphKind;

namespace
{
CreditsStyle makeStyle(float pointSize,
                       Text::FontStyle fontStyle,
                       float brightness,
                       float spaceBefore)
{
    constexpr auto lineHeightPerSize = 1.4f;

    return {.font = {.family = UI::defaultUIFontFamily(),
                     .pointSize = pointSize,
                     .style = fontStyle},
            .colour = {brightness, brightness, brightness, 1.f},
            .lineHeight = pointSize * lineHeightPerSize,
            .spaceBefore = spaceBefore};
}
} // namespace

const CreditsStyle& creditsStyleOf(ParagraphKind kind)
{
    using enum Text::FontStyle;

    static const auto title = makeStyle(30.f, Bold, 1.f, 0.f);
    static const auto heading = makeStyle(21.f, Bold, 1.f, 30.f);
    static const auto sourceName = makeStyle(15.f, Bold, 0.96f, 14.f);
    static const auto body = makeStyle(15.f, Regular, 0.82f, 8.f);

    switch (kind)
    {
        case ParagraphKind::Title:
            return title;
        case ParagraphKind::Heading:
            return heading;
        case ParagraphKind::SourceName:
            return sourceName;
        case ParagraphKind::Body:
            break;
    }

    return body;
}

CreditsLayout layOutCredits(const blendiny::Credits::Paragraphs& paragraphs,
                            float width,
                            const MeasureCredits& measure)
{
    auto layout = CreditsLayout {.width = width};

    for (auto& paragraph: paragraphs)
    {
        auto& style = creditsStyleOf(paragraph.kind);
        auto wrapped = UI::EditorLines {[&](std::string_view text)
                                        { return measure(text, style.font); }};
        wrapped.setWrapWidth(width);
        wrapped.setText(paragraph.text);

        if (!layout.lines.empty())
            layout.height += style.spaceBefore;

        for (auto index = 0; index < wrapped.getLineCount(); ++index)
        {
            auto line = wrapped.getLine(index);
            auto text = std::string_view {paragraph.text}.substr(
                (std::size_t) line.start, (std::size_t) (line.end - line.start));
            layout.lines.add({.text = Strings::trim(text),
                              .kind = paragraph.kind,
                              .top = layout.height});
            layout.height += style.lineHeight;
        }
    }

    return layout;
}
