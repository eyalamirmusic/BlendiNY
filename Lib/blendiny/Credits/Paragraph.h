#pragma once

#include <eacp/Core/Utils/Containers.h>

#include <cstdint>
#include <string>

namespace blendiny::Credits
{
enum class ParagraphKind : std::uint8_t
{
    Title,
    Heading,
    SourceName,
    Body
};

struct Paragraph
{
    ParagraphKind kind = ParagraphKind::Body;

    // UTF-8 without line breaks.
    std::string text;
};

using Paragraphs = eacp::Vector<Paragraph>;
} // namespace blendiny::Credits
