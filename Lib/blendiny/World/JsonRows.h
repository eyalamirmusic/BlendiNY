#pragma once

#include "JsonFields.h"

#include <stdexcept>

namespace blendiny::World
{
// Reads each row of `array`, or none when it is null. An error names the row, as
// in "building 3: ...".
template <typename Element>
eacp::Vector<Element> readRows(const Miro::JSON& array,
                               const std::string& rowName,
                               Element (*readRow)(const Miro::JSON&))
{
    auto elements = eacp::Vector<Element> {};

    if (array.isNull())
        return elements;

    auto& rows = array.asArray();
    elements.reserve(rows.size());

    try
    {
        for (auto& row: rows)
            elements.add(readRow(row));
    }
    catch (const std::runtime_error& error)
    {
        throw std::runtime_error(rowName + " " + std::to_string(elements.size())
                                 + ": " + error.what());
    }

    return elements;
}
} // namespace blendiny::World
