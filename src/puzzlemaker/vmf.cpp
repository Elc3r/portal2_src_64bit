#include "itemgoo.h"
#include "itembarrieranchor.h"
#include "itembarrierhazard.h"
#include "itemrailplatform.h"
#include "itemcatapult.h"
#include "itempistonplatform.h"
#include "itemangledpanel.h"
#include "vmf.h"
#include "mathlib/mathlib.h"
#include "tier1/strtools.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <set>

namespace peti
{
namespace
{
using std::string;
using std::to_string;

const int Scale = 128;
const int Stride = Grid::MaxSize + 2;
const char NoDraw[] = "TOOLS/TOOLSNODRAW";
using Point = std::array<int32_t,3>;

Cell Times( Cell p, int scale )
{
	return Cell(p.x*scale, p.y*scale, p.z*scale);
}

string VectorText( Cell p )
{
	return to_string(p.x) + " " + to_string(p.y) + " " + to_string(p.z);
}

string Field( const Fields &fields, const string &key, const string &fallback = "" )
{
	auto it = fields.find(key);
	return it == fields.end() ? fallback : it->second;
}

// The same face can be referenced by a brush, a sign and multiple antlines.
// The original reserves a 27^3 lattice for these IDs (ELF 0x6bc88).
int32_t FaceID( Cell boundary, int axis )
{
	return 3 * ((boundary.x*Stride + boundary.y)*Stride + boundary.z) + 4 + axis;
}

struct Side
{
	enum Alignment { World, HullFront, HullBack, HullEdge, GooSurface, Glass, Fizzler, LaserField };
	Side( int32_t id = 0, const string &material = "", Alignment alignment = World, int spanAxis = -1 )
		: id(id), material(material), alignment(alignment), spanAxis(spanAxis) {}
	int32_t id;
	string material;
	Alignment alignment;
	int spanAxis;
};

using Sides = std::array<Side,6>;

// CExportPlane::JustifyTextureUsingExtents (ELF 0xbacc0). Align to
// the projected minimum. Mode 6 fits one repeat to the whole face.
string TextureAxis( Cell direction, Cell low, Cell high, int pixels, int offset, double scale = 0 )
{
	auto project = [direction]( Cell p ) {
		return p.x*direction.x + p.y*direction.y + p.z*direction.z;
	};
	int a = project(low), b = project(high);
	if ( a > b ) std::swap(a,b);
	if ( !scale ) scale = double(b-a)/pixels;
	const double shift = std::fmod(-a/scale,double(pixels))+offset;
	char axis[96];
	V_snprintf(axis,sizeof(axis),"[%d %d %d %.9g] %.9g",direction.x,direction.y,direction.z,
	           shift == 0 ? 0.0 : shift,scale);
	return axis;
}

// GetSurfaceMaterial (ELF 0x66cc0). Only walls distinguish each grid
// size. A checkered white floor uses the same tile as a checkered wall.
const char *Tile( int face, bool white, const string &grid = "" )
{
	if ( !white )
	{
		if ( face % 3 == 2 ) return "metal/black_floor_metal_001c";
		if ( grid == "2x1" ) return "metal/black_wall_metal_002e";
		if ( grid == "2x2" ) return "metal/black_wall_metal_002a";
		if ( grid == "4x4" ) return "metal/black_wall_metal_002b";
		return "metal/black_wall_metal_002c";
	}
	if ( grid == "4x4_Checkered" ) return "tile/white_floor_tile002b";
	if ( face == 2 ) return "tile/white_floor_tile002a";
	if ( face == 5 || grid == "4x4" ) return "tile/white_wall_tile003f";
	if ( grid == "1x1" ) return "tile/white_wall_tile003h";
	if ( grid == "2x2" ) return "tile/white_wall_tile003c";
	return "tile/white_wall_tile003a";
}

int FaceForNormal( Cell normal )
{
	for ( int i = 0; i < 6; ++i )
		if ( Grid::Normal((i+3)%6) == normal ) return i;
	return -1;
}

int32_t SurfaceID( Cell air, int face )
{
	return FaceID(face < 3 ? air : air + Grid::Normal(face),face%3);
}

struct Object
{
	const Item *item = nullptr;
	const Definition *def = nullptr;
	const Object *target = nullptr;
	bool hasDropper = false;
	Rail rail;
	std::vector<Cell> recess;
	string name;
	Cell origin;
	const BarrierLayout::Pane *pane = nullptr;
	std::vector<HazardLine> field;
	Fields values;
	std::vector<std::pair<string,string>> outputs;
	int standard = 0, polarity = 0;
	size_t index = 0;

	// CreateHazardModel passes the owner's ID to VMFEntityInstanceHeader
	// (ELF 0xc924f, 0xee9b0). The relay targets append it too (0xcbc16).
	string HazardModelName( bool end ) const
	{
		return name + (end ? "_modelEnd" : "_modelStart") + to_string(index);
	}
};

// VMFEntityOutputs / ELF 0x117fa0 uses ESC separators and an empty
// parameter. The receiver instance resolves the actual counter input.
void Wire( Object &from, const string &to, const Fields &outputs, const Fields &inputs )
{
	for ( const char *action : { "Activate", "Deactivate" } )
	{
		string output = Field(outputs,action), input = Field(inputs,action);
		if ( !output.empty() && !input.empty() )
			from.outputs.emplace_back(output, to + "\x1b" + input + "\x1b\x1b" "0" "\x1b-1");
	}
}

Cell Magnitude( Cell p )
{
	return Cell(std::abs(p.x),std::abs(p.y),std::abs(p.z));
}

Cell Cross( Cell a, Cell b )
{
	return Cell(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);
}

class Exporter
{
public:
	Exporter( const Chamber &chamber, const Catalog &catalog, bool coop, bool startInElevator )
		: grid(chamber.grid), coop(coop),
		  playerStart(startInElevator ? "$no_player_start 1" : "$no_player_start 0"),
		  catalog(catalog), chamber(chamber), barriers(chamber,catalog), goo(chamber) {}

	int64_t entities = 0, brushes = 0, sides = 0, overlays = 0;
	bool counting = false;

	bool Write( string &out )
	{
		if ( !Prepare() )
			return false;
		Begin("versioninfo");
		Key("editorversion","400");
		Key("editorbuild","5304");
		Key("mapversion","1");
		Key("formatversion","100");
		Key("prefab","0");
		End();
		Begin("visgroups");
		End();
		Begin("viewsettings");
		Key("bSnapToGrid","1");
		Key("bShowGrid","1");
		Key("bShowLogicalGrid","0");
		Key("nGridSpacing","16");
		Key("bShow3DGrid","0");
		End();
		if ( !World() )
			return false;
		GooTriggers();

		for ( const Object &obj : objects )
			if ( obj.def && !ExportItem(obj) )
				return false;
		if ( !Indicators() || !PaintHelpers() ) return false;
		// ExportAllFrames follows the generated items (ELF 0x9584b).
		for ( const Object &obj : objects )
			if ( obj.pane && !BarrierFrames(obj) ) return false;
		Begin("cameras");
		Key("activecamera","-1");
		End();
		Begin("cordons");
		Key("active","0");
		End();
		if ( failed )
			return false;
		out.swap(text);
		return true;
	}

private:
	const Grid &grid;
	const bool coop;
	const char *const playerStart;
	const Catalog &catalog;
	const Chamber &chamber;
	string text, indent;
	bool failed = false, paint = false;
	int32_t nextID = 3*Stride*Stride*Stride + 4;
	int32_t brushCount = 0;
	std::vector<Object> objects;
	BarrierLayout barriers;
	struct PaneCell
	{
		bool used[6][6] = {};

		// EdgeVoxel::GetEdge (Mach-O 0x99140) shares one flag between
		// the two faces meeting at an edge, regardless of their order.
		bool &Edge( Cell a, Cell b )
		{
			int i = FaceForNormal(a), j = FaceForNormal(b);
			if ( i > j ) std::swap(i,j);
			return used[i][j];
		}
	};
	std::map<Point,PaneCell> paneCells;
	// Each cutout voxel tracks the six full hull faces already emitted.
	std::map<Point,uint8_t> cutouts;
	GooVolume goo;
	std::set<int32_t> smallGrid;
	std::map<int32_t,std::vector<int32_t>> hullFaces;
	ConnectionSigns signs, exitSigns;
	struct SenderIndicators
	{
		string toggleName;
		std::vector<IndicatorStrip> strips;
	};
	std::map<int,SenderIndicators> indicators;
	std::vector<Cell> lights;
	struct PanelInstance
	{
		Object object;
		Cell angles;
	};
	std::vector<PanelInstance> panels;
	string OverlaySides( Cell cell, int face, Cell center, Cell extent ) const;
	bool PrepareIndicators( const IndicatorPanels &layout );
	bool Indicators();

	void Begin( const char *name )
	{
		if ( counting ) return;
		text += indent + name + "\n" + indent + "{\n";
		indent += '\t';
	}
	void End()
	{
		if ( counting ) return;
		indent.pop_back();
		text += indent + "}\n";
	}
	void Key( const string &key, const string &val )
	{
		if ( counting ) return;
		if ( key.find_first_of("\"\r\n") != string::npos || val.find_first_of("\"\r\n") != string::npos ||
			key.find('\0') != string::npos || val.find('\0') != string::npos )
		{
			failed = true;
			return;
		}
		text += indent + "\"" + key + "\" \"" + val + "\"\n";
	}
	void Entity( const char *kind, const string &name = "" )
	{
		++entities;
		if ( counting ) return;
		Begin("entity");
		Key("id",to_string(++nextID));
		Key("classname",kind);
		if ( !name.empty() )
			Key("targetname",name);
	}

	bool Prepare();
	bool World();
	void EmbeddingHull( const Object &obj );
	void HullSolid( Cell center, Cell size, int face, Cell air, Cell anchor, const char *material );
	void Brush( Cell low, Cell high, const Sides &sides, int bevelFace = -1, bool quarterUnits = false, int inset = 2 );
	Sides Uniform( const string &material );
	void GooTriggers();
	bool Hazard( const Object &obj, const HazardLine &line );
	void BarrierBrushKeys( Cell origin );
	bool BarrierTiles( const Object &obj );
	bool BarrierFrames( const Object &obj );
	void Catapult( const Object &obj );
	bool PaintHelpers();
	bool PaintBomb( const Object &obj );
	bool ExportItem( const Object &obj );
	bool InstanceHeader( const Definition &def, size_t index, const string &name );
	bool InstanceAt( const Definition &def, size_t index, Cell origin, Cell angles, const string &name );
	void Replacements( const Object &obj );
	bool Elevators( const Definition &def );
	void ExitSigns( const Object &obj );
	void Sign( const string &name, const string &material, const string &sideIDs, Cell pos,
	           Cell normal, Cell u, Cell v, int width, int height,
	           const char *endU = "1", const char *startV = "1" );
	bool Signs( const Object &obj );
	bool Portalable( Cell p, Cell normal ) const;
};

bool Exporter::Portalable( Cell p, Cell normal ) const
{
	// Recesses can extend several cells outside the chamber.
	if ( !grid.Contains(p) && !grid.Contains(p+normal) ) return false;
	Cell boundary = p;
	for ( int i = 0; i < 3; ++i )
	{
		if ( !normal.Axis(i) ) continue;
		if ( normal.Axis(i) > 0 ) boundary = p + normal;
		return grid.At(boundary).portal[i];
	}
	return false;
}

bool Exporter::Prepare()
{
	objects.resize(chamber.items.size());
	for ( size_t i = 0; i < objects.size(); ++i )
	{
		const Item &item = chamber.items[i];
		if ( !item.Active() )
			continue;
		bool isCoopDoor = item.type == "ITEM_COOP_ENTRY_DOOR" || item.type == "ITEM_COOP_EXIT_DOOR";
		bool isDoor = isCoopDoor || item.type == "ITEM_ENTRY_DOOR" || item.type == "ITEM_EXIT_DOOR";
		string type = item.type;
		if ( isDoor && isCoopDoor != coop )
		{
			// New single-player chambers may not have saved their alternate doors yet.
			type = coop ? "ITEM_COOP_" + type.substr(5) : "ITEM_" + type.substr(10);
			if ( std::any_of(chamber.items.begin(),chamber.items.end(),
				[&type](const Item &other) { return other.type == type && Field(other.properties,"Enabled") != "0"; }) )
				continue;
		}
		auto it = catalog.find(type);
		if ( it == catalog.end() || !grid.Contains(item.pos) )
			return false;
		const Definition &def = it->second;
		Object &obj = objects[i];
		obj.item = &item;
		obj.def = &def;
		obj.index = i;
		obj.name = def.targetName + to_string(obj.index);
		obj.values = def.defaults;
		for ( const auto &p : item.properties )
			obj.values[p.first] = p.second;
		if ( type == "ITEM_BARRIER" )
		{
			obj.pane = barriers.Get(i);
			if ( !obj.pane ) return false;
		}
		if ( type == "ITEM_RAIL_PLATFORM" )
		{
			if ( !obj.rail.Read(chamber,int(i)) ) return false;
			obj.rail.Export(item,obj.values);
		}
		if ( type == "ITEM_PISTON_PLATFORM" && !PistonExport(chamber,int(i),obj.values) ) return false;
		if ( IsAngledPanel(item) && !UpdateAngledPanel(obj.values) ) return false;
		for ( float f : item.local )
			if ( !std::isfinite(f) || std::fabs(f) > Grid::MaxSize )
				return false;
		// VMFEntityOrigin (ELF 0xeebd0) scales both the cell and local
		// position, then adds the unrotated Exporting/Offset in map units.
		obj.origin = Times(item.pos,Scale) + def.offset + Cell(
			int(std::round(item.local[0]*Scale)), int(std::round(item.local[1]*Scale)),
			int(std::round(item.local[2]*Scale)) );
		if ( type == "ITEM_BARRIER_HAZARD" )
		{
			if ( !HazardLines(chamber,int(i),obj.field) ) return false;
			auto out = def.outputs.find("CONNECTION_HAZARD");
			auto brush = def.inputs.find("CONNECTION_HAZARD_BRUSH");
			auto model = def.inputs.find("CONNECTION_HAZARD_MODEL");
			if ( out == def.outputs.end() || model == def.inputs.end() || brush == def.inputs.end() )
				return false;
			Wire(obj,obj.name+"_brush",out->second,brush->second);
			Wire(obj,obj.HazardModelName(false),out->second,model->second);
			Wire(obj,obj.HazardModelName(true),out->second,model->second);
		}
		if ( item.type == "ITEM_PAINT_SPLAT" || item.type == "ITEM_DROPPER_PAINT" )
		{
			paint = true;
			// OnPreExport, ELF 0xde990. The palette skips REFLECT_POWER.
			string gel = Field(obj.values,"ITEM_PROPERTY_PAINT_TYPE","0");
			if ( gel.size() != 1 || gel[0] < '0' || gel[0] > '3' ) return false;
			if ( gel[0] > '0' ) ++gel[0];
			obj.values["ITEM_PROPERTY_PAINT_EXPORT_TYPE"] = gel;
		}
		Basis basis(item.angles);
		// HasSmallGridItem (ELF 0x6afd0) only considers light panels and
		// the two emitters of each row, including stepped hazard fields.
		if ( type == "ITEM_LIGHT_PANEL" )
			smallGrid.insert(SurfaceID(item.pos,FaceForNormal(basis.z)));
		for ( const HazardLine &line : obj.field )
		{
			smallGrid.insert(SurfaceID(line.Position(item,line.first),FaceForNormal(basis.z)));
			smallGrid.insert(SurfaceID(line.Position(item,line.last),FaceForNormal(Times(basis.z,-1))));
		}
		// Track VMFs extend behind the mounting surface. Their footprint
		// follows the handles, including the collapsed single-track lift.
		if ( type == "ITEM_RAIL_PLATFORM" )
		{
			for ( int t = 0; t <= obj.rail.Length(); ++t )
				obj.recess.push_back(obj.rail.Position(item,t) + Times(basis.z,-1));
		}
		else
		{
			for ( Cell local : def.embedded )
				obj.recess.push_back(item.pos + basis.Apply(local + Cell(0,0,-1)));
		}
		for ( Cell q : obj.recess )
			cutouts[{{q.x,q.y,q.z}}] = 0;
	}

	IndicatorPanels layout;
	const IndicatorRoutes paths = LayoutIndicators(chamber,catalog,&signs,&layout,coop ? nullptr : &exitSigns);
	for ( Object &obj : objects )
		if ( obj.def && obj.def->type == "ITEM_BUTTON_PEDESTAL" )
			obj.values["ITEM_PROPERTY_TIMER_SOUND"] = HasTimerPanel(chamber,layout,int(obj.index)) ? "1" : "0";
	for ( size_t i = 0; i < chamber.connections.size(); ++i )
	{
		const Connection &link = chamber.connections[i];
		if ( size_t(link.sender) >= objects.size() || size_t(link.receiver) >= objects.size() ||
			link.sender == link.receiver )
			return false;
		Object &from = objects[link.sender], &to = objects[link.receiver];
		if ( !from.def || !to.def )
			continue;
		if ( link.type == "CONNECTION_BOX_DROPPER" || link.type == "CONNECTION_PAINT_DROPPER" )
		{
			if ( link.type == "CONNECTION_PAINT_DROPPER" )
			{
				if ( from.def->type != "ITEM_PAINT_SPLAT" || to.def->type != "ITEM_DROPPER_PAINT" || to.target )
					return false;
				to.target = &from;
			}
			from.hasDropper = true;
			continue;
		}
		if ( link.type == "CONNECTION_CATAPULT_TARGET" )
		{
			if ( from.def->type != "ITEM_CATAPULT" || to.def->type != "ITEM_CATAPULT_TARGET" ||
			     from.target || to.target ) return false;
			from.target = &to;
			to.target = &from;
			from.values["ITEM_PROPERTY_TARGET_NAME"] = from.name + "-target";
			continue;
		}
		bool polarity = link.type == "CONNECTION_TBEAM_POLARITY";
		auto src = from.def->outputs.find(polarity ? "CONNECTION_STANDARD" : link.type);
		auto dst = to.def->inputs.find(link.type);
		if ( link.type == "CONNECTION_STANDARD" ) ++to.standard;
		if ( polarity ) ++to.polarity;
		if ( src == from.def->outputs.end() || dst == to.def->inputs.end() )
		{
			// Mechanical dependencies (e.g. anchor to extent) aren't Source I/O.
			if ( polarity || link.type == "CONNECTION_STANDARD" ) return false;
			continue;
		}
		Wire(from,to.name,src->second,dst->second);
		// CEditorItemConnectionAntLine::Export (ELF 0x87ef0) names all
		// overlays from one sender @<target><index>_indicator.
		if ( link.type == "CONNECTION_STANDARD" || polarity )
		{
			// The sender still owns a toggle when a link is hidden or
			// uses a pair of shapes instead of a strip of dots.
			auto &strips = indicators[link.sender].strips;
			auto path = paths.find(i);
			if ( path != paths.end() )
				strips.insert(strips.end(),path->second.rbegin(),path->second.rend());
		}
	}
	return PrepareIndicators(layout);
}

// AddIndicatorItems (ELF 0x94f10, Mach-O 0x540e0). The generated items
// follow the point lights in factory order and never enter the saved chamber.
bool Exporter::PrepareIndicators( const IndicatorPanels &layout )
{
	const auto light = catalog.find("ITEM_POINT_LIGHT");
	if ( light != catalog.end() )
	{
		const Cell size = grid.Size();
		// ExportItemsToVMF scans each horizontal layer in X then Y
		// order (ELF 0x95499, Mach-O 0x53943). AddLightInstanceItem
		// accepts only air cells where (x | y | z) & 3 is zero.
		for ( int z = 0; z < size.z; z += 4 )
			for ( int x = 0; x < size.x; x += 4 )
				for ( int y = 0; y < size.y; y += 4 )
				{
					const Cell p(x,y,z);
					if ( !grid.Solid(p) ) lights.push_back(Times(p,Scale)+light->second.offset);
				}
	}

	// Both generated connections use the standard output even when
	// the original link changes the polarity of a funnel.
	auto connect = [](Object &sender, const Definition &def, const string &name) {
		auto outputs = sender.def->outputs.find("CONNECTION_STANDARD");
		auto inputs = def.inputs.find("CONNECTION_STANDARD");
		if ( outputs == sender.def->outputs.end() || inputs == def.inputs.end() ) return false;
		Wire(sender,name,outputs->second,inputs->second);
		return true;
	};
	const auto toggle = catalog.find("ITEM_INDICATOR_TOGGLE");
	size_t next = objects.size()+lights.size();
	for ( auto &entry : indicators )
	{
		if ( toggle == catalog.end() ) return false;
		entry.second.toggleName = toggle->second.targetName+to_string(next++);
		if ( !connect(objects[entry.first],toggle->second,entry.second.toggleName) ) return false;
	}

	// CreateIndicatorPanelItem (ELF 0x880a0) uses VectorAngles(planeY,N).
	// The panel model faces along its local Z, with local X pointing up
	// the wall. The six canonical planes require only quarter turns.
	static const Cell angles[] = {
		{-90,180,0}, {-90,-90,0}, {0,90,0}, {-90,0,0}, {-90,90,0}, {0,-90,180}
	};
	for ( const auto &entry : layout )
	{
		const Connection &link = chamber.connections[entry.first];
		Object &sender = objects[link.sender];
		const IndicatorPanel &panel = entry.second;
		if ( !sender.def || !objects[link.receiver].def || panel.type == IndicatorPanelType::None ) continue;
		const bool timed = panel.type == IndicatorPanelType::Timer;
		const auto def = catalog.find(timed ? "ITEM_INDICATOR_PANEL_TIMER" : "ITEM_INDICATOR_PANEL");
		if ( def == catalog.end() || panel.face < 0 || panel.face >= 6 ) return false;
		panels.emplace_back();
		panels.back().angles = angles[panel.face];
		Object &obj = panels.back().object;
		obj.def = &def->second;
		obj.index = next++;
		obj.name = obj.def->targetName+to_string(obj.index);
		const Cell normal = Times(Grid::Normal(panel.face),-1);
		obj.origin = panel.center+Times(normal,Scale/2)+obj.def->offset+Cell(-64,-64,-64);
		obj.values = obj.def->defaults;
		obj.values["ITEM_PROPERTY_IS_PANEL_TIMER"] = timed ? "1" : "0";
		if ( timed ) obj.values["ITEM_PROPERTY_TIMER_DELAY"] = Field(sender.values,"ITEM_PROPERTY_TIMER_DELAY");
		if ( !connect(sender,*obj.def,obj.name) ) return false;
	}
	return true;
}

// CMapFile::PlaneFromPoints uses (p0-p1) cross (p2-p1). The cyclic
// permutation of axes keeps the normal pointing away from the solid.
void Exporter::Brush( Cell low, Cell high, const Sides &sides, int bevelFace, bool quarterUnits, int inset )
{
	++brushCount;
	if ( (!counting && brushCount > 8192) || low.x >= high.x || low.y >= high.y || low.z >= high.z )
	{
		failed = true;
		return;
	}
	++brushes;
	this->sides += 6;
	if ( counting ) return;
	Begin("solid");
	Key("id",to_string(++nextID));
	for ( int i = 0; i < 6; ++i )
	{
		const int axis = i % 3, u = (axis+1)%3, v = (axis+2)%3;
		Cell delta(high.x-low.x,high.y-low.y,high.z-low.z);
		Cell base = low;
		if ( i < 3 )
			base = base + Times(Grid::Normal(axis+3),delta.Axis(axis));
		Cell a = base + Times(Grid::Normal(u+3),delta.Axis(u));
		Cell b = base + Times(Grid::Normal(v+3),delta.Axis(v));
		// Keep the outer face at full size. The panel top has a 2-unit
		// rear bevel (ELF 0xbbd70), embedding hulls a 4-unit bevel.
		if ( bevelFace >= 0 && axis != bevelFace%3 )
		{
			const int depth = bevelFace%3;
			const int rear = (bevelFace < 3 ? low : high).Axis(depth);
			for ( Cell *p : { &base,&a,&b } )
				if ( p->Axis(depth) == rear ) *p = *p + Times(Grid::Normal(i),inset);
		}
		if ( i >= 3 ) std::swap(a,b);
		Begin("side");
		Key("id",to_string(sides[i].id ? sides[i].id : ++nextID));
		auto point = [quarterUnits](Cell p) {
			if ( !quarterUnits ) return VectorText(p);
			char vector[64];
			V_snprintf(vector,sizeof(vector),"%g %g %g",p.x*0.25,p.y*0.25,p.z*0.25);
			return string(vector);
		};
		Key("plane","(" + point(a) + ") (" + point(base) + ") (" + point(b) + ")");
		Key("material",sides[i].material);
		if ( sides[i].alignment == Side::World )
		{
			Key("uaxis",axis == 0 ? "[0 1  0 0] 0.25" : axis == 1 ? "[1 0  0 0] 0.25" : "[1  0 0 0] 0.25");
			Key("vaxis",axis == 2 ? "[0 -1 0 0] 0.25" : "[0 0 -1 0] 0.25");
			Key("rotation","0");
		}
		else if ( sides[i].alignment == Side::Glass )
		{
			// Alignment 3 (ELF 0xbb600). Rotate both world texture
			// axes 45 degrees around V cross U and keep zero shifts.
			static const char *const uaxis[] = {
				"[0 0.707107 0.707107 0] 0.15",
				"[0.707107 0 0.707107 0] 0.15",
				"[0.707107 0.707107 0 0] 0.15"
			};
			static const char *const vaxis[] = {
				"[0 0.707107 -0.707107 0] 0.15",
				"[0.707107 0 -0.707107 0] 0.15",
				"[0.707107 -0.707107 0 0] 0.15"
			};
			Key("uaxis",uaxis[axis]);
			Key("vaxis",vaxis[axis]);
			Key("rotation","45");
		}
		else if ( sides[i].alignment == Side::GooSurface )
		{
			// Alignment 8 (ELF 0xbb288) resets both scales after
			// justifying the full, grid-aligned 128-unit surface.
			Key("uaxis","[1 0 0 0] 1");
			Key("vaxis","[0 -1 0 0] 1");
			Key("rotation","0");
		}
		else if ( sides[i].alignment == Side::HullEdge )
		{
			// Alignment 2 rotates the beam across the slope. For a
			// 45 degree plane the first nonzero axis wins the tie.
			const int depth = bevelFace%3;
			const int across = axis > depth ? axis : depth;
			const int along = 3-axis-depth;
			const Cell edge = across == 2 ? Grid::Normal(along+3) : Cell(0,0,-1);
			Cell start = low;
			if ( across == axis && i < 3 )
				start = high + Times(Grid::Normal(axis),inset);
			Key("uaxis",TextureAxis(Grid::Normal(across+3),start,high,512,17,0.15));
			Key("vaxis",TextureAxis(edge,low,high,512,0,0.25));
			Key("rotation",across == 2 ? "90" : "0");
		}
		else if ( sides[i].alignment == Side::HullFront || sides[i].alignment == Side::HullBack )
		{
			const bool back = sides[i].alignment == Side::HullBack;
			const Cell margin = back ? Cell(inset,inset,inset) + Times(Grid::Normal(axis),inset) : Cell();
			const Cell lo = low + margin, hi = high + Times(margin,-1);
			Cell s = axis == 0 ? Cell(0,1,0) : Cell(1,0,0);
			Cell t = axis == 2 ? Cell(0,-1,0) : Cell(0,0,-1);
			Key("uaxis",TextureAxis(s,lo,hi,512,0,back ? 0 : 0.25));
			Key("vaxis",TextureAxis(t,lo,hi,512,0,back ? 0 : 0.25));
			Key("rotation","0");
		}
		else
		{
			// CExportPlane::Initialize (0xbb0d0, Mach-O 0x8b220).
			// Modes 5 and 7 rotate about V cross U before fitting.
			const bool laser = sides[i].alignment == Side::LaserField;
			const int span = sides[i].spanAxis;
			const int angle = span == 2 ? (laser ? 90 : 270) : (span == 1 && axis == 2 ? 90 : 0);
			Cell s = axis == 0 ? Cell(0,1,0) : Cell(1,0,0);
			Cell t = axis == 2 ? Cell(0,-1,0) : Cell(0,0,-1);
			if ( angle )
			{
				std::swap(s,t);
				if ( angle == 90 ) s = Times(s,-1);
				else t = Times(t,-1);
			}
			const int pixels = laser ? 512 : 1024;
			Key("uaxis",TextureAxis(s,low,high,pixels,0));
			Key("vaxis",TextureAxis(t,low,high,pixels,laser ? 256 : 0));
			Key("rotation",to_string(angle));
		}
		Key("lightmapscale","16");
		Key("smoothing_groups","0");
		End();
	}
	Begin("editor");
	Key("color","0 183 193");
	Key("visgroupshown","1");
	Key("visgroupautoshown","1");
	End();
	End();
}

Sides Exporter::Uniform( const string &material )
{
	Sides sides;
	for ( Side &s : sides ) s = {0,material};
	return sides;
}

// GenerateEmbeddingHullSolid (ELF 0x621f0). Center lies on the outer
// plane. All four edges recede by the brush depth at the back plane.
void Exporter::HullSolid( Cell center, Cell size, int face, Cell air, Cell anchor, const char *material )
{
	const int axis = face%3;
	const int depth = size.Axis(axis);
	if ( depth <= 0 || size.Axis((axis+1)%3) <= 2*depth || size.Axis((axis+2)%3) <= 2*depth )
	{
		failed = true;
		return;
	}
	const Cell half(size.x/2,size.y/2,size.z/2);
	center = center + Times(Grid::Normal(face),depth/2);
	Sides walls = Uniform("anim_wp/framework/squarebeams");
	for ( Side &side : walls ) side.alignment = Side::HullEdge;
	walls[(face+3)%6] = {0,"anim_wp/framework/backpanels_cheap",Side::HullBack};
	int32_t id = 0;
	if ( grid.Exposed(air,face) )
	{
		// A full cap keeps the item's lattice ID. The co-op exit
		// samples the adjacent tile but is anchored at the door.
		const bool full = size.Axis((axis+1)%3) == Scale && size.Axis((axis+2)%3) == Scale;
		id = full ? SurfaceID(anchor,face) : ++nextID;
		hullFaces[SurfaceID(air,face)].push_back(id);
	}
	walls[face] = {id,material,Side::HullFront};
	Brush(center + Times(half,-1),center + half,walls,face,false,depth);
}

// GenerateEmbeddingHull (ELF 0x62500) and ExportWorldSolidsForItem
// (0x7c620). Leave openings at the item's own occupied voxels, then
// fill just the strips explicitly specified by EmbedFace.
void Exporter::EmbeddingHull( const Object &obj )
{
	const Definition &def = *obj.def;
	if ( obj.recess.empty() ) return;
	const Item &item = *obj.item;
	Basis basis(item.angles);
	std::set<Point> volume;
	auto include = [&](Cell p) { volume.insert({{p.x,p.y,p.z}}); };
	for ( Cell p : obj.recess )
	{
		include(p);
		if ( item.type == "ITEM_RAIL_PLATFORM" ) include(p + basis.z);
	}
	for ( const OccupiedVoxel &voxel : def.occupied )
		include(item.pos + basis.Apply(voxel.pos));
	// The piston generates its occupied voxels dynamically.
	if ( def.occupied.empty() ) include(item.pos);
	for ( Cell p : obj.recess )
	{
		uint8_t &emitted = cutouts[{{p.x,p.y,p.z}}];
		for ( int i = 0; i < 6; ++i )
		{
			Cell normal = Grid::Normal((i+3)%6);
			Cell next = p + normal;
			if ( volume.count({{next.x,next.y,next.z}}) ) continue;
			// Overlapping recesses share the same brush and lattice ID.
			// Explicit EmbedFace strips below can still divide an opening.
			if ( emitted & (1u << i) ) continue;
			emitted |= 1u << i;
			const bool liquid = goo.Contains(next);
			const bool small = liquid || (grid.Contains(next) && smallGrid.count(SurfaceID(next,i)));
			const bool white = !liquid && Portalable(next,Grid::Normal(i));
			Cell center = Times(p,Scale) + Cell(64,64,64) + Times(normal,64);
			Cell size = Cell(128,128,128) + Times(Grid::Normal(i%3),124);
			HullSolid(center,size,i,next,next,Tile(i,white,small ? "4x4" : ""));
			if ( failed ) return;
		}
	}
	const int side = FaceForNormal(basis.z);
	const Cell ahead = item.pos + basis.z;
	const bool small = grid.Contains(ahead) &&
		(goo.Contains(ahead) || smallGrid.count(SurfaceID(ahead,side)));
	for ( const EmbedFace &face : def.faces )
	{
		const Cell center = Times(item.pos,Scale) + Cell(64,64,64)
			+ basis.Apply(face.center + Cell(-64,-64,-192));
		const Cell size = Magnitude(basis.Apply(face.dimensions));
		// IntVector3D(float,float,float) rounds half away from zero.
		const Cell sample = center + Times(basis.z,64) + Cell(-64,-64,-64);
		auto nearest = [](int v) { return (v+(v < 0 ? -64 : 64))/Scale; };
		const Cell air(nearest(sample.x),nearest(sample.y),nearest(sample.z));
		const bool white = !small && Portalable(air,Grid::Normal(side));
		HullSolid(center,size,side,air,item.pos,Tile(side,white,small ? "4x4" : face.grid));
		if ( failed ) return;
	}
}

bool Exporter::World()
{
	Begin("world");
	Key("id",to_string(++nextID));
	Key("mapversion","1");
	Key("classname","worldspawn");
	Key("detailmaterial","detail/detailsprites");
	Key("detailvbsp","detail.vbsp");
	Key("maxblobcount","250");
	Key("maxpropscreenwidth","-1");
	Key("skyname","sky_black_nofog");
	Key("paintinmap",paint ? "1" : "0");
	Cell size = grid.Size();
	for ( int x = -1; x <= size.x; ++x )
		for ( int y = -1; y <= size.y; ++y )
			for ( int z = -1; z <= size.z; ++z )
			{
				Cell p(x,y,z);
				if ( !grid.Solid(p) || cutouts.count({{x,y,z}}) )
					continue;
				Sides sides = Uniform(NoDraw);
				bool visible = false;
				for ( int i = 0; i < 6; ++i )
				{
					Cell n = Grid::Normal((i+3)%6);
					Cell air = p + n;
					if ( grid.Solid(air) ) continue;
					Cell boundary = i < 3 ? air : p;
					const int32_t id = FaceID(boundary,i%3);
					const bool white = grid.At(boundary).portal[i%3];
					const char *material = goo.Contains(air) ? "metal/black_wall_metal_002b"
						: Tile(i,white,smallGrid.count(id) ? "4x4" : "");
					sides[i] = {id,material};
					visible = true;
				}
				if ( visible )
					Brush(Times(p,Scale),Times(p+Cell(1,1,1),Scale),sides);
				if ( failed ) return false;
			}
	for ( const Object &obj : objects )
	{
		if ( obj.def && !obj.hasDropper ) EmbeddingHull(obj);
		if ( failed ) return false;
	}
	// VMFWorld / CreateGooSolid (ELF 0x704d0 / 0x61d30). Each
	// exposed column reaches the solid below its own surface cell.
	if ( !goo.surfaces.empty() )
	{
		Sides liquid = Uniform(NoDraw);
		liquid[2] = {0,goo.Cheap() ? "nature/toxicslime_puzzlemaker_cheap" :
		                            "NATURE/TOXICSLIME_A2_BRIDGE_INTRO",Side::GooSurface};
		for ( Cell top : goo.surfaces )
		{
			Brush(Times(goo.Bottom(top),Scale),Times(top,Scale)+Cell(128,128,96),liquid);
			if ( failed ) return false;
		}
	}
	End();
	return brushCount != 0 && !failed;
}

string Exporter::OverlaySides( Cell cell, int face, Cell center, Cell extent ) const
{
	// UTIL_GetSolidVoxelsBehindSurfaceBounds (ELF 0x118790) enumerates
	// every tile touched by the overlay in ascending world coordinate
	// order, including both halves of a sign centered on a seam.
	int low[3], high[3];
	for ( int i = 0; i < 3; ++i )
	{
		if ( i == face%3 ) low[i] = high[i] = cell.Axis(i);
		else
		{
			low[i] = (center.Axis(i)-extent.Axis(i))/Scale;
			high[i] = (center.Axis(i)+extent.Axis(i)-1)/Scale;
		}
	}
	string ids;
	for ( int x = low[0]; x <= high[0]; ++x )
		for ( int y = low[1]; y <= high[1]; ++y )
			for ( int z = low[2]; z <= high[2]; ++z )
			{
				const Cell air(x,y,z);
				if ( !grid.Exposed(air,face) ) continue;
				// GetAllFaceIDsForSurface (ELF 0x73d20). Keep generated
				// strips in insertion order. Omit unbacked lattice IDs
				// when the original solid was removed for an opening.
				const int32_t id = SurfaceID(air,face);
				auto append = [&](int32_t side) {
					if ( !ids.empty() ) ids += ' ';
					ids += to_string(side);
				};
				const Cell wall = air + Grid::Normal(face);
				if ( !cutouts.count({{wall.x,wall.y,wall.z}}) ) append(id);
				auto found = hullFaces.find(id);
				if ( found != hullFaces.end() )
					for ( int32_t side : found->second ) append(side);
			}
	return ids;
}

bool Exporter::Indicators()
{
	const auto light = catalog.find("ITEM_POINT_LIGHT");
	for ( Cell origin : lights )
	{
		if ( !InstanceAt(light->second,0,origin,Cell(),"") ) return false;
		End();
	}
	// ExportIndicatorSignageOverlay (Mach-O 0x3c580) exports 32-unit
	// square overlays. Visibility never changes the logical Source I/O.
	for ( const auto &pair : signs )
		for ( const ConnectionSign &sign : pair.second )
		{
			const string ids = OverlaySides(sign.cell,sign.face,sign.center,Cell(16,16,16));
			if ( ids.empty() ) continue;
			Cell n = Times(Grid::Normal(sign.face),-1);
			const Object &sender = objects[chamber.connections[pair.first].sender];
			Sign("@"+sender.name+"_indicator",sign.material,ids,sign.center,n,
			     sign.axis,Cross(n,sign.axis),32,32);
		}
	auto toggle = catalog.find("ITEM_INDICATOR_TOGGLE");
	for ( const auto &entry : indicators )
	{
		if ( toggle == catalog.end() ) return false;
		const Object &sender = objects[entry.first];
		const string name = "@"+sender.name+"_indicator";
		Cell origin = Times(sender.item->pos,Scale)+toggle->second.offset;
		if ( !InstanceAt(toggle->second,0,origin,Cell(),entry.second.toggleName) ) return false;
		Key("replace01","$indicator_name "+name);
		End();

		// ExportIndicatorDotOverlay (ELF 0x878a0, Mach-O 0x3c0b0) and
		// VMFOverlay (ELF 0xefc10, Mach-O 0xe0460) put V along the strip.
		for ( const IndicatorStrip &strip : entry.second.strips )
		{
			const Cell extent = Cell(8,8,8)+Times(Magnitude(strip.axis),8*(strip.dots-1));
			const string ids = OverlaySides(strip.cell,strip.face,strip.center,extent);
			if ( ids.empty() ) continue;
			Cell n = Times(Grid::Normal(strip.face),-1);
			string repeats = to_string(strip.dots);
			Sign(name,strip.corner ? "signage/indicator_lights/indicator_lights_corner_floor" :
			                         "signage/indicator_lights/indicator_lights_floor",
			     ids,strip.center,n,Cross(strip.axis,n),strip.axis,
			     16,strip.dots*16,strip.corner ? "1" : "0.25",repeats.c_str());
		}
	}
	for ( const PanelInstance &panel : panels )
	{
		const Object &obj = panel.object;
		if ( !InstanceAt(*obj.def,0,obj.origin,panel.angles,obj.name) ) return false;
		Replacements(obj);
		End();
	}
	return true;
}

// ExportItemsToVMF (0x95280) joins contiguous Y runs at each
// surface height. CreateGooTrigger (0x61ac0) truncates the offsets
// 0.4*128 and 0.8*128 before subtracting them from the voxel top.
void Exporter::GooTriggers()
{
	if ( goo.surfaces.empty() ) return;
	const Sides trigger = Uniform("TOOLS/TOOLSTRIGGER");
	const Cell size = grid.Size();
	for ( int z = 0; z < size.z; ++z )
		for ( int x = 0; x < size.x; ++x )
			for ( int y = 0; y < size.y; ++y )
			{
				if ( !goo.Surface({x,y,z}) ) continue;
				const Cell low = Times({x,y,z},Scale);
				while ( goo.Surface({x,y+1,z}) ) ++y;
				const Cell end = Times({x,y,z},Scale);
				const string origin = VectorText(low+Cell(64,64,64));
				Entity("trigger_hurt");
				Key("origin",origin);
				Key("damage","1000");
				Key("damagecap","1000");
				Key("damagemodel","0");
				Key("damagetype","262144");
				Key("nodmgforce","0");
				Key("spawnflags","4097");
				Key("StartDisabled","0");
				Brush(low,end+Cell(128,128,77),trigger);
				End();
				Entity("trigger_multiple");
				Key("origin",origin);
				Key("spawnflags","4104");
				Key("StartDisabled","0");
				Key("wait","0.1");
				Begin("connections");
				Key("OnStartTouch","!activator\x1bSilentDissolve\x1b\x1b" "0\x1b-1");
				Key("OnStartTouch","!activator\x1bKill\x1b\x1b" "0.1\x1b-1");
				End();
				Brush(low,end+Cell(128,128,26),trigger);
				End();
				if ( failed ) return;
			}
}

bool Exporter::InstanceHeader( const Definition &def, size_t index, const string &name )
{
	if ( index >= def.instances.size() || def.instances[index].name.empty() )
		return false;
	if ( counting )
	{
		const Instance &instance = def.instances[index];
		entities += instance.entities;
		brushes += instance.brushes;
		sides += instance.sides;
		return true;
	}
	Entity("func_instance",name);
	Key("file",def.instances[index].name);
	return true;
}

bool Exporter::InstanceAt( const Definition &def, size_t index, Cell origin, Cell angles, const string &name )
{
	if ( !InstanceHeader(def,index,name) ) return false;
	if ( counting ) return true;
	Key("origin",VectorText(origin));
	Key("angles",VectorText(angles));
	return true;
}

bool Exporter::Elevators( const Definition &def )
{
	// VMFInstanceElevators (ELF 0xd8bf0 and 0xd8980) appends the
	// fixed key blocks at 0x1fae54–0x1fafb7 directly to each header.
	const size_t count = def.instances.size();
	if ( count < (coop ? 2u : 3u) ) return false;
	if ( !coop )
	{
		if ( !InstanceHeader(def,count-3,"") ) return false;
		Key("fixup_style","0");
		Key("origin","-2000 2000 0");
		Key("replace01",playerStart);
		End();
	}
	if ( !InstanceHeader(def,count-2,"") ) return false;
	Key("fixup_style","0");
	Key("origin","-2000 -2000 0");
	End();
	if ( !InstanceHeader(def,count-1,"") ) return false;
	Key("fixup_style","0");
	Key("replace01","$arrival_video ???");
	Key("replace02","$departure_video ???");
	Key("origin",coop ? "-3000 -3000 0" : "-2500 -2500 0");
	End();
	return true;
}

// GetCenterOnPlane (ELF 0x115ee0) returns the center of the mounting face.
Cell MountingPoint( const Item &item )
{
	return Times(item.pos,Scale) + Cell(64,64,64) + Times(Basis(item.angles).z,-Scale/2);
}

struct PaintTrajectory
{
	Cell nozzle, target;
	char speed[32];

	bool Compute( const Object &dropper, bool bomb )
	{
		if ( !dropper.target ) return false;
		nozzle = MountingPoint(*dropper.item) + Times(Basis(dropper.item->angles).z,48);
		target = MountingPoint(*dropper.target->item);
		Cell delta = target + Times(nozzle,-1);
		if ( delta.z >= 0 ) return false;

		// RecomputeBlobSpeed (0xdf600) uses horizontal distance. GetBombSpeed
		// (0xdec10) uses the full displacement and half the acceleration.
		float time = std::sqrt(delta.z * (-2.0f / (bomb ? 300.0f : 600.0f)));
		int squared = delta.x*delta.x + delta.y*delta.y;
		if ( bomb ) squared += delta.z*delta.z;
		V_snprintf(speed,sizeof(speed),"%g",std::sqrt(float(squared))/time);
		return true;
	}
};

// CItemPaintDropper::OnPreExport (ELF 0xde990, Mach-O 0xc1fc0)
// creates one temporary placement helper per dispenser after lights and
// indicators. Use the splat's mounting cell and angles even for wall shots.
bool Exporter::PaintHelpers()
{
	if ( !paint ) return true;
	const auto def = catalog.find("ITEM_PLACEMENT_HELPER");
	size_t next = objects.size()+lights.size()+indicators.size()+panels.size();
	for ( const Object &obj : objects )
	{
		if ( !obj.def || obj.def->type != "ITEM_DROPPER_PAINT" ) continue;
		if ( !obj.target || def == catalog.end() ) return false;
		const Item &splat = *obj.target->item;
		Object helper;
		helper.def = &def->second;
		helper.values = helper.def->defaults;
		const Cell origin = Times(splat.pos,Scale)+helper.def->offset;
		if ( !InstanceAt(*helper.def,0,origin,splat.angles,helper.def->targetName+to_string(next++)) )
			return false;
		Replacements(helper);
		End();
	}
	return true;
}

bool Exporter::PaintBomb( const Object &obj )
{
	// Vertical bombs fall freely. Wall dispensers use a 32-unit trigger
	// extending from the nozzle in the launch direction (ELF 0xded80).
	const Cell normal = Basis(obj.item->angles).z;
	if ( normal.z ) return true;
	PaintTrajectory path;
	if ( !path.Compute(obj,true) ) return false;
	Entity("info_target",obj.name+"-target");
	Key("origin",VectorText(path.target));
	End();
	Entity("trigger_catapult",obj.name+"-catapult");
	Key("origin",VectorText(path.nozzle));
	Key("spawnflags","4105");
	Key("StartDisabled","0");
	Key("Visible","0");
	Key("launchTarget",obj.name+"-target");
	Key("physicsSpeed",path.speed);
	Key("playerSpeed",path.speed);
	Cell center = path.nozzle + Times(normal,16);
	Brush(center+Cell(-16,-16,-16),center+Cell(16,16,16),Uniform("tools/toolstrigger"));
	End();
	return true;
}

void Exporter::Replacements( const Object &obj )
{
	std::map<int,string> replacements;
	for ( const auto &pair : obj.def->variables )
	{
		auto index = obj.def->indices.find(pair.first);
		if ( index == obj.def->indices.end() || index->second <= 0 ) continue;
		string value = Field(obj.values,pair.first);
		// The Franken cube uses palette slot 4 and instance type 6.
		// The conversion is local to export (ELF 0xd6ec0).
		if ( obj.def->type == "ITEM_DROPPER_CUBE" && pair.second == "cube_type" )
		{
			if ( value == "4" ) value = "6";
			else if ( value.size() != 1 || value[0] < '0' || value[0] > '3' ) value = "0";
		}
		if ( pair.second == "connectioncount" ) value = to_string(obj.standard);
		if ( pair.second == "connectioncount_polarity" ) value = to_string(obj.polarity);
		if ( pair.second == "disable_autodrop" || pair.second == "disable_autorespawn" )
			value = value == "0" ? "1" : "0";
		if ( !value.empty() && !pair.second.empty() )
			replacements[index->second] = "$" + pair.second + " " + value;
	}
	if ( obj.def->type == "ITEM_DROPPER_PAINT" )
	{
		// CItemPaintDropper::Export, ELF 0xdfa40. Bombs have a separate
		// instance without the continuous stream controls.
		const string flow = Field(obj.values,"ITEM_PROPERTY_PAINT_FLOW_TYPE","1");
		if ( flow.size() != 1 || flow[0] < '0' || flow[0] > '4' )
		{
			failed = true;
			return;
		}
		int rate = flow[0]-'0';
		if ( rate < 4 )
		{
			PaintTrajectory path;
			if ( !path.Compute(obj,false) )
			{
				failed = true;
				return;
			}
			replacements[4] = string("$max_blob_speed ") + path.speed;
			static const int blobs[] = {5,10,20,1}, sound[] = {2,2,3,1};
			replacements[5] = Field(obj.values,"ITEM_PROPERTY_ALLOW_STREAK_PAINT") == "1"
				? "$streak_time 0.35" : "$streak_time 0";
			replacements[6] = "$blobs_per_second " + to_string(blobs[rate]);
			replacements[7] = rate == 3 ? "$spread_angle 0" : "$spread_angle 8";
			replacements[8] = rate == 3 ? "$render_mode 1" : "$render_mode 0";
			replacements[9] = "$ambient_sound " + to_string(sound[rate]);
			replacements[10] = rate == 3 ? "$angled_blobs_per_second 0" : "$angled_blobs_per_second 3";
		}
	}
	for ( const auto &pair : replacements )
		Key((pair.first < 10 ? "replace0" : "replace") + to_string(pair.first),pair.second);
}

// Gratings and laser fields use the same non-solid func_brush keys
// (ELF 0xc8df8, Mach-O CItemBarrierHazard::CreateLaserFieldEntities).
void Exporter::BarrierBrushKeys( Cell origin )
{
	Key("origin",VectorText(origin));
	Key("disablereceiveshadows","0");
	Key("disableshadows","0");
	Key("InputFilter","0");
	Key("invert_exclusion","0");
	Key("renderamt","255");
	Key("rendercolor","255 255 255");
	Key("renderfx","14");
	Key("rendermode","0");
	Key("solidbsp","0");
	Key("Solidity","1");
	Key("spawnflags","2");
	Key("StartDisabled","0");
	Key("vrad_brush_cast_shadows","0");
}

bool Exporter::BarrierTiles( const Object &obj )
{
	// Export (ELF 0xc04d0) emits the clips for an entire anchor
	// before ExportSurfaceBrushes visits the same cells in XYZ order.
	const Item &item = *obj.item;
	const Cell normal = Basis(item.angles).x;
	const int axis = normal.x ? 0 : normal.y ? 1 : 2;
	const bool grate = obj.pane->grate;
	for ( Cell p : obj.pane->tiles )
	{
		if ( grid.Solid(p) ) continue;
		if ( !InstanceAt(*obj.def,0,Times(p,Scale)+obj.def->offset,item.angles,obj.name) ) return false;
		Replacements(obj);
		End();
	}

	// The grating shares the rounded anchor origin, 0.95 voxels
	// forward of its center (ELF 0xbfd00). The brush itself is
	// positioned independently in each cell, 63 units behind center.
	const Cell half(64,64,64);
	const Cell anchor = Times(item.pos,Scale)+half+Times(normal,122);
	Sides walls = Uniform(NoDraw);
	// Grating alignment 4 uses the unrotated world axes at scale 0.25.
	walls[axis] = walls[axis+3] = grate ? Side(0,"metal/metalgrate018") :
		Side(0,"glass/glasswindow007a_less_shiny",Side::Glass);
	for ( Cell p : obj.pane->tiles )
	{
		if ( barriers.At(p,normal) != obj.pane ) continue;
		Entity(grate ? "func_brush" : "func_detail");
		if ( grate ) BarrierBrushKeys(anchor);
		// 128 x 128 x 0.5. Keep exact quarter-unit planes until serialization.
		const Cell center = Times(Times(p,Scale)+half+Times(normal,-63),4);
		const Cell radius = Cell(256,256,256)+Times(Grid::Normal(axis),255);
		Brush(center+Times(radius,-1),center+radius,walls,-1,true);
		End();
	}
	return true;
}

// CItemBarrierAnchor::ExportFrame (ELF 0xc0ee0, Mach-O 0x97980).
// The frame belongs to the perimeter of the joined panes. Perpendicular
// panes share their corner pieces even when they use different materials.
bool Exporter::BarrierFrames( const Object &obj )
{
	const Basis basis(obj.item->angles);
	const Cell normal = basis.x, back = Times(normal,-1);

	// Double the coordinates so that even dimensions have an exact midpoint.
	const Cell center = obj.pane->tiles.front() + obj.pane->tiles.back();
	auto distance = [&](Cell p) {
		const Cell d = center + Times(p,-2);
		return d.x*d.x + d.y*d.y + d.z*d.z;
	};
	Cell light = obj.item->pos;
	for ( Cell p : obj.pane->tiles )
	{
		if ( grid.Solid(p) ) continue;
		if ( distance(p) < distance(light) ) light = p;
		if ( barriers.At(p,normal) != obj.pane ) continue;
		PaneCell &cell = paneCells[{{p.x,p.y,p.z}}];
		const Cell origin = Times(p,Scale) + obj.def->offset;
		Cell direction = basis.z;
		for ( int i = 0; i < 4; ++i, direction = Cross(normal,direction) )
		{
			bool &emitted = cell.Edge(direction,back);
			if ( emitted ) continue;
			const Cell right = Cross(normal,direction), left = Times(right,-1);
			const Cell opposite = Times(direction,-1);
			auto occupied = [&](Cell side) {
				return cell.Edge(direction,side) || cell.Edge(back,side);
			};
			auto emit = [&](int slot) {
				if ( !InstanceAt(*obj.def,slot,origin,Barrier::EdgeAngles(direction,normal),obj.name) )
					return false;
				End();
				return true;
			};
			if ( !barriers.NeedsBorder(*obj.pane,p,direction) )
			{
				// An interior seam needs only the convex cap where it
				// meets a solid diagonal. The right cap takes priority.
				if ( !occupied(right) && barriers.Continues(*obj.pane,p+right) && grid.Solid(p+direction+right) )
				{
					if ( !emit(8) ) return false;
				}
				else if ( !occupied(left) && barriers.Continues(*obj.pane,p+left) && grid.Solid(p+direction+left) )
				{
					if ( !emit(4) ) return false;
				}
				continue;
			}

			// Each exposed edge has two halves. A previously placed
			// corner consumes four units from the corresponding half.
			auto half = [&](Cell side, int corner) {
				if ( occupied(side) ) return corner+2;
				if ( !barriers.Continues(*obj.pane,p+side) || barriers.At(p,Times(side,-1)) ) return corner;
				if ( barriers.At(p+side,opposite) && barriers.At(p+normal,opposite) &&
				     grid.Solid(p+side+normal) ) return corner;
				return corner+1;
			};
			if ( !emit(half(left,1)) || !emit(half(right,5)) ) return false;
			emitted = true;
		}
	}

	// Stock frame props refer to "lighting" inside the named instance.
	// Place a shared sample just inside the pane (ELF 0xc1c18–0xc1e70).
	Entity("info_lighting",obj.name+"-lighting");
	auto component = [](int coordinate, int axis) {
		return (coordinate + 0.5f - 0.45f*axis)*Scale;
	};
	char position[96];
	V_snprintf(position,sizeof(position),"%g %g %g",component(light.x,normal.x),
	           component(light.y,normal.y),component(light.z,normal.z));
	Key("origin",position);
	End();
	return true;
}

bool Exporter::Hazard( const Object &obj, const HazardLine &line )
{
	// Both model relays and the field brush listen to the base instance.
	// The laser version shares its targetname across the damage and visible
	// brushes so Enable and Disable always affect both (ELF 0xc8a20).
	const int type = HazardType(obj.values);
	const Cell angles = obj.item->angles;
	const Basis basis(angles);
	const int length = line.Length();
	const Cell start = obj.origin + Times(basis.Apply({0,line.y,line.first}),Scale);
	const Cell end = start + Times(basis.z,(length-1)*Scale);
	Cell reversed(angles.x,angles.y,angles.z%360+180);
	for ( int i = 0; i < 2; ++i )
	{
		if ( !InstanceAt(*obj.def,1,i ? end : start,i ? reversed : angles,obj.HazardModelName(i != 0)) )
			return false;
		Key("replace01",type ? "$skin 2" : "$skin 0");
		End();
	}
	// CreateHazardModel (ELF 0xc932a) selects skin 2 for any nonzero
	// type. CreateHazardEntities (0xc9188) only emits fields for 0 and 1.
	if ( type != 0 && type != 1 ) return true;
	const Cell center = start + Times(basis.z,(length-1)*64);
	const int normal = basis.x.x ? 0 : basis.x.y ? 1 : 2;
	const int edge = basis.y.x ? 0 : basis.y.y ? 1 : 2;
	const int span = 3-normal-edge;
	const string name = obj.name+"_brush";
	if ( type == 1 )
	{
		Entity("trigger_hurt",name);
		Key("origin",VectorText(center));
		Key("damage","500");
		Key("damagecap","500");
		Key("damagemodel","0");
		Key("damagetype","256");
		Key("nodmgforce","1");
		Key("spawnflags","1");
		Key("StartDisabled","0");
		const Cell extent = Magnitude(basis.Apply(Cell(1,64,length*64)));
		Brush(center+Times(extent,-1),center+extent,Uniform("tools/toolstrigger"));
		End();
		Entity("func_brush",name);
		BarrierBrushKeys(center);
		// GenerateLaserFieldSolid (ELF 0x63200) hides the four thin sides.
		Sides walls = Uniform(NoDraw);
		walls[normal] = walls[normal+3] = Side(0,"effects/laserplane",Side::LaserField,span);
		Brush(center+Times(extent,-1),center+extent,walls);
	}
	else
	{
		Entity("trigger_portal_cleanser",name);
		Key("origin",VectorText(center));
		Key("drawinfastreflection","0");
		Key("spawnflags","4105");
		Key("StartDisabled","0");
		Key("UseScanline","1");
		Key("Visible","1");
		// GenerateFizzlerSolid (ELF 0x62ce0, Mach-O 0xcd20) uses the
		// same texture on both broad faces and the center on the seams.
		const char *middle = "EFFECTS/FIZZLER_CENTER";
		auto segment = [&]( Cell pos, int halfLength, const char *material ) {
			Sides walls = Uniform(NoDraw);
			walls[normal] = walls[normal+3] = Side(0,material,Side::Fizzler,span);
			walls[edge].material = walls[edge+3].material = middle;
			const Cell extent = Magnitude(basis.Apply(Cell(1,64,halfLength)));
			Brush(pos+Times(extent,-1),pos+extent,walls);
		};
		// CreateFizzlerEntities (ELF 0xc82a7) reserves 64 map units
		// for each emitter end, regardless of the total distance.
		if ( length == 1 )
			segment(center,64,"EFFECTS/FIZZLER");
		else
		{
			// NormalSurface (0x1158d0) swaps end textures for +Z, -X, -Y.
			const bool swap = basis.z.z > 0 || basis.z.x < 0 || basis.z.y < 0;
			const char *left = "EFFECTS/FIZZLER_L", *right = "EFFECTS/FIZZLER_R";
			segment(start+Times(basis.z,-32),32,swap ? right : left);
			segment(center,(length-1)*64,middle);
			segment(end+Times(basis.z,32),32,swap ? left : right);
		}
	}
	End();
	return !failed;
}

void Exporter::Catapult( const Object &obj )
{
	const Basis basis(obj.item->angles);
	// CItemCatapult::Export (ELF 0xd24d0, Mach-O 0xab45c). Short
	// vertical launches stop below the helper and need a point target.
	const Cell mount = MountingPoint(*obj.item);
	const float height = obj.item->catapultHeight * Scale;
	const bool upright = VerticalLaunch(*obj.item) && basis.z.z == 1;
	const bool ceiling = basis.z.z == -1;
	const bool useHelper = ceiling || (upright && height >= 56);
	const string helperName = obj.name + "-helperTrigger";
	const string targetName = obj.name + "-target";
	if ( !upright || !useHelper )
	{
		Entity("info_target",targetName);
		if ( upright )
		{
			char origin[96];
			V_snprintf(origin,sizeof(origin),"%g %g %g",double(mount.x),double(mount.y),mount.z+height);
			Key("origin",origin);
		}
		else
			Key("origin",VectorText(MountingPoint(*obj.target->item)));
		End();
	}
	// The two trigger speeds are evaluated independently (ELF 0xd0fb8,
	// 0xd100d, 0xd1a90 and 0xd1ade), including for reloaded chambers.
	auto speed = [&]( LaunchBody body ) {
		char value[48];
		V_snprintf(value,sizeof(value),"%g",CatapultSpeed(*obj.item,*obj.target->item,obj.item->catapultHeight,body));
		return string(value);
	};
	const string physics = speed(LaunchBody::Physics);
	const string player = speed(LaunchBody::Player);
	auto trigger = [&]( bool helper ) {
		const Cell origin = mount + Times(basis.z,helper ? 56 : 4);
		Entity("trigger_catapult",helper ? helperName : obj.name+"-trigger");
		Key("origin",VectorText(origin));
		Key("spawnflags","4105");
		Key("StartDisabled",helper ? "1" : "0");
		Key("Visible","0");
		Key("physicsSpeed",physics);
		Key("playerSpeed",player);
		if ( helper )
			Key("useExactVelocity",ceiling ? "1" : "0");
		if ( helper && !ceiling )
		{
			// VectorAngles(normal, forward) for an upward-facing plate.
			const int yaw = basis.x.y ? -90*basis.x.y : (basis.x.x > 0 ? 180 : 0);
			Key("launchDirection",VectorText(Cell(-90,yaw,0)));
		}
		else
		{
			Key("launchTarget",!helper && useHelper ? helperName : targetName);
			Key("AirCtrlSupressionTime","0");
		}
		Begin("connections");
		if ( helper )
			Key("OnCatapulted",helperName+"\x1b" "Disable\x1b\x1b" "0\x1b-1");
		else
		{
			Key("OnCatapulted",obj.name+"\x1binstance:animate_" + (useHelper ? "straightup" : "angled") +
			    "_relay;Trigger\x1b\x1b" "0\x1b-1");
			if ( useHelper )
				Key("OnCatapulted",helperName+"\x1b" "Enable\x1b\x1b" "0\x1b-1");
		}
		End();
		// GenerateInvisibleTriggerSolid offsets the top face by half
		// the depth. ComputePlanePoints (Mach-O 0x8d060) applies width
		// across the plate and length along its forward axis.
		const Cell extent = Magnitude(basis.Apply(Cell(24,8,4)));
		Brush(origin+Times(extent,-1),origin+extent,Uniform("tools/toolstrigger"));
		End();
	};
	if ( useHelper ) trigger(true);
	trigger(false);
}

void Exporter::Sign( const string &name, const string &material, const string &sideIDs, Cell pos,
                     Cell normal, Cell u, Cell v, int width, int height,
                     const char *endU, const char *startV )
{
	++overlays;
	Entity("info_overlay",name);
	Key("material",material);
	Key("origin",VectorText(pos));
	Key("BasisOrigin",VectorText(pos));
	Key("BasisNormal",VectorText(normal));
	Key("BasisU",VectorText(u));
	Key("BasisV",VectorText(v));
	// VMFOverlay (ELF 0xf007c, Mach-O 0xe0b79) uses the U axis as
	// forward and the surface normal as up, including vertical arrows.
	QAngle angles;
	VectorAngles(Vector(u.x,u.y,u.z),Vector(normal.x,normal.y,normal.z),angles);
	Key("angles",VectorText({int(std::round(angles.x)),int(std::round(angles.y)),int(std::round(angles.z))}));
	Key("StartU","0");
	Key("EndU",endU);
	Key("StartV",startV);
	Key("EndV","0");
	Key("sides",sideIDs);
	Key("uv0",VectorText({-width/2,-height/2,0}));
	Key("uv1",VectorText({-width/2,height/2,0}));
	Key("uv2",VectorText({width/2,height/2,0}));
	Key("uv3",VectorText({width/2,-height/2,0}));
	End();
}

bool Exporter::Signs( const Object &obj )
{
	const Basis basis(obj.item->angles);
	for ( const Overlay &sign : obj.def->overlays )
	{
		const Cell pos = obj.origin + basis.Apply(sign.center + Cell(-64,-64,-64));
		const Basis rotation(Cell(0,sign.rotation,0));
		const Cell size = Magnitude(basis.Apply(rotation.Apply(sign.dimensions)));
		const Cell extent(size.x/2,size.y/2,size.z/2);
		const string ids = OverlaySides(obj.item->pos,FaceForNormal(basis.z),pos,extent);
		if ( ids.empty() ) return false;
		Sign("",sign.material,ids,pos,basis.z,basis.Apply(rotation.x),
		     basis.Apply(rotation.y),sign.dimensions.x,sign.dimensions.y);
	}
	return true;
}

void Exporter::ExitSigns( const Object &obj )
{
	auto pair = exitSigns.find(obj.index);
	if ( pair == exitSigns.end() ) return;
	for ( size_t i = 0; i < pair->second.size(); ++i )
	{
		const ConnectionSign &sign = pair->second[i];
		const string ids = OverlaySides(sign.cell,sign.face,sign.center,{16,16,16});
		if ( ids.empty() ) continue;
		const Cell normal = Times(Grid::Normal(sign.face),-1);
		Sign(i ? "exitdoor_arrow" : "exitdoor_stickman",sign.material,ids,
		     sign.center,normal,sign.axis,Cross(normal,sign.axis),32,32);
	}
}

bool Exporter::ExportItem( const Object &obj )
{
	const Item &item = *obj.item;
	const Definition &def = *obj.def;
	const string &type = def.type;
	if ( type == "ITEM_BARRIER" ) return BarrierTiles(obj);
	if ( type == "ITEM_GOO" ) return true;
	if ( type.find("_EXTENT") != string::npos || obj.hasDropper )
		return true;
	// CItemCatapultTarget::Export (ELF 0xd3db0, Mach-O 0xb1a40) skips
	// the bullseye and portal helper only when a vertical shot falls
	// short of the ceiling. This instance is distinct from info_target.
	if ( type == "ITEM_CATAPULT_TARGET" )
	{
		if ( !obj.target ) return false;
		const Item &plate = *obj.target->item;
		if ( VerticalLaunch(item) && Basis(item.angles).z.z == -1 &&
		     MountingPoint(item).z-MountingPoint(plate).z > plate.catapultHeight*Scale )
			return true;
	}
	if ( !obj.def->overlays.empty() && !Signs(obj) )
		return false;
	// The co-op entrance uses the ordinary slot-zero export (ELF
	// 0xdae20 -> 0x78600), then its two elevator instances. Only the
	// solo entrance and the exits add a spawn override and a frame.
	const bool entry = type == "ITEM_ENTRY_DOOR";
	const bool exit = type == "ITEM_EXIT_DOOR" || type == "ITEM_COOP_EXIT_DOOR";
	const bool white = Portalable(item.pos,Times(Basis(item.angles).z,-1));
	size_t index = 0;
	string selector;
	if ( entry || exit )
		selector = Field(obj.values,"DoorInstanceID",Field(obj.values,"ITEM_PROPERTY_DOOR_INSTANCE_ID","0"));
	else if ( type == "ITEM_BUTTON_FLOOR" || type == "ITEM_CUBE" )
		selector = Field(obj.values,def.subTypeProperty,"0");
	if ( !selector.empty() )
	{
		if ( selector.size() > 3 ) return false;
		for ( char digit : selector )
		{
			if ( digit < '0' || digit > '9' ) return false;
			index = index * 10 + digit - '0';
		}
	}
	if ( type == "ITEM_BUTTON_FLOOR" ) index = index*2 + !white;
	if ( type == "ITEM_DROPPER_PAINT" && Field(obj.values,"ITEM_PROPERTY_PAINT_FLOW_TYPE") == "4" )
		index = 1;
	if ( type == "ITEM_RAIL_PLATFORM" )
		index = Field(obj.values,"ITEM_PROPERTY_RAIL_OSCILLATE") == "1" ? 5 : 4;
	if ( !InstanceAt(def,index,obj.origin,item.angles,obj.name) )
		return false;
	if ( !obj.outputs.empty() )
	{
		Begin("connections");
		for ( const auto &output : obj.outputs )
			Key(output.first,output.second);
		End();
	}
	Replacements(obj);
	if ( entry || exit )
		Key(entry ? "replace01" : "replace03",playerStart);
	End();
	if ( type == "ITEM_COOP_ENTRY_DOOR" ) return Elevators(def);
	if ( type == "ITEM_DROPPER_PAINT" && index == 1 ) return PaintBomb(obj);
	if ( type == "ITEM_PANEL_ANGLED" )
	{
		const auto top = BuildAngledPanelBrush(item,obj.name,white);
		if ( top.side < 0 || top.side >= 6 ) return false;
		Entity("func_brush",top.name);
		Key("origin",VectorText(top.origin));
		for ( const auto &kv : top.properties ) Key(kv.first,kv.second);
		Sides walls = Uniform(NoDraw);
		walls[top.side].material = top.material;
		Brush(top.low,top.high,walls,top.side);
		End();
		Entity("logic_auto");
		Key("origin",VectorText(top.origin));
		Key("spawnflags","1");
		Begin("connections");
		Key("OnMapSpawn",top.onSpawn);
		End();
		End();
	}
	if ( type == "ITEM_BARRIER_HAZARD" )
	{
		for ( const HazardLine &line : obj.field )
			if ( !Hazard(obj,line) ) return false;
		return true;
	}
	if ( type == "ITEM_CATAPULT" )
	{
		if ( !obj.target ) return false;
		Catapult(obj);
	}
	if ( entry || exit )
	{
		const size_t corridors = def.DoorInstanceCount();
		if ( index >= corridors ) return false;
		if ( exit && !coop ) ExitSigns(obj);
		const size_t frame = corridors + !white;
		// VMFInstance (0xef990) places the frame at the voxel center,
		// independently of the corridor offset and local position.
		if ( !InstanceAt(def,frame,Times(item.pos,Scale)+Cell(64,64,64),item.angles,"") ) return false;
		End();
		if ( entry ) return Elevators(def);
	}
	if ( type == "ITEM_RAIL_PLATFORM" )
	{
		// CItemRailPlatform::Export (ELF 0xe83d0) walks in positive world
		// order even if the lift starts at the other end of the track.
		const Rail &rail = obj.rail;
		const Cell angles = rail.TrackAngles(item);
		const Cell step = rail.Step(item);
		const bool reverse = step.x+step.y+step.z < 0;
		for ( int i = 0; i <= rail.Length(); ++i )
		{
			const Cell p = rail.Position(item,reverse ? rail.Length()-i : i);
			const Cell origin = Times(p,Scale)+def.offset;
			// ELF 0xe86af, 0xe89dc and Mach-O 0xd3af0. Only the local
			// +X end of a nonempty rail can be sealed on all sides
			// except -forward, where the next track cell must be open.
			if ( rail.Length() && !rail.axis && i == (reverse ? 0 : rail.Length()) )
			{
				const Basis basis(item.angles);
				if ( grid.Solid(p+basis.x) && grid.Solid(p+basis.y) && grid.Solid(p+Times(basis.y,-1)) &&
				     grid.Solid(p+basis.z) && grid.Solid(p+Times(basis.z,-1)) )
				{
					if ( !InstanceAt(def,0,origin,item.angles,"") ) return false;
					End();
				}
			}
			size_t track = !rail.Length() ? 6 : i == 0 ? 1 : i == rail.Length() ? 3 : 2;
			if ( !InstanceAt(def,track,origin,angles,"") ) return false;
			End();
		}
	}
	if ( type == "ITEM_TBEAM" )
	{
		if ( !InstanceAt(def,1 + !white,obj.origin,item.angles,"") )
			return false;
		End();
	}
	return true;
}
}

bool ExportVMF( const Chamber &chamber, const Catalog &catalog, bool coop, bool startInElevator, std::string &out )
{
	return Exporter(chamber,catalog,coop,startInElevator).Write(out);
}

bool CountVMF( const Chamber &chamber, const Catalog &catalog, bool coop,
               int64_t &entities, int64_t &brushes, int64_t &sides, int64_t &overlays )
{
	Exporter exporter(chamber,catalog,coop,false);
	exporter.counting = true;
	string unused;
	if ( !exporter.Write(unused) ) return false;
	entities = exporter.entities;
	brushes = exporter.brushes;
	sides = exporter.sides;
	overlays = exporter.overlays;
	return true;
}
}
