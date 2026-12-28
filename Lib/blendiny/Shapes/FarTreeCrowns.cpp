#include "FarTreeCrowns.h"

namespace blendiny::Shapes
{
using World::CrownForm;

namespace
{
using FarCrownPoints = std::array<FarCrownPoint, numFarCrownPoints>;

constexpr auto openFanCrown = FarCrownPoints {{{{-1.26f, 7.77f, 1.42f}, 0.93f},
                                               {{3.14f, 6.62f, 1.07f}, 0.88f},
                                               {{-0.98f, 6.23f, 3.46f}, 0.97f},
                                               {{-2.95f, 6.26f, 2.05f}, 1.f},
                                               {{-1.67f, 6.28f, -3.f}, 0.84f},
                                               {{0.9f, 7.44f, -1.47f}, 0.99f},
                                               {{3.04f, 4.72f, 1.45f}, 0.5f},
                                               {{-0.44f, 2.2f, 0.77f}, 0.34f},
                                               {{-1.92f, 4.05f, -2.4f}, 0.3f},
                                               {{-0.11f, 5.14f, -3.59f}, 0.86f},
                                               {{3.57f, 5.52f, -0.43f}, 0.69f},
                                               {{0.56f, 2.07f, -0.53f}, 0.27f}}};

constexpr auto ordinaryCrown = FarCrownPoints {{{{0.07f, 8.05f, 0.71f}, 0.82f},
                                                {{2.81f, 5.97f, 0.34f}, 0.87f},
                                                {{1.53f, 5.15f, 2.64f}, 0.85f},
                                                {{-2.15f, 5.65f, 2.13f}, 0.8f},
                                                {{-2.89f, 6.21f, -0.16f}, 0.88f},
                                                {{0.25f, 7.f, -2.97f}, 0.87f},
                                                {{2.6f, 3.24f, 1.23f}, 0.42f},
                                                {{-0.16f, 2.45f, 1.5f}, 0.35f},
                                                {{-2.89f, 3.93f, 0.84f}, 0.35f},
                                                {{-1.04f, 4.18f, -2.53f}, 0.35f},
                                                {{1.8f, 4.32f, -1.83f}, 0.47f},
                                                {{-0.08f, 2.18f, -1.26f}, 0.36f}}};

constexpr auto uprightCrown = FarCrownPoints {{{{0.42f, 8.16f, 0.1f}, 0.84f},
                                               {{2.18f, 5.94f, 0.67f}, 0.78f},
                                               {{0.81f, 6.f, 2.31f}, 0.87f},
                                               {{-1.48f, 6.75f, 1.39f}, 0.76f},
                                               {{-1.78f, 6.8f, -1.51f}, 1.f},
                                               {{0.37f, 6.62f, -2.37f}, 0.77f},
                                               {{1.63f, 5.01f, 1.95f}, 0.64f},
                                               {{-0.72f, 4.22f, 2.16f}, 0.46f},
                                               {{-1.92f, 3.46f, 0.56f}, 0.6f},
                                               {{-0.8f, 2.64f, -1.57f}, 0.5f},
                                               {{1.86f, 3.21f, -0.76f}, 0.62f},
                                               {{0.48f, 2.46f, 1.07f}, 0.27f}}};

constexpr auto broadCrown = FarCrownPoints {{{{-0.65f, 7.92f, -0.38f}, 0.98f},
                                             {{2.82f, 7.17f, -0.34f}, 0.95f},
                                             {{0.56f, 7.63f, 1.99f}, 0.96f},
                                             {{-2.9f, 6.31f, 1.87f}, 0.93f},
                                             {{-2.68f, 6.22f, -0.51f}, 0.85f},
                                             {{-0.76f, 5.75f, -3.4f}, 0.75f},
                                             {{2.84f, 3.82f, 2.02f}, 0.83f},
                                             {{-1.33f, 5.14f, 3.12f}, 0.51f},
                                             {{-3.2f, 4.62f, 1.15f}, 0.57f},
                                             {{-0.3f, 3.f, -3.43f}, 0.38f},
                                             {{1.68f, 4.28f, -2.66f}, 0.53f},
                                             {{-0.67f, 2.28f, 0.99f}, 0.27f}}};
} // namespace

const std::array<FarCrownPoint, numFarCrownPoints>& farCrownPointsOf(CrownForm form)
{
    switch (form)
    {
        case CrownForm::OpenFan:
            return openFanCrown;
        case CrownForm::Upright:
            return uprightCrown;
        case CrownForm::Broad:
            return broadCrown;
        case CrownForm::Ordinary:
            break;
    }

    return ordinaryCrown;
}
} // namespace blendiny::Shapes
