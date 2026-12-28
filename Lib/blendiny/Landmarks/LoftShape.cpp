#include "LoftShape.h"

#include <utility>

namespace blendiny::Landmarks
{
namespace
{
struct LoftMesher
{
    using Vec3 = eacp::Maths::Vec3;

    void add()
    {
        findPlaces();
        findNormals();

        addSide(Side::outside);

        if (loft.isTwoSided)
            addSide(Side::inside);

        if (loft.hasCaps && loft.rowsAreRings && loft.numRows() > 0)
        {
            addCap(0, Side::inside);
            addCap(loft.numRows() - 1, Side::outside);
        }
    }

    enum class Side
    {
        outside,
        inside
    };

    // Neighbours in a row that are in one place share a position and a normal.
    void findPlaces()
    {
        for (auto row = 0; row < loft.numRows(); ++row)
        {
            auto first = indexOf(row, 0);
            auto last = indexOf(row, loft.pointsPerRow - 1);
            places.add(first);

            for (auto index = first + 1; index <= last; ++index)
            {
                auto before = places[index - 1];
                places.add(isSamePlace(index, before) ? before : index);
            }

            if (loft.rowsAreRings)
                for (auto index = last; index > first && isSamePlace(index, first);
                     --index)
                    places[index] = first;
        }
    }

    bool isSamePlace(int a, int b) const
    {
        constexpr auto closest = 0.0001f;
        return eacp::Maths::length(loft.points[a].at - loft.points[b].at) < closest;
    }

    // The cells around a point count alike, whatever their size.
    void findNormals()
    {
        using eacp::Maths::normalize;
        normals.resize(places.size());

        forEachCell(
            [&](int low, int nextLow, int nextHigh, int high)
            {
                auto rising = normalize(at(nextHigh) - at(low));
                auto falling = normalize(at(high) - at(nextLow));
                auto normal = normalize(cross(rising, falling));

                for (auto corner: {low, nextLow, nextHigh, high})
                    normals[places[corner]] += normal;
            });
    }

    // Its corners run counter-clockwise, seen from outside.
    template <typename Action>
    void forEachCell(const Action& action) const
    {
        for (auto row = 1; row < loft.numRows(); ++row)
            forEachEdge(row,
                        [&](int high, int nextHigh)
                        {
                            action(high - loft.pointsPerRow,
                                   nextHigh - loft.pointsPerRow,
                                   nextHigh,
                                   high);
                        });
    }

    template <typename Action>
    void forEachTriangle(const Action& action) const
    {
        auto addTriangle = [&](int a, int b, int c)
        {
            if (at(a) != at(b) && at(b) != at(c) && at(c) != at(a))
                action(a, b, c);
        };

        forEachCell(
            [&](int low, int nextLow, int nextHigh, int high)
            {
                addTriangle(low, nextLow, high);
                addTriangle(nextLow, nextHigh, high);
            });
    }

    template <typename Action>
    void forEachEdge(int row, const Action& action) const
    {
        for (auto column = 1; column < loft.pointsPerRow; ++column)
            action(indexOf(row, column - 1), indexOf(row, column));

        if (loft.rowsAreRings)
            action(indexOf(row, loft.pointsPerRow - 1), indexOf(row, 0));
    }

    void addSide(Side side)
    {
        auto firstVertex = (std::uint32_t) mesh.vertices.size();
        auto isOutside = side == Side::outside;

        for (auto index = 0; index < places.size(); ++index)
        {
            auto normal = normalAt(index);
            mesh.vertices.add({toWorld(at(index)),
                               isOutside ? normal : -normal,
                               loft.points[index].colour.value_or(colour)});
        }

        forEachTriangle(
            [&](int a, int b, int c)
            {
                if (!isOutside)
                    std::swap(b, c);

                for (auto corner: {a, b, c})
                    mesh.indices.add(firstVertex + (std::uint32_t) corner);
            });
    }

    void addCap(int row, Side side)
    {
        auto middle = Vec3 {};

        for (auto column = 0; column < loft.pointsPerRow; ++column)
            middle += at(indexOf(row, column)) / (float) loft.pointsPerRow;

        forEachEdge(row,
                    [&](int from, int to)
                    {
                        if (side == Side::inside)
                            std::swap(from, to);

                        if (at(from) != at(to))
                            mesh.addFace({toWorld(middle),
                                          toWorld(at(from)),
                                          toWorld(at(to))},
                                         colour);
                    });
    }

    int indexOf(int row, int column) const
    {
        return row * loft.pointsPerRow + column;
    }

    const Vec3& at(int index) const { return loft.points[places[index]].at; }

    // In world space. A point without any faces gets one that is never seen.
    Vec3 normalAt(int index) const
    {
        auto& sum = normals[places[index]];
        auto length = eacp::Maths::length(sum);

        if (length <= 0.f)
            return {0.f, 1.f, 0.f};

        auto [x, z] = Frame {{}, frame.turn}.toWorld({sum.x, sum.z});
        return Vec3 {x, sum.y, z} / length;
    }

    Vec3 toWorld(const Vec3& local) const
    {
        auto [x, z] = frame.toWorld({local.x, local.z});
        return {x, base + local.y, z};
    }

    Shapes::RoofDetailMesh& mesh;
    const Loft& loft;
    Frame frame;
    float base = 0.f;
    Shapes::SrgbColour colour;

    // For each point, the first one of its row that stands for it.
    eacp::Vector<int> places {};

    // Of those points, in local space and of any length.
    eacp::Vector<Vec3> normals {};
};
} // namespace

void addLoft(Shapes::RoofDetailMesh& mesh,
             const Loft& loft,
             const Frame& frame,
             float base,
             Shapes::SrgbColour colour)
{
    LoftMesher {mesh, loft, frame, base, colour}.add();
}
} // namespace blendiny::Landmarks
