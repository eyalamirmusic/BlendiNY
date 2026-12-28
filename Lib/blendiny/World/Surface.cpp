#include "Surface.h"

#include <stdexcept>
#include <string>

namespace blendiny::World
{
Surface surfaceFromCode(int code)
{
    if (code < (int) Surface::Asphalt || code > (int) Surface::Curb)
        throw std::runtime_error("unknown surface code " + std::to_string(code));

    return (Surface) code;
}
} // namespace blendiny::World
