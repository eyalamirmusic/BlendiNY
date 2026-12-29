#pragma once

#include "Cornice.h"
#include "Facade.h"
#include "Glass.h"
#include "GroundStorey.h"
#include "LightUniforms.h"
#include "ShadowUniforms.h"
#include "Trim.h"
#include "WallMaterial.h"
#include "WallMesh.h"
#include "WindowStrips.h"

namespace blendiny::Render
{
// `plain` is the building without bricks, joints and stains. It and the rest are
// debug views.
enum class WallColours : std::uint8_t
{
    building,
    plain,
    type,
    frontage,
    windows,
    trim
};

enum class WindowPart : std::uint8_t
{
    wall,
    recess,
    frame,
    glass
};

enum class TrimPart : std::uint8_t
{
    trim,
    backing,
    metal,
    window
};

// The colours of the debug views, in sRGB.
Color wallTypeColour(int type);
Color wallFrontageColour(int frontage);
Color windowPartColour(WindowPart part);

// Of trim with a brightness of 1.
Color trimPartColour(TrimPart part);

// Render::WallRecord as the shader sees it.
struct WallFields
{
    eacp::GPU::UInt floors() const;
    eacp::GPU::UInt frontage() const;

    eacp::GPU::UInt building;
    eacp::GPU::Float width;
    eacp::GPU::Float floorY;
    eacp::GPU::Float rise;
    eacp::GPU::Float firstStorey;
    eacp::GPU::UInt floorsAndFrontage;
    eacp::GPU::UInt startColumnAndFloor;
    eacp::GPU::UInt elevation;

    EACP_SHADER_STRUCT(WallFields,
                       building,
                       width,
                       floorY,
                       rise,
                       firstStorey,
                       floorsAndFrontage,
                       startColumnAndFloor,
                       elevation)
};

// Render::BuildingRecord as the shader sees it.
struct BuildingFields
{
    eacp::GPU::UInt type() const;
    eacp::GPU::UInt tint() const;
    eacp::GPU::UInt finish() const;

    // A StripStyle.
    eacp::GPU::UInt strips() const;

    eacp::GPU::UInt seed;
    eacp::GPU::UInt typeTintAndFinish;
    eacp::GPU::UInt exposure;
    eacp::GPU::UInt colour;

    EACP_SHADER_STRUCT(BuildingFields, seed, typeTintAndFinish, exposure, colour)
};

// Writes linear radiance, for a SceneTarget.
struct WallShader final : EACPModels::Blocks::ComposedProgram
{
    explicit WallShader(WallColours coloursToUse);

    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;
    void define() override;

    eacp::GPU::Uniform<eacp::GPU::Float4x4> viewProjection;

    // World metres and 1, or the direction towards the eye and 0.
    eacp::GPU::Uniform<eacp::GPU::Float4> eye;

    LightUniforms light;
    ShadowUniforms shadow;
    WallMaterial material;

    // Read by the vertex stage only.
    eacp::GPU::Uniform<eacp::GPU::StructInputBuffer<WallFields>> walls;
    eacp::GPU::Uniform<eacp::GPU::StructInputBuffer<BuildingFields>> buildings;

private:
    // Linear, of the fragment stage.
    struct Surface
    {
        eacp::GPU::Float3 albedo;

        // Radiance that does not depend on the light on the wall.
        eacp::GPU::Float3 glow;
    };

    // The eye and the sun as the pixel sees them.
    struct Sight
    {
        // Unit length.
        eacp::GPU::Float3 normal;
        eacp::GPU::Float3 towardsEye;

        eacp::GPU::Float heightAboveSea;

        SunOnWall sun;
        CoursedPlace onCourses;
    };

    // Linear albedo.
    struct Paints
    {
        eacp::GPU::Float3 masonry;
        eacp::GPU::Float3 trim;
        eacp::GPU::Float3 sash;
        eacp::GPU::Float3 foundation;
    };

    struct Facade
    {
        FacadeLayout layout;

        // Of the storeys above the ground storey.
        FacadeOpening opening;

        FacadePlace place;
        GroundShares ground;
        WindowCoverage windows;
        TrimCoverage trim;
        CorniceCoverage cornice;
        WindowStrip strip;
        StripCoverage stripParts;
    };

    // Hands a record to the fragment stage. What follows from it is cheaper to work
    // out in each pixel than to pass on from each vertex.
    WallFields flatVarying(const WallFields& wall);
    BuildingFields flatVarying(const BuildingFields& building);

    // The point is in metres along the wall and above its first storey's foot.
    Surface surfaceOf(const WallFields& wall,
                      const BuildingFields& building,
                      const eacp::GPU::Float2& pointOnWall,
                      const Sight& sight);
    Facade facadeOf(const WallFields& wall,
                    const BuildingFields& building,
                    const eacp::GPU::Float2& pointOnWall,
                    const Sight& sight);
    Surface buildingSurface(const WallFields& wall,
                            const BuildingFields& building,
                            const Facade& facade,
                            const Sight& sight);
    eacp::GPU::Float3 windowColours(const Facade& facade);
    eacp::GPU::Float3 trimColours(const Facade& facade);
    eacp::GPU::Float3 typeColour(const BuildingFields& building);
    eacp::GPU::Float3 frontageColour(const WallFields& wall);

    // Linear albedo.
    Paints paintsOf(const WallFields& wall,
                    const BuildingFields& building,
                    const FacadePlace& place,
                    const CoursedPlace& onCourses);
    WallBackings cleanBackings(const BuildingFields& building);
    eacp::GPU::Float3 masonryColour(const WallFields& wall,
                                    const BuildingFields& building,
                                    const WallBackings& backings);

    eacp::GPU::Float3 constantColour(const Color& srgb);
    eacp::GPU::Float3 constantAlbedo(const Vec3& linear);

    bool showsMaterial() const { return colours == WallColours::building; }

    WallColours colours;
};
} // namespace blendiny::Render
