#pragma once

#include <blendiny/Credits/Paragraph.h>

#include <eacp/Graphics/Primitives/Primitives.h>
#include <eacp/Text/Font.h>

#include <functional>
#include <string_view>

struct CreditsStyle
{
    eacp::Text::Font font;
    eacp::Graphics::Color colour;
    float lineHeight = 0.f;
    float spaceBefore = 0.f;
};

const CreditsStyle& creditsStyleOf(blendiny::Credits::ParagraphKind kind);

// The credits wrapped to a width, in points from the top.
struct CreditsLayout
{
    struct Line
    {
        std::string text;
        blendiny::Credits::ParagraphKind kind {};
        float top = 0.f;
    };

    eacp::Vector<Line> lines {};
    float width = 0.f;
    float height = 0.f;
};

using MeasureCredits =
    std::function<float(std::string_view text, const eacp::Text::Font& font)>;

CreditsLayout layOutCredits(const blendiny::Credits::Paragraphs& paragraphs,
                            float width,
                            const MeasureCredits& measure);
