#pragma once

class CMapFile;
class GameData;
struct entity_t;

// Return the stock instance basename, or nullptr for other Hammer content.
const char *PreparePetiInstance( CMapFile &instance, const char *path, GameData &gameData );
void FixPetiCube( entity_t &entity, const char *filename );
