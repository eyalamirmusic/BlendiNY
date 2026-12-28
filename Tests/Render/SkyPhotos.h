#pragma once

#include <blendiny/World/SkyPhoto.h>

#include <array>

namespace RenderTests
{
using blendiny::World::SkyPhoto;
using PhotoTexel = std::array<std::uint8_t, SkyPhoto::bytesPerTexel>;

constexpr auto clearTexel = PhotoTexel {16, 31, 59, 255};
constexpr auto cloudTexel = PhotoTexel {120, 120, 120, 255};

// One row, with the sun as far round as in the embedded photo.
inline SkyPhoto skyPhotoOf(const PhotoTexel& firstHalf, const PhotoTexel& secondHalf)
{
    constexpr auto width = 64;

    auto photo = SkyPhoto {.width = width, .height = 1, .sunColumn = 38};

    for (auto column = 0; column < width; ++column)
        for (auto byte: column < width / 2 ? firstHalf : secondHalf)
            photo.texels.add(byte);

    return photo;
}

inline SkyPhoto cloudlessPhoto()
{
    return skyPhotoOf(clearTexel, clearTexel);
}
} // namespace RenderTests
