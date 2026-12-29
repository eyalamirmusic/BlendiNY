#pragma once

#include "Paragraph.h"

namespace blendiny::Credits
{
// The whole text of Blendi's LICENSE.
Paragraphs getBlendisLicence();

// The whole text of Blendi's NOTICES.md without its Markdown. Links to other files
// of Blendi's repository keep only their label.
Paragraphs getBlendisNotices();

// The authors and titles that ASSET_NOTICES.json names for the embedded files, each
// title once and together with its author's others.
Paragraphs getDataFileSources();

// The MIT notice of the noise that the shaders ported from Blendi's use.
Paragraphs getNoiseNotice();

// The BSD notice and the patent grant of libwebp, whose decoder the app contains.
Paragraphs getWebPNotice();
} // namespace blendiny::Credits
