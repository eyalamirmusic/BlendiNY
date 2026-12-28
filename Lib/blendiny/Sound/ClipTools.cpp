#include "ClipTools.h"

namespace blendiny::Sound
{
Clip makeSilence(double seconds)
{
    auto clip = Clip {};
    clip.samples.resize((int) std::lround(clip.sampleRate * seconds));
    return clip;
}

double edgeFade(int index, int numSamples, double fadeIn, double fadeOut)
{
    return std::min({1.0, index / fadeIn, (numSamples - 1 - index) / fadeOut});
}

void addBubble(Clip& clip, const Bubble& bubble)
{
    auto available = clip.samples.size() - bubble.start;
    auto numSamples = std::min(bubble.numSamples, available);
    auto phaseStep = tau * bubble.hz / clip.sampleRate;
    auto phase = 0.0;
    auto level = bubble.level;

    for (auto i = 0; i < numSamples && level > bubble.silentBelow; ++i)
    {
        phase += phaseStep * (1 + bubble.pitchRise * i);

        auto& sample = clip.samples[bubble.start + i];
        sample =
            (float) (sample
                     + level * std::sin(phase) * std::min(1.0, bubble.fadeIn * i));

        level *= bubble.decay;
    }
}
} // namespace blendiny::Sound
