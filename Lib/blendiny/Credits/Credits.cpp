#include "Credits.h"

#include "Notices.h"

namespace blendiny::Credits
{
namespace
{
constexpr auto aboutTheApp =
    "BlendiNY is an unofficial native port of Manhattan, a browser game by Blendi. "
    "It is made with eacp, EACPModels and MakeASound.";

constexpr auto aboutTheSources =
    "The city is built from public records and from the work of the people below. "
    "Blendi selected, simplified and combined their data. None of them has reviewed "
    "or endorsed this app.";

struct Source
{
    const char* name;
    const char* credit;
};

constexpr Source sources[] = {
    {"Manhattan, by Blendi",
     "Copyright (c) 2026 Blendi, under the MIT License. The city's data and much of "
     "the code are Blendi's or are ported from it. "
     "https://patch.gg/games/blendi/manhattan"},

    {"OpenStreetMap",
     "\xC2\xA9 OpenStreetMap contributors, under the Open Database License (ODbL) "
     "1.0. https://www.openstreetmap.org/copyright"},

    {"City of New York",
     "Building footprints, the 3-D Building Model, streets, parks, land cover and "
     "other records of the NYC Office of Technology and Innovation, and records of "
     "the Departments of City Planning (among them PLUTO and the borough "
     "boundaries), Environmental Protection, Parks and Recreation, Sanitation and "
     "Transportation, from NYC Open Data. https://opendata.cityofnewyork.us"},

    {"NYC Orthos 2022 and 2024",
     "\xC2\xA9 City of New York, NYC Office of Technology and Innovation, under CC "
     "BY 4.0. Blendi averaged the roof colours of each building and corrected them "
     "for shadow, and read the layout of parks from the images. "
     "https://creativecommons.org/licenses/by/4.0/"},

    {"NYC Landmarks Preservation Commission",
     "Building styles, historic districts, and the Individual Landmark and Historic "
     "District Building Database."},

    {"New York City Health Department",
     "The water tanks on the roofs, from the inspections that building owners "
     "report."},

    {"NYC Department of Transportation",
     "This application may contain and/or utilize information which was originally "
     "compiled by the New York City Department of Transportation (NYC DOT) for "
     "governmental purposes; the information may subsequently have been modified by "
     "entity/entities other than NYC DOT. NYC DOT and the City of New York make no "
     "representation as to the accuracy or usefulness of the information provided by "
     "this application or the information's suitability for any purpose and disclaim "
     "any liability for omissions or errors that may be contained therein. The "
     "public is advised to observe posted signage for compliance with applicable "
     "laws and regulations."},

    {"State of New York",
     "NYC 1 m bare-earth terrain, 2017, from the NYS Office of Information "
     "Technology Services, Geospatial Services."},

    {"Metropolitan Transportation Authority (MTA)",
     "Bus routes, bus stops, and subway entrances and exits, from Open NY. "
     "https://data.ny.gov"},

    {"State of New Jersey",
     "Municipal boundaries, coast clipped, from the New Jersey Office of Information "
     "Technology, Office of GIS, with the NJDEP shoreline. Blendi clipped and "
     "simplified them. https://njgin.nj.gov"},

    {"USA Structures",
     "Oak Ridge National Laboratory and FEMA Geospatial Response Office, under CC BY "
     "4.0. Blendi selected outlines near the water and estimated their heights and "
     "finishes. https://creativecommons.org/licenses/by/4.0/"},

    {"Wikipedia",
     "Heights checked against the list of tallest buildings in Jersey City, by "
     "Wikipedia contributors."},

    {"The 100STYLE Dataset",
     "How people walk, by Ian Mason, under CC BY 4.0. Blendi aligned and averaged "
     "recorded strides and fitted curves to them, and this app blends them with a "
     "computed walk. https://www.ianxmason.com/100style/ "
     "https://creativecommons.org/licenses/by/4.0/"},

    {"Kloofendal 48d Partly Cloudy (Pure Sky)",
     "The clouds, from a photograph by Greg Zaal with sky edits by Jarod Guest, from "
     "Poly Haven under CC0 1.0. "
     "https://polyhaven.com/a/kloofendal_48d_partly_cloudy_puresky"},

    {"Cobblestone Square",
     "Scans of cobbles by Rob Tuytel, from Poly Haven under CC0 1.0. "
     "https://polyhaven.com/a/cobblestone_square"},

    {"Gravel Concrete",
     "A scan of concrete by Dario Barresi and Charlotte Baglioni, from Poly Haven "
     "under CC0 1.0. https://polyhaven.com/a/gravel_concrete"},

    {"Asphalt 04",
     "Scans of asphalt by Jenelle van Heerden and Sergej Majboroda, from Poly Haven "
     "under CC0 1.0. https://polyhaven.com/a/asphalt_04"},

    {"Grass Ground",
     "Scans of grass by Charlotte Baglioni, from Poly Haven under CC0 1.0. "
     "https://polyhaven.com/a/grass_ground"},

    {"Brick Wall 006",
     "The relief of a brick wall, from scans by Jan Burghardt, from Poly Haven under "
     "CC0 1.0. https://polyhaven.com/a/brick_wall_006"},

    {"Red Brick, Sandstone Blocks 08 and Concrete Floor 02",
     "The relief of brick, stone and concrete walls, from scans by Rob Tuytel, from "
     "Poly Haven under CC0 1.0. https://polyhaven.com/a/red_brick "
     "https://polyhaven.com/a/sandstone_blocks_08 "
     "https://polyhaven.com/a/concrete_floor_02"},

    {"Hash without Sine",
     "Noise in the shaders, by David Hoskins, under the MIT License. "
     "https://www.shadertoy.com/view/4djSRW"},

    {"libwebp",
     "Reads the WebP pictures, by Google, under the BSD 3-Clause License. "
     "https://chromium.googlesource.com/webm/libwebp"},
};
} // namespace

Paragraphs getCredits()
{
    auto credits = Paragraphs {};
    credits.add({ParagraphKind::Title, "Credits"});
    credits.add({ParagraphKind::Body, aboutTheApp});

    credits.add({ParagraphKind::Heading, "Sources"});
    credits.add({ParagraphKind::Body, aboutTheSources});

    for (auto& source: sources)
    {
        credits.add({ParagraphKind::SourceName, source.name});
        credits.add({ParagraphKind::Body, source.credit});
    }

    credits.add({ParagraphKind::Heading, "Blendi's licence"});
    credits.addFrom(getBlendisLicence());

    credits.addFrom(getBlendisNotices());

    credits.add({ParagraphKind::Heading, "Hash without Sine"});
    credits.addFrom(getNoiseNotice());

    credits.add({ParagraphKind::Heading, "libwebp"});
    credits.addFrom(getWebPNotice());

    credits.add({ParagraphKind::Heading, "Sources of each embedded data file"});
    credits.addFrom(getDataFileSources());

    return credits;
}
} // namespace blendiny::Credits
