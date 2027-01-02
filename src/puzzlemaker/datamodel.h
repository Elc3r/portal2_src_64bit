#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

class KeyValues;

namespace peti
{
struct Cell
{
	int32_t x, y, z;
	Cell( int32_t x = 0, int32_t y = 0, int32_t z = 0 ) : x(x), y(y), z(z) {}
	bool operator==( Cell b ) const { return x == b.x && y == b.y && z == b.z; }
	Cell operator+( Cell b ) const { return Cell( x+b.x, y+b.y, z+b.z ); }
	bool Inside( Cell lo, Cell hi ) const
	{
		return x >= lo.x && x <= hi.x && y >= lo.y && y <= hi.y && z >= lo.z && z <= hi.z;
	}
	int32_t Axis( int axis ) const { return axis == 0 ? x : axis == 1 ? y : z; }
};

// Columns of the Source pitch/yaw/roll rotation. Footprints and attachment
// surfaces use quarter turns even when the visible model has a finer yaw.
struct Basis
{
	Cell x, y, z;
	explicit Basis( Cell angles )
	{
		auto sine = [](int degrees) {
			static const int values[] = { 0, 1, 0, -1 };
			return values[((degrees % 360 + 405) / 90) % 4];
		};
		const int sp = sine(angles.x), cp = sine(angles.x % 360 + 90);
		const int sy = sine(angles.y), cy = sine(angles.y % 360 + 90);
		const int sr = sine(angles.z), cr = sine(angles.z % 360 + 90);
		x = Cell(cp*cy, cp*sy, -sp);
		y = Cell(sr*sp*cy-cr*sy, sr*sp*sy+cr*cy, sr*cp);
		z = Cell(cr*sp*cy+sr*sy, cr*sp*sy-sr*cy, cr*cp);
	}

	// VectorAngles for the 24 axial orientations (ELF 0x115360,
	// Mach-O 0x10eb20). Vertical forward vectors always use zero roll.
	static Cell Angles( Cell forward, Cell up )
	{
		auto yaw = []( Cell v ) { return v.y ? v.y*90 : v.x < 0 ? 180 : 0; };
		if ( forward.z )
			return {-90*forward.z,yaw({-forward.z*up.x,-forward.z*up.y,0}),0};
		const int roll = up.z ? (up.z < 0 ? 180 : 0) : 90*(forward.y*up.x-forward.x*up.y);
		return {0,yaw(forward),roll};
	}

	Cell Apply( Cell p ) const
	{
		return Cell( x.x*p.x + y.x*p.y + z.x*p.z,
		             x.y*p.x + y.y*p.y + z.y*p.z,
		             x.z*p.x + y.z*p.y + z.z*p.z );
	}
};

struct Voxel
{
	bool solid = true;
	bool portal[3] = { true, true, true };
};

// Negative X/Y/Z faces are stored on the cell. Positive faces share the next
// cell's bits, hence the extra layer on each axis in the save file.
class Grid
{
public:
	static const int MaxSize = 25;
	Grid() { Resize( Cell(8,6,4) ); }
	bool Resize( Cell size );
	Cell Size() const { return size; }
	bool Contains( Cell p ) const;
	bool Solid( Cell p ) const { return !Contains(p) || At(p).solid; }
	Voxel &At( Cell p ) { return cells[Index(p)]; }
	const Voxel &At( Cell p ) const { return cells[Index(p)]; }
	bool &Portal( Cell p, int face );
	static Cell Normal( int face );
	bool Exposed( Cell p, int face ) const;
	std::vector<Cell> SelectFaces( Cell start, Cell end, int face, bool flood ) const;
private:
	size_t Index( Cell p ) const { return (size_t(p.z)*(size.y+1)+p.y)*(size.x+1)+p.x; }
	Cell size;
	std::vector<Voxel> cells;
};

struct Instance
{
	std::string name;
	int32_t entities = 0, brushes = 0, sides = 0;
};
struct Model
{
	std::string mesh, texture;
};
struct SubType
{
	std::string name, image, tooltip;
	Cell palette = Cell(-1,-1,-1);
	std::vector<Model> models;
	std::map<std::string,std::string> sounds, animations;
};
using Fields = std::map<std::string,std::string>;
struct Surface
{
	Cell normal, pos;
};
struct OccupiedVoxel
{
	Cell pos;
	uint32_t type, against;
	std::vector<Surface> surfaces;
};
struct ConnectionPoint
{
	Cell dir, pos, signageOffset;
	int32_t priority, group;
};
struct EmbedFace
{
	Cell center, dimensions;
	std::string grid;
};
struct Overlay
{
	Cell center, dimensions;
	std::string material;
	int32_t rotation;
};
struct Definition
{
	std::string type, itemClass, invalidSurface, targetName;
	std::string subTypeProperty, movementHandle, desiredFacing;
	bool copyable = true, deletable = true, occupies = true;
	bool pseudoHandle = false, anchorOnGoo = false, anchorOnBarriers = false;
	Cell offset;
	std::vector<SubType> subtypes;
	std::vector<Instance> instances;
	std::vector<OccupiedVoxel> occupied;
	std::vector<Cell> anchors;
	std::vector<Cell> embedded;
	std::vector<EmbedFace> faces;
	std::vector<Overlay> overlays;
	std::vector<ConnectionPoint> points;
	Fields defaults, loadDefaults, variables;
	std::map<std::string,int32_t> indices;
	std::map<std::string,Fields> inputs, outputs;
	size_t DoorInstanceCount() const;
};
using Catalog = std::map<std::string,Definition>;
bool ParseCatalog( KeyValues &root, Catalog &catalog );
void WriteItemProperties( KeyValues &out, const Fields &fields );

enum class ConnectionVisibility : int32_t { Antline, Signage, Hidden };

struct Item
{
	ConnectionVisibility visibility = ConnectionVisibility::Antline;
	std::string type;
	Cell pos, angles;
	float local[3] = {};
	float catapultHeight = 3.0f;
	bool deletable = true;
	Fields properties;
	void InitializeDoor( const Definition &def, bool enabled );
	void OrientOnFace( const Definition &def, int face );
	bool Active() const;
	bool AnchorIn( const Definition &def, Cell lo, Cell hi ) const;
	const SubType *Variant( const Definition &def ) const;
};
bool RotateOnSurface( Item &item );
struct Connection
{
	int32_t sender, receiver;
	std::string type;
	bool UserLink( int item ) const
	{
		return (sender == item || receiver == item) &&
		       (type == "CONNECTION_STANDARD" || type == "CONNECTION_TBEAM_POLARITY");
	}
};
// The more restrictive endpoint controls the entire wire (Mach-O 0x3b680).
inline ConnectionVisibility LinkVisibility( const Item &a, const Item &b )
{
	return a.visibility > b.visibility ? a.visibility : b.visibility;
}

// A straight run can cross multiple voxel faces. The first dot belongs
// to cell, with the center of the whole strip in Hammer units.
struct IndicatorStrip
{
	Cell cell;
	int face;
	Cell center, axis;
	int dots;
	bool corner;
};

struct MapBudget
{
	float fractions[4] = {};
	float mean = 0, peak = 0, progress = -1;
	void Calculate( int64_t entities, int64_t brushes, int64_t sides, int64_t overlays );
};

// g_InvalidStateData (ELF 0x28b7a0). Only the low four flags prevent export.
enum ItemIssue : uint32_t
{
	InvalidPosition = 1, Submerged = 4, Misaligned = 8, BlockingIssues = 15, NoConnections = 16
};

struct Chamber
{
	Grid grid;
	std::vector<Item> items;
	std::vector<Connection> connections;
	float compileTime = 15.0f;
	void Initialize();
	void Initialize( const Catalog &catalog );
	bool Place( const Catalog &catalog, Item item, int moving = -1 );
	// Five-way handles use relative clockwise turns (0, 9, 18, 27) or center (11).
	bool SetLaserConfig( const Catalog &catalog, int index, int config );
	bool Copy( const Catalog &catalog, int index, Cell destination, const Cell *angles = nullptr );
	int PreferUnwiredDuplicate( int hit ) const;
	bool Remove( int index );
	bool SetVolume( const Catalog &catalog, Cell lo, Cell hi, bool solid );
	bool DeleteVolume( const Catalog &catalog, Cell lo, Cell hi ) { return SetVolume(catalog,lo,hi,false); }
	bool Connect( const Catalog &catalog, int sender, int receiver, const std::string &type );
	bool Disconnect( int sender, int receiver, const std::string &type );
	std::vector<size_t> MenuConnections( int item ) const;
	bool SetProperty( const Catalog &catalog, int index, const std::string &key, const std::string &value );
	bool EditFaces( const Catalog &catalog, std::vector<Cell> &selection, int face, bool expand );
	enum class PortalEdit { Toggle, Invert, Enable, Disable };
	bool EditPortalability( const std::vector<Cell> &selection, int face, PortalEdit edit );
	bool EditVolumePortalability( Cell lo, Cell hi, PortalEdit edit );
	bool Cooperative() const;
	std::vector<uint32_t> ItemIssues( const Catalog &catalog ) const;
	// Submerged items are editable but prevent a playable export.
	enum class Validation { Edit, Export };
	bool Valid( const Catalog &catalog, Validation mode = Validation::Export ) const;
	MapBudget MeasureBudget( const Catalog &catalog ) const;
	float Budget( const Catalog &catalog ) const { return MeasureBudget(catalog).progress; }
	bool OverLimits( const Catalog &catalog ) const;
};

// 64 bits per face in grid order, with world tangents in ascending axis order.
std::vector<uint64_t> AntLineObstructions( const Chamber &chamber, const Catalog &catalog,
                                          std::vector<bool> &colliding );
using IndicatorRoutes = std::map<std::size_t,std::vector<IndicatorStrip>>;

struct ConnectionSign
{
	Cell cell, center, axis; // Center in Hammer units, axis in the mounting plane.
	int face;
	const char *texture, *material;
};
using ConnectionSigns = std::map<std::size_t,std::vector<ConnectionSign>>;
enum class IndicatorPanelType : int32_t { Check, Timer, None };
struct IndicatorPanel
{
	Cell cell, center, axis; // Hammer units and tangent as for a ConnectionSign.
	int face;
	IndicatorPanelType type;
};
using IndicatorPanels = std::map<std::size_t,IndicatorPanel>;
bool HasTimerPanel( const Chamber &chamber, const IndicatorPanels &panels, int sender );
void UpdateTimerSounds( Chamber &chamber, const Catalog &catalog );
// Connection signs and panels use link indices. Exit signs use item indices
// and share the same attachment slots, after all visible links are placed.
IndicatorRoutes LayoutIndicators( const Chamber &chamber, const Catalog &catalog,
                                  ConnectionSigns *signs = nullptr, IndicatorPanels *panels = nullptr,
                                  ConnectionSigns *exitSigns = nullptr );

class History
{
public:
	void Reset();
	void Record( const Chamber &before );
	bool CanUndo() const { return !undo.empty(); }
	bool CanRedo() const { return !redo.empty(); }
	bool Undo( Chamber &current );
	bool Redo( Chamber &current );
private:
	std::vector<Chamber> undo, redo;
};
}
