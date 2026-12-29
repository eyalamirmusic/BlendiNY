#pragma once

#include <EACPModelsBlocks/Program/ComposedProgram.h>

#include <eacp/GPU/GPU.h>

#include <optional>

namespace blendiny::Render
{
struct BuildingFields;

// Texels along each side.
constexpr auto clinkerScanSize = 1024;
constexpr auto commonBrickScanSize = 640;
constexpr auto ashlarScanSize = 768;

// The scans of masonry with every smaller level. The luminance is the tone, around
// 0.5, the other two numbers in the colour are the tilt of the surface, and alpha is
// 1 on bricks and 0 on mortar.
struct WallScanLevels
{
    // Slow, but safe to call from any thread. Throws std::runtime_error when a
    // scan cannot be decoded.
    static WallScanLevels embedded();

    eacp::GPU::MipChain clinker;
    eacp::GPU::MipChain commonBrick;
    eacp::GPU::MipChain ashlar;
};

// Main thread only.
struct WallScanTextures
{
    explicit WallScanTextures(const WallScanLevels& levels);

    bool isValid() const;

    eacp::GPU::Texture clinker;
    eacp::GPU::Texture commonBrick;
    eacp::GPU::Texture ashlar;

    // Repeats, for views along a wall.
    eacp::GPU::Sampler sampler;
};

// A place on the courses that go on from wall to wall, in metres: along the wall
// from the world's origin, and above the sea. The steps lead to the next pixel; take
// them outside any branch.
struct CoursedPlace
{
    eacp::GPU::Float2 metres;
    eacp::GPU::Float2 stepRight;
    eacp::GPU::Float2 stepDown;
};

// Scanned masonry as a member of any ComposedProgram: load it before compile(), visit
// it from reflectMembers() and bind it with ShaderProgram::bindTextures(). Its address
// must not change. Main thread only.
class WallScans
{
public:
    void load();
    void visit(eacp::GPU::ShaderVisitor& visitor);

    // The textures must outlive every later draw. Ignored when not valid.
    void show(const WallScanTextures& textures);

    // Linear albedo, for the fragment stage. Returns `generated` until show(), from
    // afar and on walls without a scan. `pigment` is the wall without its bricks and
    // joints.
    eacp::GPU::Float3 laidOver(EACPModels::Blocks::ComposedProgram& program,
                               const eacp::GPU::Float3& generated,
                               const eacp::GPU::Float3& pigment,
                               const BuildingFields& building,
                               const CoursedPlace& place) const;

private:
    eacp::GPU::Uniform<eacp::GPU::Float> isShown;
    eacp::GPU::Uniform<eacp::GPU::SamplerBinding> scanSampler;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> clinker;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> commonBrick;
    eacp::GPU::Uniform<eacp::GPU::Texture2D> ashlar;
    std::optional<eacp::GPU::Texture> blank;
};
} // namespace blendiny::Render
