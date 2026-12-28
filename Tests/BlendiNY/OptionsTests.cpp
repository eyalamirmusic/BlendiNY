#include <Options.h>

#include <NanoTest/NanoTest.h>

#include <initializer_list>
#include <optional>
#include <string>

using namespace nano;

namespace OptionsTests
{
struct Parsed
{
    explicit Parsed(std::initializer_list<const char*> arguments)
    {
        auto texts = eacp::Vector<std::string> {"BlendiNY"};
        auto pointers = eacp::Vector<char*> {};

        for (auto* argument: arguments)
            texts.add(argument);

        for (auto& text: texts)
            pointers.add(text.data());

        exitCode = parseOptions(pointers.size(), pointers.data(), options);
    }

    Options options;
    std::optional<int> exitCode;
};

auto tOptionsDefaults = test("Options/haveTrafficByDefault") = []
{
    auto parsed = Parsed {};

    check(!parsed.exitCode);
    check(!parsed.options.noTraffic);
    check(parsed.options.trafficSeconds == 0.f);
};

auto tOptionsTraffic = test("Options/setTheTraffic") = []
{
    auto parsed = Parsed {"--no-traffic", "--traffic-seconds", "60"};

    check(!parsed.exitCode);
    check(parsed.options.noTraffic);
    check(parsed.options.trafficSeconds == 60.f);
};

auto tOptionsLens = test("Options/turnTheLensOff") = []
{
    check(!Parsed {}.options.noLens);
    check(Parsed {"--no-lens"}.options.noLens);
};

auto tOptionsPeople = test("Options/leaveThePeopleOut") = []
{
    check(!Parsed {}.options.noPeople);
    check(Parsed {"--no-people"}.options.noPeople);
    check(!Parsed {"--no-traffic"}.options.noPeople);
};

auto tOptionsBadTraffic = test("Options/refuseTrafficSecondsBelowZero") = []
{
    auto parsed = Parsed {"--traffic-seconds", "-1"};

    check(parsed.exitCode && *parsed.exitCode != 0);
};
} // namespace OptionsTests
