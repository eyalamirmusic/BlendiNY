#pragma once

#include <eacp/Core/Utils/Containers.h>

#include <array>
#include <cstdint>
#include <string_view>

namespace blendiny::Render
{
// Texels from the plate's middle, y down.
struct PlatePoint
{
    double x = 0.0;
    double y = 0.0;
};

// A square picture of something cast in iron. Blends in whole bytes, so that no system
// rounds differently.
class PlateCanvas
{
public:
    static constexpr auto opaque = 255;

    explicit PlateCanvas(int texelsPerSide);

    // Each adds to the shape that the next paint() fills.
    void addDisc(const PlatePoint& middle, double radius);
    void addRing(const PlatePoint& middle, double radius, double width);

    // `halfGap` is the angle left open on each side of the top, with round ends.
    void addOpenRing(const PlatePoint& middle,
                     double radius,
                     double width,
                     double halfGap);

    // With round ends.
    void addLine(const PlatePoint& from, const PlatePoint& to, double width);

    void addBox(const PlatePoint& topLeft, double width, double height);

    // Upright at `middle`, then turned clockwise about the plate's middle.
    void addLetter(char letter,
                   const PlatePoint& middle,
                   double typeSize,
                   double turn);

    void addWord(std::string_view word, const PlatePoint& middle, double typeSize);

    // Shapes added from now on end at a disc around the plate's middle.
    void clipToDisc(double radius);
    void stopClipping();

    // Fills the shape and starts an empty one.
    void paint(int rgb, int alpha = opaque);

    // The same, but adds to the colours below.
    void brighten(int rgb);

    const std::array<std::uint8_t, 3>& colourAt(int column, int row) const;

private:
    struct TexelBox
    {
        int left = 0;
        int top = 0;
        int right = 0;
        int bottom = 0;
    };

    TexelBox emptyBox() const { return {size, size, 0, 0}; }

    // `insideAt` gives how many texels a point lies inside the edge.
    void addWhere(const PlatePoint& lowest,
                  const PlatePoint& highest,
                  double reach,
                  const auto& insideAt);

    int size = 0;
    eacp::Vector<std::uint8_t> coverage;
    eacp::Vector<std::array<std::uint8_t, 3>> colours;
    TexelBox shape;

    // 0 for none.
    double clipRadius = 0.0;
};
} // namespace blendiny::Render
