#include "ScreenDither.h"

namespace blendiny::Render
{
using namespace eacp::GPU;

Float ditherAt(const Float2& pixel)
{
    return fract(52.9829189f
                 * fract(pixel.x() * 0.06711056f + pixel.y() * 0.00583715f));
}
} // namespace blendiny::Render
