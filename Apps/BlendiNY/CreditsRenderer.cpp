#include "CreditsRenderer.h"

#include <blendiny/Credits/Credits.h>

#include <algorithm>

using namespace eacp;
using blendiny::Credits::ParagraphKind;

namespace
{
constexpr auto widestPanel = 820.f;
constexpr auto scrollbarWidth = 4.f;
constexpr auto shortestThumb = 24.f;

constexpr auto howToLeave =
    "F1 or Escape closes the credits. Scroll with the wheel, the arrow keys or "
    "Page Up and Page Down.";

// Beside the area, as long as the shown share of the content.
Graphics::Rect thumbBeside(const Graphics::Rect& area,
                           float gap,
                           float contentHeight,
                           float scroll)
{
    auto shownShare = area.h / contentHeight;
    auto length = std::min(std::max(area.h * shownShare, shortestThumb), area.h);
    auto scrolledShare = scroll / (contentHeight - area.h);

    return {area.x + area.w + gap,
            area.y + (area.h - length) * scrolledShare,
            scrollbarWidth,
            length};
}

// 1 for a line inside the area, down to 0 for one that is half outside.
float opacityOf(float top, float height, const Graphics::Rect& area)
{
    auto outside = std::max(area.y - top, top + height - area.y - area.h);
    return std::clamp(1.f - 2.f * outside / height, 0.f, 1.f);
}
} // namespace

CreditsRenderer::CreditsRenderer()
    : paragraphs(blendiny::Credits::getCredits())
{
    fillShader.prepare(1,
                       false,
                       GPU::PrimitiveTopology::Triangles,
                       GPU::BlendMode::AlphaBlendOntoTransparent);
}

void CreditsRenderer::fitTo(float width)
{
    if (credits.width == width)
        return;

    auto measure = [&](std::string_view line, const Text::Font& font)
    { return text.measure(line, font); };

    credits = layOutCredits(paragraphs, width, measure);
    hint = layOutCredits({{ParagraphKind::Body, howToLeave}}, width, measure);
}

void CreditsRenderer::draw(GPU::Frame& frame, CreditsScreen& screen)
{
    auto size = frame.logicalSize();
    auto margin = std::clamp(size.x * 0.04f, 12.f, 32.f);
    auto panelWidth = std::min(size.x, widestPanel);
    auto panel =
        Graphics::Rect {(size.x - panelWidth) * 0.5f, 0.f, panelWidth, size.y};

    text.setViewport(size, frame.backingScale());
    fitTo(std::max(panel.w - 2.f * margin, 1.f));

    auto hintArea = Graphics::Rect {panel.x + margin,
                                    size.y - margin * 0.5f - hint.height,
                                    hint.width,
                                    hint.height};
    auto creditsArea = Graphics::Rect {panel.x + margin,
                                       margin,
                                       credits.width,
                                       std::max(hintArea.y - 2.f * margin, 1.f)};
    screen.setHeights(credits.height, creditsArea.h);

    fills.clear();
    fill({0.f, 0.f, size.x, size.y}, {0.f, 0.f, 0.f, 0.45f});
    fill(panel, {0.03f, 0.035f, 0.045f, 0.88f});

    if (credits.height > creditsArea.h)
        fill(thumbBeside(creditsArea,
                         (margin - scrollbarWidth) * 0.5f,
                         credits.height,
                         screen.getScroll()),
             {1.f, 1.f, 1.f, 0.4f});

    text.begin();
    write(hint, hintArea, 0.f);
    write(credits, creditsArea, screen.getScroll());

    auto pass = frame.beginPass({.clear = false});
    fillShader.viewport = {size.x, size.y};
    fillShader.setVertices(fills);
    pass.draw(fillShader);
    text.flush(pass);
}

void CreditsRenderer::write(const CreditsLayout& layout,
                            const Graphics::Rect& area,
                            float scroll)
{
    for (auto& line: layout.lines)
    {
        auto& style = creditsStyleOf(line.kind);
        auto top = area.y + line.top - scroll;
        auto opacity = opacityOf(top, style.lineHeight, area);

        if (opacity == 0.f)
            continue;

        auto ascent = text.ascent(style.font);
        auto glyphHeight = ascent + text.descent(style.font);
        auto baseline = top + (style.lineHeight - glyphHeight) * 0.5f + ascent;
        text.draw(line.text,
                  {area.x, baseline},
                  style.colour.withAlpha(opacity),
                  style.font);
    }
}

void CreditsRenderer::fill(const Graphics::Rect& area, const Graphics::Color& colour)
{
    auto right = area.x + area.w;
    auto bottom = area.y + area.h;
    auto topLeft = GPUWidgets::GradientVertex {{area.x, area.y}, colour};
    auto topRight = GPUWidgets::GradientVertex {{right, area.y}, colour};
    auto bottomLeft = GPUWidgets::GradientVertex {{area.x, bottom}, colour};
    auto bottomRight = GPUWidgets::GradientVertex {{right, bottom}, colour};

    for (auto& vertex:
         {topLeft, topRight, bottomLeft, bottomLeft, topRight, bottomRight})
        fills.add(vertex);
}
