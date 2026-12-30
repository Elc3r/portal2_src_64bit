#pragma once

#include "datamodel.h"

namespace peti
{
// A developer export starts in the elevator. Preview maps use the chamber
// entrance spawn and enable the restart triggers in the exit corridor.
bool ExportVMF( const Chamber &chamber, const Catalog &catalog, bool coop, bool dev, std::string &out );
bool CountVMF( const Chamber &chamber, const Catalog &catalog, bool coop,
               int64_t &entities, int64_t &brushes, int64_t &sides, int64_t &overlays );
}
