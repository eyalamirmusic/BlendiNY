#include "Common.h"

#include <blendiny/World/JsonFields.h>
#include <blendiny/World/TileDecoder.h>

using namespace nano;
using namespace blendiny::World;

namespace JsonFieldsTests
{
auto tOptionalMember = test("JsonFields/absentAndNullMembersReadAsNull") = []
{
    auto members = splitMembers(R"({"list":[1],"nothing":null})");

    check(parseOptionalMember(members, "list").asArray().size() == 1);
    check(parseOptionalMember(members, "nothing").isNull());
    check(parseOptionalMember(members, "absent").isNull());
};

auto tNestedMember = test("JsonFields/absentAndNullObjectsHaveNoMembers") = []
{
    auto members =
        splitMembers(R"({"object":{"a":1,"b":2},"nothing": null ,"list":[1]})");

    check(splitOptionalMember(members, "object").size() == 2);
    check(splitOptionalMember(members, "nothing").empty());
    check(splitOptionalMember(members, "absent").empty());
    check(WorldTests::errorFrom([&] { splitOptionalMember(members, "list"); })
              .starts_with("member 'list': malformed JSON object"));
};

auto tTileMembers = test("JsonFields/tilesLoadWithoutAnyMember") = []
{
    for (auto json: {R"({})",
                     R"({"b":null,"g":null,"d":null})",
                     R"({"d":{}})",
                     R"({"b":[],"g":[],"d":{"m":null,"t":[]}})"})
    {
        auto tile = parseTile({0, 0}, json);
        check(tile.buildings.empty());
        check(tile.ground.empty());
        check(tile.roadMarkings.empty());
        check(tile.trees.empty());
    }
};
} // namespace JsonFieldsTests
