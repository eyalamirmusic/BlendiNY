#pragma once

#include <eacp/Core/Maths/Maths.h>
#include <eacp/GPU/GPU.h>

namespace blendiny::Render
{
// What the tone curve multiplies linear radiance by.
constexpr auto sceneExposure = 1.1f / 0.6f;

// A SceneTarget holds radiance squeezed by its brightness, so that the average of
// a pixel's samples keeps the edges of the sun smooth. Everything drawn into it
// stores its radiance this way.
eacp::GPU::Float3 storedInScene(const eacp::GPU::Float3& radiance);
eacp::Maths::Vec3 storedInScene(const eacp::Maths::Vec3& radiance);

eacp::GPU::Float3 radianceFromScene(const eacp::GPU::Float3& stored);
} // namespace blendiny::Render
