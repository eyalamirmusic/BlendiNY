#include "Common.h"

#include <blendiny/Render/Light.h>

using namespace nano;

namespace LightTests
{
using blendiny::Render::Light;
using blendiny::Render::lightAt;
using eacp::Maths::nearlyEqual;
using eacp::Maths::Vec3;

namespace
{
constexpr auto allowed = 0.0002f;
constexpr auto allowedDensity = 0.000001f;

constexpr auto midtown = Vec3 {0.f, 0.f, 0.f};
constexpr auto midPark = Vec3 {-1034.4f, 0.f, -7208.6f};
constexpr auto harbour = Vec3 {0.f, 0.f, 4000.f};

bool hasDensity(const Vec3& eye, float height, float expected)
{
    return nearlyEqual(lightAt(eye, height).fogDensity, expected, allowedDensity);
}
} // namespace

auto tSunAndSky = test("Light/streetLevelHasTheAfternoonSunAndSky") = []
{
    const auto light = lightAt(midtown, 0.f);

    check(nearlyEqual(light.towardsSun, {-0.26310f, 0.78596f, 0.55950f}, allowed));
    check(nearlyEqual(light.sunColour, {1.f, 0.864f, 0.716f}, allowed));
    check(nearlyEqual(light.sunIntensity, 4.39f, allowed));
    check(nearlyEqual(light.skyColour, {0.5351f, 0.7107f, 0.9882f}, allowed));
    check(nearlyEqual(light.groundColour, {0.7655f, 0.5881f, 0.4269f}, allowed));
    check(nearlyEqual(light.hemisphereIntensity, 1.184f, allowed));
    check(nearlyEqual(light.horizon, {0.2560f, 0.2958f, 0.3373f}, allowed));
    check(nearlyEqual(light.zenith, {0.0360f, 0.0887f, 0.2132f}, allowed));
    check(nearlyEqual(light.fogColour, {0.1688f, 0.2055f, 0.2518f}, allowed));
};

auto tAloft = test("Light/skyAndFogDimWithHeight") = []
{
    const auto street = lightAt(midtown, 28.f);
    const auto halfway = lightAt(midtown, 136.5f);
    const auto aloft = lightAt(midtown, 245.f);

    check(street.fogColour == lightAt(midtown, 0.f).fogColour);

    check(nearlyEqual(halfway.fogColour, street.fogColour * 0.9325f, allowed));
    check(nearlyEqual(halfway.horizon, street.horizon * 0.9685f, allowed));
    check(nearlyEqual(halfway.hemisphereIntensity, 1.184f * 0.9155f, allowed));

    check(nearlyEqual(aloft.fogColour, street.fogColour * 0.865f, allowed));
    check(nearlyEqual(aloft.horizon, street.horizon * 0.937f, allowed));
    check(nearlyEqual(aloft.hemisphereIntensity, 1.184f * 0.831f, allowed));

    check(aloft.zenith == street.zenith);
    check(aloft.sunIntensity == street.sunIntensity);
    check(aloft.fogColour == lightAt(midtown, 600.f).fogColour);
};

auto tDensity = test("Light/fogThinsWithHeight") = []
{
    check(hasDensity(midtown, -5.f, 0.0005405f));
    check(hasDensity(midtown, 1.65f, 0.000540f));
    check(hasDensity(midtown, 50.f, 0.000411f));
    check(hasDensity(midtown, 100.f, 0.000314f));
    check(hasDensity(midtown, 250.f, 0.000197f));
    check(hasDensity(midtown, 600.f, 0.000179f));
};

auto tPark = test("Light/fogIsThinnerInCentralPark") = []
{
    check(hasDensity(midPark, 0.f, 0.000163f * 0.94f));

    const auto halfwayOut = midPark + Vec3 {0.998f, 0.f, -0.063f} * 370.f;
    const auto pastTheEdge = midPark + Vec3 {0.998f, 0.f, -0.063f} * 490.f;
    const auto pastTheEnd = midPark + Vec3 {0.063f, 0.f, 0.998f} * 2130.f;

    check(hasDensity(halfwayOut, 0.f, 0.000369f * 0.94f));
    check(hasDensity(pastTheEdge, 0.f, 0.000575f * 0.94f));
    check(hasDensity(pastTheEnd, 0.f, 0.000575f * 0.94f));
};

auto tHarbour = test("Light/fogIsThinnerOverTheHarbour") = []
{
    check(hasDensity(harbour, 0.f, 0.000068f * 0.94f));
    check(hasDensity(harbour, 400.f, 0.000160f * 0.794f));

    const auto halfwayOut = Vec3 {0.f, 0.f, 2830.f};
    check(hasDensity(halfwayOut, 0.f, 0.0003215f * 0.94f));
};

auto tFadeStart = test("Light/theHorizonFadeStartsFartherInClearAir") = []
{
    const auto startsAt = [](const Vec3& eye, float height, float expected)
    {
        constexpr auto allowedMetres = 2.f;
        const auto start = lightAt(eye, height).horizonFadeStart;
        return nearlyEqual(start, expected, allowedMetres);
    };

    check(startsAt(midtown, 0.f, 3180.f));
    check(startsAt(harbour, 0.f, 4500.f));
    check(startsAt(harbour, 400.f, 4320.f));
};
} // namespace LightTests
