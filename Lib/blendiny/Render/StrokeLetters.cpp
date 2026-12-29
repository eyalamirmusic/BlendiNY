#include "StrokeLetters.h"

namespace blendiny::Render
{
eacp::Vector<LetterStroke> strokesOf(char letter)
{
    switch (letter)
    {
        case 'A':
            return {{{0.f, 1.f}, {0.5f, 0.f}, {1.f, 1.f}},
                    {{0.17f, 0.66f}, {0.83f, 0.66f}}};
        case 'B':
            return {{{0.f, 0.5f},
                     {0.f, 0.f},
                     {0.7f, 0.f},
                     {1.f, 0.12f},
                     {1.f, 0.38f},
                     {0.7f, 0.5f},
                     {0.f, 0.5f},
                     {0.f, 1.f},
                     {0.7f, 1.f},
                     {1.f, 0.88f},
                     {1.f, 0.62f},
                     {0.7f, 0.5f}}};
        case 'C':
            return {{{1.f, 0.22f},
                     {0.7f, 0.f},
                     {0.3f, 0.f},
                     {0.f, 0.25f},
                     {0.f, 0.75f},
                     {0.3f, 1.f},
                     {0.7f, 1.f},
                     {1.f, 0.78f}}};
        case 'E':
            return {{{1.f, 0.f}, {0.f, 0.f}, {0.f, 1.f}, {1.f, 1.f}},
                    {{0.f, 0.48f}, {0.92f, 0.48f}}};
        case 'D':
            return {{{0.f, 0.f},
                     {0.6f, 0.f},
                     {1.f, 0.25f},
                     {1.f, 0.75f},
                     {0.6f, 1.f},
                     {0.f, 1.f},
                     {0.f, 0.f}}};
        case 'I':
            return {{{0.5f, 0.f}, {0.5f, 1.f}}};
        case 'L':
            return {{{0.f, 0.f}, {0.f, 1.f}, {1.f, 1.f}}};
        case 'M':
            return {{{0.f, 1.f}, {0.f, 0.f}, {0.5f, 1.f}, {1.f, 0.f}, {1.f, 1.f}}};
        case 'N':
            return {{{0.f, 1.f}, {0.f, 0.f}, {1.f, 1.f}, {1.f, 0.f}}};
        case 'O':
            return {{{0.3f, 0.f},
                     {0.7f, 0.f},
                     {1.f, 0.15f},
                     {1.f, 0.85f},
                     {0.7f, 1.f},
                     {0.3f, 1.f},
                     {0.f, 0.85f},
                     {0.f, 0.15f},
                     {0.3f, 0.f}}};
        case 'R':
            return {{{0.f, 1.f},
                     {0.f, 0.f},
                     {0.7f, 0.f},
                     {0.95f, 0.14f},
                     {0.95f, 0.4f},
                     {0.7f, 0.54f},
                     {0.f, 0.54f}},
                    {{0.55f, 0.54f}, {1.f, 1.f}}};
        case 'S':
            return {{{1.f, 0.2f},
                     {0.7f, 0.f},
                     {0.3f, 0.f},
                     {0.f, 0.15f},
                     {0.f, 0.35f},
                     {0.3f, 0.5f},
                     {0.7f, 0.5f},
                     {1.f, 0.65f},
                     {1.f, 0.85f},
                     {0.7f, 1.f},
                     {0.3f, 1.f},
                     {0.f, 0.8f}}};
        case 'T':
            return {{{0.f, 0.f}, {1.f, 0.f}}, {{0.5f, 0.f}, {0.5f, 1.f}}};
        case 'U':
            return {{{0.f, 0.f},
                     {0.f, 0.85f},
                     {0.3f, 1.f},
                     {0.7f, 1.f},
                     {1.f, 0.85f},
                     {1.f, 0.f}}};
        case 'W':
            return {
                {{0.f, 0.f}, {0.25f, 1.f}, {0.5f, 0.f}, {0.75f, 1.f}, {1.f, 0.f}}};
        case 'Y':
            return {{{0.f, 0.f}, {0.5f, 0.5f}, {1.f, 0.f}},
                    {{0.5f, 0.5f}, {0.5f, 1.f}}};
        case 'o':
            return {{{0.3f, 0.3f},
                     {0.7f, 0.3f},
                     {1.f, 0.48f},
                     {1.f, 0.82f},
                     {0.7f, 1.f},
                     {0.3f, 1.f},
                     {0.f, 0.82f},
                     {0.f, 0.48f},
                     {0.3f, 0.3f}}};
        case '.':
            return {{{0.5f, 1.f}, {0.5f, 1.f}}};
        default:
            return {};
    }
}
} // namespace blendiny::Render
