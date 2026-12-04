#pragma once

/**
 * @file
 * @brief Register SVG import/export on PlotFormatRegistry for a live MEcs.
 */

namespace rigkit {

class MEcs;

namespace svg {

/** @brief Register .svg codecs on plot::formatRegistry(@p ecs). */
void registerPlotFormats(MEcs& ecs);

} // namespace svg
} // namespace rigkit
