#include "datamodel.h"
#include <sstream>
#include <utility>
#include "tier1/keyvalues.h"
#include "tier1/strtools.h"

namespace peti
{
namespace
{
// CEditorItemFactory::SetUpItemPropertyData (ELF 0x8dce0). Editor script
// names, P2C keys and instance variables are three independent namespaces.
struct Property
{
	const char *script, *puzzle, *variable, *loadDefault;
};
// The fourth field is used by ReadDataFromKeyValues (ELF 0x96c89,
// Mach-O 0x52343) when a defined property is absent from an older save.
// A new palette item instead uses DefaultValue from editoritems.txt.
const Property properties[] = {
	{ "ConnectionCount", "CONNECTION_COUNT", "connectioncount", "0" },
	{ "ConnectionCountPolarity", "CONNECTION_COUNT_POLARITY", "connectioncount_polarity", "0" },
	{ "ButtonType", "BUTTON_TYPE", nullptr, "0" },
	{ "AngledPanelType", "ANGLED_PANEL_TYPE", nullptr, "2" },
	{ "PaintType", "PAINT_TYPE", nullptr, "3" },
	{ "HazardType", "BARRIER_HAZARD_TYPE", nullptr, "0" },
	{ "CubeType", "CUBE_TYPE", "cube_type", "0" },
	{ "DropperEnabled", "DROPPER_ENABLED", nullptr, "1" },
	{ "AllowStreak", "ALLOW_STREAK_PAINT", nullptr, "1" },
	{ "ItemFallStraightDown", "DROPPER_FALL_STRAIGHT_DOWN", "item_fall_straight_down", "1" },
	{ "PaintFlowType", "PAINT_FLOW_TYPE", nullptr, "1" },
	{ "StartEnabled", "START_ENABLED", "start_enabled", "0" },
	{ "StartDeployed", "START_DEPLOYED", "start_deployed", "1" },
	{ "StartOpen", "START_OPEN", "start_open", "1" },
	{ "StartReversed", "START_REVERSED", "start_reversed", "0" },
	{ "AutoDrop", "AUTO_DROP_CUBE", "disable_autodrop", "0" },
	{ "AutoRespawn", "AUTO_RESPAWN_CUBE", "disable_autorespawn", "0" },
	{ "TimerDelay", "TIMER_DELAY", "timer_delay", "3" },
	{ "TimerSound", "TIMER_SOUND", "timer_sound", "0" },
	{ "CatapultSpeed", "CATAPULT_SPEED", "catapult_speed", "500" },
	{ "TargetName", "TARGET_NAME", "target_name", "0" },
	{ "Portalable", "PORTALABLE", nullptr, "0" },
	{ "IndicatorName", "INDICATOR_NAME", "indicator_name", "" },
	{ "AngledPanelAnimation", "ANGLED_PANEL_ANIMATION", "animation", "ramp_45_deg_open" },
	{ "BottomLevel", "PISTON_LIFT_BOTTOM_LEVEL", "bottom_level", "0" },
	{ "TopLevel", "PISTON_LIFT_TOP_LEVEL", "top_level", "1" },
	{ "StartUp", "PISTON_LIFT_START_UP", "start_up", "1" },
	{ "VerticalAlignment", "VERTICAL_ALIGNMENT", nullptr, "0" },
	{ "Oscillate", "RAIL_OSCILLATE", nullptr, "1" },
	{ "StartingPosition", "RAIL_STARTING_POSITION", "starting_position", "0" },
	{ "TravelDistance", "RAIL_TRAVEL_DISTANCE", "travel_distance", "0" },
	{ "Speed", "RAIL_SPEED", "speed", "100" },
	{ "TravelDirection", "RAIL_TRAVEL_DIRECTION", "travel_direction", "1" },
	{ "StartActive", "RAIL_START_ACTIVE", "start_active", "0" },
	{ "PaintExportType", "PAINT_EXPORT_TYPE", "paint_type", "4" },
	{ "IsTimer", "IS_PANEL_TIMER", "is_timer", "0" },
	{ "BarrierType", "BARRIER_TYPE", nullptr, "0" },
	{ "HelperRadius", "HELPER_RADIUS", "helper_radius", "64" },
	{ "UseHelperAngles", "USE_HELPER_ANGLES", "use_helper_angles", "0" },
	{ "ForcePlacement", "FORCE_PLACEMENT", "force_placement", "0" },
	{ "AutoTrigger", "PISTON_ALLOW_AUTO_TRIGGER", "allow_auto_trigger", "1" },
	{ "DoorInstanceID", "DOOR_INSTANCE_ID", "door_instance_id", "-1" },
	{ "CoopDoor", "DOOR_IS_COOP", nullptr, "0" },
	{ "StartLocked", "COOP_EXIT_STARTS_LOCKED", "start_locked", "0" },
};

bool ReadCell( KeyValues *kv, const char *name, Cell &value, int bound = 4096 )
{
	std::istringstream in( kv->GetString(name) );
	char extra;
	if ( !(in >> value.x >> value.y >> value.z) || in >> extra )
		return false;
	for ( int i = 0; i < 3; ++i )
		if ( value.Axis(i) < -bound || value.Axis(i) > bound )
			return false;
	return true;
}

void ReadFields( KeyValues *kv, Fields &fields )
{
	if ( kv )
	{
		FOR_EACH_VALUE( kv, field )
			fields[field->GetName()] = field->GetString();
	}
}

bool ReadEditor( KeyValues *kv, Definition &def )
{
	def.copyable = kv->GetBool( "Copyable", true );
	def.deletable = kv->GetBool( "Deletable", true );
	def.occupies = kv->GetBool( "OccupiesVoxel", true );
	def.pseudoHandle = kv->GetBool( "PseudoHandle" );
	def.anchorOnBarriers = kv->GetBool( "CanAnchorOnBarriers" );
	def.anchorOnGoo = kv->GetBool( "CanAnchorOnGoo" );
	def.invalidSurface = kv->GetString( "InvalidSurface" );
	def.movementHandle = kv->GetString( "MovementHandle", "HANDLE_NONE" );
	def.desiredFacing = kv->GetString( "DesiredFacing", "DESIRES_ANYTHING" );
	const char *selector = kv->GetString( "SubTypeProperty" );
	for ( const Property &p : properties )
		if ( !V_stricmp( p.script, selector ) )
			def.subTypeProperty = std::string("ITEM_PROPERTY_") + p.puzzle;
	if ( *selector && def.subTypeProperty.empty() )
		return false;
	FOR_EACH_TRUE_SUBKEY( kv, child )
	{
		if ( V_stricmp( child->GetName(), "SubType" ) )
			continue;
		SubType sub;
		sub.name = child->GetString( "Name" );
		FOR_EACH_TRUE_SUBKEY( child, model )
		{
			if ( !V_stricmp( model->GetName(), "Model" ) )
				sub.models.push_back( { model->GetString("ModelName","error.mdl"),
				                        model->GetString("TextureName","error.png") } );
		}
		if ( KeyValues *palette = child->FindKey("Palette") )
		{
			sub.image = palette->GetString( "Image" );
			sub.tooltip = palette->GetString( "Tooltip" );
			if ( !ReadCell( palette, "Position", sub.palette ) )
				return false;
		}
		ReadFields( child->FindKey("Sounds"), sub.sounds );
		ReadFields( kv->FindKey("Animations"), sub.animations );
		ReadFields( child->FindKey("Animations"), sub.animations );
		def.subtypes.push_back( std::move(sub) );
	}
	return true;
}

bool CollisionMask( const char *names, uint32_t &mask )
{
	static const char *const flags[] = {
		"COLLIDE_SOLID", "COLLIDE_PHYSICS", "COLLIDE_ANTLINES", "COLLIDE_FIZZLER",
		"COLLIDE_BRIDGE", "COLLIDE_GLASS", "COLLIDE_GRATING"
	};
	mask = *names ? 0u : UINT32_MAX;
	std::istringstream in(names);
	std::string name;
	while ( in >> name )
	{
		if ( name == "COLLIDE_EVERYTHING" )
			mask = UINT32_MAX;
		else if ( name != "COLLIDE_NOTHING" )
		{
			size_t i = 0;
			while ( i < ARRAYSIZE(flags) && name != flags[i] )
				++i;
			if ( i == ARRAYSIZE(flags) )
				return false;
			mask |= 1u << i;
		}
	}
	return true;
}

// The script describes a 4x4x4 subgrid. Normal without Pos denotes an
// entire face. Pos without Normal claims all six faces of a subcell.
bool ReadOccupied( KeyValues *kv, Definition &def )
{
	FOR_EACH_TRUE_SUBKEY( kv, block )
	{
		OccupiedVoxel voxel;
		if ( !ReadCell( block, "Pos", voxel.pos, Grid::MaxSize ) ||
		     !CollisionMask( block->GetString("CollideType"), voxel.type ) ||
		     !CollisionMask( block->GetString("CollideAgainst"), voxel.against ) )
			return false;
		FOR_EACH_TRUE_SUBKEY( block, entry )
		{
			if ( V_stricmp( entry->GetName(), "Surface" ) )
				continue;
			Cell n, pos;
			bool hasNormal = entry->FindKey("Normal") != nullptr;
			bool hasPos = entry->FindKey("Pos") != nullptr;
			if ( (hasNormal && !ReadCell( entry, "Normal", n, 1 )) ||
			     (hasPos && !ReadCell( entry, "Pos", pos, 3 )) || (!hasNormal && !hasPos) )
				return false;
			if ( (hasNormal && n.x*n.x + n.y*n.y + n.z*n.z != 1) ||
			     pos.x < 0 || pos.y < 0 || pos.z < 0 )
				return false;
			for ( int face = 0; face < 6; ++face )
			{
				Cell normal = Grid::Normal(face);
				if ( hasNormal && !(normal == n) )
					continue;
				if ( hasPos )
					voxel.surfaces.push_back( { normal, pos } );
				else
				{
					int layer = face < 3 ? 3 : 0;
					for ( int u = 0; u < 4; ++u )
						for ( int v = 0; v < 4; ++v )
						{
							Cell tile = normal.x ? Cell(layer,u,v) : normal.y ? Cell(u,layer,v) : Cell(u,v,layer);
							voxel.surfaces.push_back( { normal, tile } );
						}
				}
			}
		}
		// LoadItemData (ELF 0x97ebc, Mach-O 0x4df27 and 0x4e19c).
		if ( block->GetInt("Anchor",1) ) def.anchors.push_back(voxel.pos);
		def.occupied.push_back( std::move(voxel) );
	}
	return true;
}

bool ReadEmbedded( KeyValues *kv, Definition &def )
{
	FOR_EACH_TRUE_SUBKEY( kv, block )
	{
		Cell a,b;
		if ( !V_stricmp( block->GetName(), "Voxel" ) )
		{
			if ( !ReadCell( block, "Pos", a, Grid::MaxSize ) )
				return false;
			def.embedded.push_back(a);
		}
		else if ( !V_stricmp( block->GetName(), "Volume" ) )
		{
			if ( !ReadCell( block, "Pos1", a, Grid::MaxSize ) ||
			     !ReadCell( block, "Pos2", b, Grid::MaxSize ) )
				return false;
			if ( a.x > b.x ) std::swap(a.x,b.x);
			if ( a.y > b.y ) std::swap(a.y,b.y);
			if ( a.z > b.z ) std::swap(a.z,b.z);
			for ( int x = a.x; x <= b.x; ++x )
				for ( int y = a.y; y <= b.y; ++y )
					for ( int z = a.z; z <= b.z; ++z )
						def.embedded.push_back( Cell(x,y,z) );
		}
	}
	return true;
}

bool ReadExport( KeyValues *kv, Definition &def )
{
	def.targetName = kv->GetString( "TargetName" );
	if ( kv->FindKey("Offset") && !ReadCell( kv, "Offset", def.offset ) )
		return false;
	if ( KeyValues *instances = kv->FindKey("Instances") )
	{
		FOR_EACH_TRUE_SUBKEY( instances, entry )
		{
			size_t index;
			char extra;
			std::istringstream key( entry->GetName() );
			if ( !(key >> index) || key >> extra || index > 255 )
				return false;
			if ( index >= def.instances.size() )
				def.instances.resize(index+1);
			Instance &i = def.instances[index];
			if ( !i.name.empty() )
				return false;
			i.name = entry->GetString( "Name" );
			i.entities = entry->GetInt( "EntityCount" );
			i.brushes = entry->GetInt( "BrushCount" );
			i.sides = entry->GetInt( "BrushSideCount" );
			if ( i.name.empty() || i.entities < 0 || i.brushes < 0 || i.sides < 0 )
				return false;
		}
	}
	if ( KeyValues *occupied = kv->FindKey("OccupiedVoxels") )
		if ( !ReadOccupied(occupied, def) )
			return false;
	if ( KeyValues *embedded = kv->FindKey("EmbeddedVoxels") )
		if ( !ReadEmbedded(embedded, def) )
			return false;
	if ( KeyValues *faces = kv->FindKey("EmbedFace") )
	{
		FOR_EACH_TRUE_SUBKEY( faces, entry )
		{
			EmbedFace face;
			if ( !ReadCell(entry,"Center",face.center) || !ReadCell(entry,"Dimensions",face.dimensions) )
				return false;
			face.grid = entry->GetString("Grid");
			def.faces.push_back( std::move(face) );
		}
	}
	if ( KeyValues *points = kv->FindKey("ConnectionPoints") )
	{
		FOR_EACH_TRUE_SUBKEY( points, entry )
		{
			ConnectionPoint point;
			if ( !ReadCell(entry,"Dir",point.dir) || !ReadCell(entry,"Pos",point.pos) ||
			     !ReadCell(entry,"SignageOffset",point.signageOffset) )
				return false;
			point.priority = entry->GetInt("Priority");
			point.group = entry->GetInt("GroupID");
			def.points.push_back(point);
		}
	}
	FOR_EACH_TRUE_SUBKEY( kv, entry )
	{
		if ( !V_stricmp(entry->GetName(),"Overlay") )
		{
			Overlay overlay;
			if ( !ReadCell(entry,"Center",overlay.center) || !ReadCell(entry,"Dimensions",overlay.dimensions) )
				return false;
			overlay.material = entry->GetString("Material");
			overlay.rotation = entry->GetInt("Rotation");
			def.overlays.push_back( std::move(overlay) );
		}
	}
	if ( KeyValues *inputs = kv->FindKey("Inputs") )
	{
		FOR_EACH_TRUE_SUBKEY( inputs, channel )
			ReadFields( channel, def.inputs[channel->GetName()] );
	}
	if ( KeyValues *outputs = kv->FindKey("Outputs") )
	{
		FOR_EACH_TRUE_SUBKEY( outputs, channel )
			ReadFields( channel, def.outputs[channel->GetName()] );
	}
	return true;
}
}

// Save in item property enumeration order. The order in editoritems.txt
// is local to each definition and differs from the v14 file format.
void WriteItemProperties( KeyValues &out, const Fields &fields )
{
	for ( const Property &prop : properties )
	{
		auto field = fields.find(std::string("ITEM_PROPERTY_") + prop.puzzle);
		if ( field != fields.end() ) out.SetString(field->first.c_str(),field->second.c_str());
	}
	// Preserve additional fields from other editor versions. Extra data
	// follows the numbered properties in the save.
	for ( const auto &field : fields )
	{
		if ( field.first == "DoorInstanceID" || field.first == "Enabled" || field.first == "Facing" ) continue;
		if ( field.first == "EndHandle" && !V_strcmp(out.GetString("Type"),"ITEM_PISTON_PLATFORM_EXTENT") ) continue;
		if ( !out.FindKey(field.first.c_str()) ) out.SetString(field.first.c_str(),field.second.c_str());
	}
}

bool ParseCatalog( KeyValues &root, Catalog &catalog )
{
	if ( V_stricmp(root.GetName(),"ItemData") )
		return false;
	Catalog parsed;
	KeyValues *data = &root;
	FOR_EACH_TRUE_SUBKEY( data, item )
	{
		if ( V_stricmp(item->GetName(),"Item") )
			continue;
		Definition def;
		def.type = item->GetString( "Type" );
		def.itemClass = item->GetString( "ItemClass", "ItemBase" );
		if ( def.type.empty() || parsed.count(def.type) )
			return false;
		if ( KeyValues *editor = item->FindKey("Editor") )
			if ( !ReadEditor(editor,def) )
				return false;
		if ( KeyValues *props = item->FindKey("Properties") )
		{
			for ( const Property &p : properties )
			{
				if ( KeyValues *kv = props->FindKey(p.script) )
				{
					std::string key = std::string("ITEM_PROPERTY_") + p.puzzle;
					// The shipped Catapult TargetName misspells DefaultValue.
					// Use the same fallback as loading a missing v14 property.
					def.defaults[key] = kv->GetString("DefaultValue",p.loadDefault);
					def.loadDefaults[key] = p.loadDefault;
					def.indices[key] = kv->GetInt("Index");
					if ( p.variable )
						def.variables[key] = p.variable;
				}
			}
		}
		if ( KeyValues *exporting = item->FindKey("Exporting") )
			if ( !ReadExport(exporting,def) )
				return false;
		std::string type = def.type;
		parsed.emplace( type, std::move(def) );
	}
	if ( parsed.empty() )
		return false;
	catalog.swap(parsed);
	return true;
}
}
