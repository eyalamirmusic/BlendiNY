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

bool looksAlong(const blendiny::View::FlyingCamera& camera,
                float yaw,
                float pitch,
                float fovDegrees)
{
    using eacp::Maths::nearlyEqual;

    return nearlyEqual(camera.getYaw(), yaw) && nearlyEqual(camera.getPitch(), pitch)
           && nearlyEqual(camera.getVerticalFov(), eacp::Maths::radians(fovDegrees));
}

auto tOptionsStart = test("Options/startOnGreeneStreetLikeTheOriginal") = []
{
    auto isAtTheStart = [](const Options& options)
    {
        auto camera = options.camera();
        auto& eye = camera.getPosition();

        return options.startsOnFoot() && eye.x == -0.15f && eye.z == -73.2f
               && looksAlong(camera, 0.172f, 0.242f, 68.f);
    };

    check(isAtTheStart(Parsed {}.options));
    check(isAtTheStart(Parsed {"--snapshot", "start.png"}.options));
};

auto tOptionsCamera = test("Options/overrideTheStartView") = []
{
    using eacp::Maths::radians;

    auto turned = Parsed {"--yaw", "10", "--pitch", "-5", "--fov", "40"};
    check(!turned.exitCode);
    check(turned.options.camera().getPosition().z == -73.2f);
    check(looksAlong(turned.options.camera(), radians(10.f), radians(-5.f), 40.f));

    auto level = Parsed {"--yaw", "0", "--pitch", "0"};
    check(looksAlong(level.options.camera(), 0.f, 0.f, 68.f));

    auto elsewhere = Parsed {"--on-foot", "--x", "720", "--z", "-1405.7"};
    check(looksAlong(elsewhere.options.camera(), 0.f, 0.f, 65.f));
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
