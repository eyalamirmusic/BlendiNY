#include "Notices.h"

#include <blendiny/GameData/GameData.h>

#include <Miro/Json.h>

#include <eacp/Core/Utils/Strings.h>

#include <map>
#include <optional>
#include <set>
#include <string_view>

namespace blendiny::Credits
{
using namespace eacp;

namespace
{
std::string_view embeddedText(const std::string& name)
{
    auto bytes = GameData::get(name);
    return {reinterpret_cast<const char*>(bytes.data()), (std::size_t) bytes.size()};
}

// Joins the lines up to each blank one.
Vector<std::string> splitIntoParagraphs(std::string_view text)
{
    auto paragraphs = Vector<std::string> {};
    auto startsNew = true;

    auto addLine = [&](std::string_view line)
    {
        auto words = Strings::trimmedView(line);

        if (words.empty())
        {
            startsNew = true;
            return;
        }

        if (startsNew)
            paragraphs.add(std::string {words});
        else
            paragraphs.back().append(" ").append(words);

        startsNew = false;
    };

    Strings::forEachLine(text, addLine);
    return paragraphs;
}

struct MarkdownLink
{
    std::string_view label;
    std::string_view target;
    std::size_t length = 0;
};

std::optional<MarkdownLink> readLink(std::string_view text)
{
    auto labelEnd = text.find("](");

    if (!text.starts_with('[') || labelEnd == std::string_view::npos)
        return std::nullopt;

    auto targetStart = labelEnd + 2;
    auto targetEnd = text.find(')', targetStart);

    if (targetEnd == std::string_view::npos)
        return std::nullopt;

    return MarkdownLink {.label = text.substr(1, labelEnd - 1),
                         .target = text.substr(targetStart, targetEnd - targetStart),
                         .length = targetEnd + 1};
}

std::string withoutInlineMarkdown(std::string_view text)
{
    auto plain = std::string {};

    while (!text.empty())
    {
        if (auto link = readLink(text))
        {
            plain.append(link->label);

            if (link->target.starts_with("http"))
                plain.append(" (").append(link->target).append(")");

            text.remove_prefix(link->length);
            continue;
        }

        if (!text.starts_with('*') && !text.starts_with('`'))
            plain.push_back(text.front());

        text.remove_prefix(1);
    }

    return plain;
}

void addMarkdownLine(Paragraphs& paragraphs, std::string_view line)
{
    line = Strings::trimmedView(line);

    if (line.empty())
        return;

    constexpr auto bullet = std::string_view {"* "};
    auto isHeading = line.starts_with('#');

    if (isHeading)
        line = Strings::trimmedView(line, "# ");
    else if (line.starts_with(bullet))
        line.remove_prefix(bullet.size());

    paragraphs.add({isHeading ? ParagraphKind::Heading : ParagraphKind::Body,
                    withoutInlineMarkdown(line)});
}
} // namespace

Paragraphs getBlendisLicence()
{
    auto licence = Paragraphs {};

    for (auto& paragraph: splitIntoParagraphs(embeddedText("LICENSE")))
        licence.add({ParagraphKind::Body, paragraph});

    return licence;
}

Paragraphs getBlendisNotices()
{
    auto notices = Paragraphs {};
    Strings::forEachLine(embeddedText("NOTICES.md"),
                         [&](std::string_view line)
                         { addMarkdownLine(notices, line); });

    return notices;
}

Paragraphs getDataFileSources()
{
    auto notices = Miro::Json::parse(embeddedText("ASSET_NOTICES.json"));
    auto titlesByAuthor = std::map<std::string, std::set<std::string>> {};

    for (auto& [name, file]: notices["files"].asObject())
    {
        if (!GameData::contains(name))
            continue;

        for (auto& source: file["sources"].asArray())
            titlesByAuthor[source["author"].asString()].insert(
                source["title"].asString());
    }

    auto sources = Paragraphs {};

    for (auto& [author, titles]: titlesByAuthor)
    {
        auto listed = Vector<std::string> {};

        for (auto& title: titles)
            listed.add(title);

        sources.add(
            {ParagraphKind::Body, author + ": " + Strings::join(listed, "; ")});
    }

    return sources;
}
} // namespace blendiny::Credits
