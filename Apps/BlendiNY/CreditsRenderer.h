#pragma once

#include "CreditsLayout.h"
#include "CreditsScreen.h"

#include <eacp/GPU/Frame/Frame.h>
#include <eacp/GPUWidgets/View/VertexColorShader.h>
#include <eacp/Text/TextRenderer.h>

// Draws the credits over what the frame shows already. Main thread only.
class CreditsRenderer
{
public:
    CreditsRenderer();

    // Tells the screen how much there is to scroll through. Call with no pass open.
    void draw(eacp::GPU::Frame& frame, CreditsScreen& screen);

private:
    void fitTo(float width);

    // Lines that reach out of the area fade.
    void write(const CreditsLayout& layout,
               const eacp::Graphics::Rect& area,
               float scroll);

    void fill(const eacp::Graphics::Rect& area, const eacp::Graphics::Color& colour);

    blendiny::Credits::Paragraphs paragraphs;
    CreditsLayout credits;
    CreditsLayout hint;

    eacp::Text::TextRenderer text;
    eacp::Vector<eacp::GPUWidgets::GradientVertex> fills;
    eacp::GPUWidgets::VertexColorShader fillShader;
};
