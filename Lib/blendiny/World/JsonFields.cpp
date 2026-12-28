#include "JsonFields.h"

#include "Errors.h"

#include <eacp/Core/Utils/Strings.h>

#include <cmath>
#include <limits>

namespace blendiny::World
{
namespace
{
class MemberScanner
{
public:
    explicit MemberScanner(std::string_view textToUse)
        : text(textToUse)
    {
    }

    JsonMembers scan()
    {
        auto members = JsonMembers {};
        expect('{');

        if (!consume('}'))
        {
            do
            {
                auto key = scanString();
                expect(':');
                members.try_emplace(key, scanValue());
            } while (consume(','));

            expect('}');
        }

        skipSpace();

        if (position != text.size())
            fail("the end of the text");

        return members;
    }

private:
    [[noreturn]] void fail(const std::string& expected) const
    {
        throw std::runtime_error("malformed JSON object: expected " + expected
                                 + " at byte " + std::to_string(position));
    }

    void skipSpace()
    {
        while (position < text.size()
               && (text[position] == ' ' || text[position] == '\t'
                   || text[position] == '\n' || text[position] == '\r'))
            ++position;
    }

    bool consume(char wanted)
    {
        skipSpace();

        if (position >= text.size() || text[position] != wanted)
            return false;

        ++position;
        return true;
    }

    void expect(char wanted)
    {
        if (!consume(wanted))
            fail(std::string {"'"} + wanted + "'");
    }

    std::string_view scanString()
    {
        expect('"');
        auto start = position;

        while (position < text.size() && text[position] != '"')
            position += text[position] == '\\' ? 2 : 1;

        if (position >= text.size())
            fail("a closing quote");

        auto content = text.substr(start, position - start);
        ++position;
        return content;
    }

    std::string_view scanValue()
    {
        skipSpace();
        auto start = position;
        auto depth = 0;

        while (position < text.size())
        {
            auto character = text[position];

            if (character == '"')
            {
                scanString();
                continue;
            }

            auto closes = character == '}' || character == ']';

            if (depth == 0 && (closes || character == ','))
                break;

            if (closes)
                --depth;
            else if (character == '{' || character == '[')
                ++depth;

            ++position;
        }

        return text.substr(start, position - start);
    }

    std::string_view text;
    std::size_t position = 0;
};

void requireRing(const Ring& ring)
{
    if (ring.size() < 3)
        throw std::runtime_error("a ring has fewer than 3 points");
}
} // namespace

JsonMembers splitMembers(std::string_view objectText)
{
    return MemberScanner {objectText}.scan();
}

Miro::JSON parseMember(const JsonMembers& members, const std::string& name)
{
    auto member = members.find(name);

    if (member == members.end())
        throw std::runtime_error("there is no '" + name + "' member");

    return withContext("member '" + name + "'",
                       [&] { return Miro::Json::parse(member->second); });
}

Miro::JSON parseOptionalMember(const JsonMembers& members, const std::string& name)
{
    if (!members.contains(name))
        return {};

    return parseMember(members, name);
}

JsonMembers splitOptionalMember(const JsonMembers& members, const std::string& name)
{
    auto member = members.find(name);

    if (member == members.end()
        || eacp::Strings::trimmedView(member->second) == "null")
        return {};

    return withContext("member '" + name + "'",
                       [&] { return splitMembers(member->second); });
}

const Miro::JSON& requireField(const Miro::JSON& object, std::string_view name)
{
    if (auto* field = Miro::Json::find(object.asObject(), name))
        return *field;

    throw std::runtime_error("there is no '" + std::string {name} + "' field");
}

void requireLength(const Miro::JSON& array, int length, const std::string& name)
{
    auto actual = array.asArray().size();

    if (actual != length)
        throw std::runtime_error(name + " has " + std::to_string(actual)
                                 + " elements instead of " + std::to_string(length));
}

int readInt(const Miro::JSON& value)
{
    auto wide = value.asInteger();

    if (wide < std::numeric_limits<int>::min()
        || wide > std::numeric_limits<int>::max())
        throw std::runtime_error(std::to_string(wide) + " does not fit an int");

    return (int) wide;
}

std::optional<int> readOptionalId(const Miro::JSON& value)
{
    auto id = readInt(value);

    if (id == 0)
        return {};

    return id;
}

float readFloat(const Miro::JSON& value)
{
    auto wide = value.asNumber();

    if (!(std::abs(wide) <= std::numeric_limits<float>::max()))
        throw std::runtime_error("a number does not fit a float");

    return (float) wide;
}

float readCentimetresAsMetres(const Miro::JSON& value)
{
    return readFloat(value) / 100.f;
}

float readDecimetresAsMetres(const Miro::JSON& value)
{
    return readFloat(value) / 10.f;
}

PointXZ readDecimetreOffset(const Miro::JSON& array, int index, PointXZ origin)
{
    return {origin.x + readDecimetresAsMetres(array[index]),
            origin.z + readDecimetresAsMetres(array[index + 1])};
}

eacp::Vector<PointXZ> readFlatCentimetrePoints(const Miro::JSON& array)
{
    auto& coordinates = array.asArray();

    if (coordinates.size() % 2 != 0)
        throw std::runtime_error("a point list has an odd number of coordinates");

    auto points = eacp::Vector<PointXZ> {};
    points.reserve(coordinates.size() / 2);

    for (auto index = 0; index < coordinates.size(); index += 2)
        points.add({readCentimetresAsMetres(coordinates[index]),
                    readCentimetresAsMetres(coordinates[index + 1])});

    return points;
}

Ring readFlatCentimetreRing(const Miro::JSON& array)
{
    auto ring = readFlatCentimetrePoints(array);
    requireRing(ring);
    return ring;
}

Ring readMetreRing(const Miro::JSON& array)
{
    auto ring = Ring {};
    ring.reserve(array.asArray().size());

    for (auto& point: array.asArray())
    {
        requireLength(point, 2, "a point");
        ring.add({readFloat(point[0]), readFloat(point[1])});
    }

    requireRing(ring);
    return ring;
}

std::string_view asText(GameData::Bytes bytes)
{
    return {reinterpret_cast<const char*>(bytes.data()), bytes.getSize()};
}
} // namespace blendiny::World
