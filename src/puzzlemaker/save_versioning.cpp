#include "save_versioning.h"
#include <cmath>
#include <cstdlib>
#include "interface.h"

namespace peti
{
static const int PuzzleAppID = 644;
static const char *const planes[] = { "Solid", "Portal0", "Portal1", "Portal2" };

static bool ParseCell( const char *text, Cell &p )
{
	int32_t coords[3];
	for ( int i = 0; i < 3; ++i )
	{
		char *end;
		int64_t n = strtoll( text, &end, 10 );
		if ( text == end || n < INT32_MIN || n > INT32_MAX )
			return false;
		coords[i] = int32_t(n);
		text = end;
	}
	p = Cell( coords[0], coords[1], coords[2] );
	return !*text;
}

static void SetCell( KeyValues &key, const char *name, Cell p )
{
	char value[48];
	V_snprintf( value, sizeof(value), "%d %d %d", p.x, p.y, p.z );
	key.SetString( name, value );
}

static void WriteGrid( KeyValues &root, const Grid &grid )
{
	Cell size = grid.Size();
	SetCell( root, "ChamberSize", size );
	KeyValues *voxels = root.FindKey( "Voxels", true );
	for ( int channel = 0; channel < 4; ++channel )
	{
		KeyValues *plane = voxels->FindKey( planes[channel], true );
		for ( int z = 0; z <= size.z; ++z )
		{
			char key[16];
			V_snprintf( key, sizeof(key), "Z%d", z );
			KeyValues *slice = plane->FindKey( key, true );
			for ( int y = size.y; y >= 0; --y )
			{
				V_snprintf( key, sizeof(key), "Y%d", y );
				// The sentinel prevents numeric conversion by KeyValues.
				std::string bits("f");
				for ( int x = 0; x <= size.x; ++x )
				{
					const Voxel &v = grid.At( {x,y,z} );
					bits += (channel ? v.portal[channel-1] : v.solid) ? '1' : '0';
				}
				slice->SetString( key, bits.c_str() );
			}
		}
	}
}

static bool ReadGrid( KeyValues &root, Grid &grid )
{
	Cell size;
	if ( !ParseCell(root.GetString("ChamberSize"), size) || !grid.Resize(size) )
		return false;
	for ( int channel = 0; channel < 4; ++channel )
		for ( int z = 0; z <= size.z; ++z )
			for ( int y = size.y; y >= 0; --y )
			{
				char key[64];
				V_snprintf( key, sizeof(key), "Voxels/%s/Z%d/Y%d", planes[channel], z, y );
				const char *bits = root.GetString(key);
				if ( *bits != 'f' || V_strlen(bits) != size.x+2 )
					return false;
				for ( int x = 0; x <= size.x; ++x )
				{
					Voxel &v = grid.At( {x,y,z} );
					if ( bits[x+1] != '0' && bits[x+1] != '1' )
						return false;
					(channel ? v.portal[channel-1] : v.solid) = bits[x+1] == '1';
				}
			}
	return true;
}

static KeyValues *Append( KeyValues *parent, const char *name )
{
	KeyValues *child = new KeyValues(name);
	parent->AddSubKey(child);
	return child;
}

static bool ConvertVoxels( KeyValues &root )
{
	Cell size;
	Grid grid;
	KeyValues *old = root.FindKey("Voxels");
	if ( !old || !ParseCell(root.GetString("ChamberSize"), size) || !grid.Resize(size) )
		return false;
	for ( int z = 0; z <= size.z; ++z )
		for ( int y = 0; y <= size.y; ++y )
			for ( int x = 0; x <= size.x; ++x )
			{
				Voxel &v = grid.At({x,y,z});
				v.solid = v.portal[0] = v.portal[1] = v.portal[2] = false;
			}
	for ( KeyValues *k = old->GetFirstTrueSubKey(); k; k = k->GetNextTrueSubKey() )
	{
		if ( V_strcmp(k->GetName(), "Voxel") )
			continue;
		Cell p;
		if ( !ParseCell(k->GetString("Position"), p) )
			return false;
		for ( int i = 0; i < 3; ++i )
			if ( p.Axis(i) < 0 || p.Axis(i) > size.Axis(i) )
				return false;
		Voxel &v = grid.At(p);
		v.solid = k->GetBool("Solid");
		for ( int i = 0; i < 3; ++i )
			v.portal[i] = k->GetBool(planes[i+1]);
	}
	root.RemoveSubKey(old);
	old->deleteThis();
	WriteGrid(root, grid);
	return true;
}

static bool AddCoopDoors( KeyValues &root )
{
	KeyValues *items = root.FindKey("Items");
	if ( !items )
		return false;
	int indices[] = { -1,-1 };
	int last = -1;
	for ( KeyValues *k = items->GetFirstTrueSubKey(); k; k = k->GetNextTrueSubKey() )
	{
		if ( V_strcmp(k->GetName(),"Item") ) continue;
		int index = k->GetInt("Index",-1);
		if ( index > last )
			last = index;
		if ( !V_stricmp(k->GetString("Type"),"ITEM_ENTRY_DOOR") ) indices[0] = index;
		if ( !V_stricmp(k->GetString("Type"),"ITEM_EXIT_DOOR") ) indices[1] = index;
	}
	if ( indices[0] < 0 || indices[1] < 0 || last > INT32_MAX-2 )
		return false;
	for ( int i = 0; i < 2; ++i )
	{
		KeyValues *item = Append(items,"Item");
		item->SetInt("Index",++last);
		item->SetString("Type",i ? "ITEM_COOP_EXIT_DOOR" : "ITEM_COOP_ENTRY_DOOR");
		item->SetInt("Deletable",0);
		for ( const char *key : { "VoxelPos", "LocalPos", "Angles", "Facing" } )
			item->SetString(key,"0 0 0");
		item->SetInt("ITEM_PROPERTY_CONNECTION_COUNT",0);
		item->SetInt("ITEM_PROPERTY_START_OPEN",1);
		item->SetInt("DoorInstanceID",0);
		item->SetInt("Enabled",0);
		KeyValues *link = Append(root.FindKey("Connections",true),"Connection");
		link->SetInt("Sender",indices[i]);
		link->SetInt("Receiver",last);
		link->SetString("Type","CONNECTION_BARRIER_ANCHOR_TO_EXTENT");
	}
	return true;
}

static void RenameItems( KeyValues &root, int version )
{
	KeyValues *items = root.FindKey("Items");
	for ( KeyValues *k = items ? items->GetFirstTrueSubKey() : nullptr; k; k = k->GetNextTrueSubKey() )
	{
		if ( V_strcmp(k->GetName(),"Item") ) continue;
		std::string type = k->GetString("Type");
		if ( version == 11 )
		{
			if ( type == "ITEM_GLASS" ) k->SetString("Type","ITEM_BARRIER");
			continue;
		}
		if ( type == "ITEM_BUTTON_WEIGHTED" || type == "ITEM_BUTTON_CUBE" || type == "ITEM_BUTTON_SPHERE" )
			k->SetString("Type","ITEM_BUTTON_FLOOR");
		else if ( type == "ITEM_CUBE_WEIGHTED" || type == "ITEM_CUBE_COMPANION" || type == "ITEM_CUBE_SPHERE" || type == "ITEM_CUBE_REFLECTOR" )
			k->SetString("Type","ITEM_CUBE");
		else if ( type == "ITEM_PAINT_BOUNCE" || type == "ITEM_PAINT_SPEED" || type == "ITEM_PAINT_PORTAL" || type == "ITEM_PAINT_WATER" )
			k->SetString("Type","ITEM_PAINT_SPLAT");
	}
}

bool Upgrade( KeyValues &root, const PuzzleVersionWriter &write )
{
	int version = root.GetInt("Version");
	if ( version < 9 || version > SAVE_FILE_VERSION_NUMBER || root.GetInt("AppID") != PuzzleAppID )
		return false;
	if ( version == SAVE_FILE_VERSION_NUMBER ) return true;

	// UpdateSaveFileVersionInternal (ELF 0x114475, Mach-O 0x10dbb5)
	// saves the input to each step before dispatching by version number.
	KeyValues::AutoDelete staged(root.MakeCopy());
	staged->UsesEscapeSequences(true);
	while ( version < SAVE_FILE_VERSION_NUMBER )
	{
		if ( write && !write(*staged) ) return false;
		switch ( version )
		{
		case 9:
		case 11:
			RenameItems(*staged,version);
			break;
		case 10:
			if ( KeyValues *k = staged->FindKey("TimeStamp") ) k->SetName("Timestamp_Created");
			if ( KeyValues *k = staged->FindKey("UGCHandle") ) k->SetName("FileID");
			break;
		case 12:
			if ( !ConvertVoxels(*staged) ) return false;
			break;
		case 13:
			if ( !AddCoopDoors(*staged) ) return false;
			break;
		default:
			return false;
		}
		staged->SetInt("Version",++version);
	}
	if ( write && !write(*staged) ) return false;
	root = *staged;
	root.UsesEscapeSequences(true);
	return true;
}

void WritePuzzle( KeyValues &root, const Chamber &c, const PuzzleFilesInfo_t &info, bool dirty )
{
	root.SetName("portal2_puzzle");
	root.UsesEscapeSequences(true);
	root.SetInt("AppID",PuzzleAppID);
	root.SetInt("Version",SAVE_FILE_VERSION_NUMBER);
	root.SetUint64("FileID",info.m_uFileID);
	root.SetUint64("Timestamp_Created",info.m_uTimeStamp_Created);
	root.SetUint64("Timestamp_Modified",info.m_uTimeStamp_Modified);
	root.SetFloat("CompileTime",c.compileTime);
	root.SetInt("Coop",info.m_bIsCoop);
	root.SetString("Title",info.m_strPuzzleTitle.Get());
	root.SetString("Description",info.m_strDescription.Get());
	root.SetInt("PreviewDirty",dirty);
	WriteGrid(root,c.grid);
	KeyValues *items = Append(&root,"Items");
	int index = 0;
	for ( const Item &item : c.items )
	{
		KeyValues *k = Append(items,"Item");
		k->SetInt("Index",index++);
		k->SetString("Type",item.type.c_str());
		k->SetInt("Deletable",item.deletable);
		SetCell(*k,"VoxelPos",item.pos);
		char vec[64];
		V_snprintf(vec,sizeof(vec),"%.9g %.9g %.9g",item.local[0],item.local[1],item.local[2]);
		k->SetString("LocalPos",vec);
		SetCell(*k,"Angles",item.angles);
		WriteItemProperties(*k,item.properties);
		auto facing = item.properties.find("Facing");
		k->SetString("Facing",facing == item.properties.end() ? "0 0 0" : facing->second.c_str());
		// SaveExtraData (Mach-O 0x332ad). The spelling is part of the P2C format.
		k->SetInt("ConnectionVisiblity",int32_t(item.visibility));
		// Piston extent SaveExtraData follows the base fields (ELF 0xe7010,
		// Mach-O 0xd08f0). The handle flag is an integer in the save.
		if ( item.type == "ITEM_PISTON_PLATFORM_EXTENT" )
		{
			auto end = item.properties.find("EndHandle");
			k->SetInt("EndHandle",end != item.properties.end() && std::atoi(end->second.c_str()) != 0);
		}
		if ( item.type == "ITEM_CATAPULT" ) k->SetFloat("CatapultHeight",item.catapultHeight);
		// SaveExtraData writes a float even though LoadExtraData reads an integer.
		// ELF 0xdad70 / 0xdad00, Mach-O 0xb6f20 / 0xb6ea0.
		auto id = item.properties.find("DoorInstanceID");
		if ( id != item.properties.end() ) k->SetFloat("DoorInstanceID",V_atof(id->second.c_str()));
		auto enabled = item.properties.find("Enabled");
		if ( enabled != item.properties.end() ) k->SetString("Enabled",enabled->second.c_str());
	}
	KeyValues *links = Append(&root,"Connections");
	for ( const Connection &link : c.connections )
	{
		KeyValues *k = Append(links,"Connection");
		k->SetInt("Sender",link.sender);
		k->SetInt("Receiver",link.receiver);
		k->SetString("Type",link.type.c_str());
	}
}

bool ReadPuzzle( KeyValues &root, Chamber &out, PuzzleFilesInfo_t &info, bool &dirty, const Catalog &catalog )
{
	Chamber c;
	if ( V_stricmp(root.GetName(),"portal2_puzzle") || !Upgrade(root) || !ReadGrid(root,c.grid) )
		return false;
	std::map<int,int> indices;
	KeyValues *items = root.FindKey("Items");
	if ( !items )
		return false;
	for ( KeyValues *k = items->GetFirstTrueSubKey(); k; k = k->GetNextTrueSubKey() )
	{
		if ( V_strcmp(k->GetName(),"Item") ) continue;
		int index = k->GetInt("Index",-1);
		Item item;
		item.type = k->GetString("Type");
		if ( item.type.empty() || index < 0 || !indices.emplace(index,int(c.items.size())).second ||
		     !ParseCell(k->GetString("VoxelPos"),item.pos) || !c.grid.Contains(item.pos) ||
		     !ParseCell(k->GetString("Angles"),item.angles) )
			return false;
		// ReadDataFromKeyValues creates the item before restoring saved
		// fields. Only properties defined for this type receive defaults.
		auto def = catalog.find(item.type);
		if ( def != catalog.end() )
		{
			item.properties = def->second.loadDefaults;
			item.InitializeDoor(def->second,true);
		}
		item.deletable = k->GetBool("Deletable",true) && (def == catalog.end() || def->second.deletable);
		int32_t visibility = k->GetInt("ConnectionVisiblity",0);
		if ( visibility < 0 || visibility > 2 ) return false;
		item.visibility = ConnectionVisibility(visibility);
		// LoadExtraData (ELF 0xe7050, Mach-O 0xd0940) tests GetInt against
		// zero, even when this is the second extent in connection order.
		const bool pistonExtent = item.type == "ITEM_PISTON_PLATFORM_EXTENT";
		if ( pistonExtent ) item.properties["EndHandle"] = k->GetInt("EndHandle",0) ? "1" : "0";
		// SaveExtraData / LoadExtraData (ELF 0xd3530 / 0xd3570).
		if ( item.type == "ITEM_CATAPULT" )
		{
			item.catapultHeight = k->GetFloat("CatapultHeight",3.0f);
			if ( !std::isfinite(item.catapultHeight) ) return false;
		}
		if ( sscanf(k->GetString("LocalPos","0 0 0"),"%f %f %f",&item.local[0],&item.local[1],&item.local[2]) != 3 )
			return false;
		for ( float f : item.local )
			if ( !std::isfinite(f) ) return false;
		for ( KeyValues *v = k->GetFirstValue(); v; v = v->GetNextValue() )
		{
			bool reserved = item.type == "ITEM_CATAPULT" && !V_stricmp(v->GetName(),"CatapultHeight");
			reserved |= pistonExtent && !V_stricmp(v->GetName(),"EndHandle");
			for ( const char *key : { "Index", "Type", "VoxelPos", "LocalPos", "Angles", "Deletable", "ConnectionVisiblity" } )
				reserved |= !V_stricmp(key,v->GetName());
			if ( !V_stricmp(v->GetName(),"DoorInstanceID") )
			{
				// Retail files store e.g. "6.000000". Normalize before selecting
				// the instance, retaining support for integer-only older files.
				const char *value = v->GetString();
				char *end;
				double id = std::strtod(value,&end);
				if ( end == value || *end || !std::isfinite(id) || id < -1 || id > 999 || std::floor(id) != id )
					return false;
				if ( id >= 0 ) item.properties["DoorInstanceID"] = std::to_string(int(id));
			}
			else if ( !V_stricmp(v->GetName(),"ITEM_PROPERTY_CATAPULT_SPEED") &&
			          v->GetDataType() == KeyValues::TYPE_FLOAT )
			{
				// AdjustCatapultWithHeight uses %g (ELF 0xcfedc). KeyValues
				// auto-types decimal strings and GetString expands them to %f.
				// Keep extra precision when another writer supplied more digits.
				float speed = v->GetFloat();
				if ( !std::isfinite(speed) ) return false;
				char value[48];
				V_snprintf(value,sizeof(value),"%g",speed);
				if ( std::strtof(value,nullptr) != speed )
					V_snprintf(value,sizeof(value),"%.9g",speed);
				item.properties["ITEM_PROPERTY_CATAPULT_SPEED"] = value;
			}
			else if ( !reserved )
				item.properties[v->GetName()] = v->GetString();
		}
		c.items.push_back(item);
	}
	KeyValues *links = root.FindKey("Connections");
	for ( KeyValues *k = links ? links->GetFirstTrueSubKey() : nullptr; k; k = k->GetNextTrueSubKey() )
	{
		if ( V_strcmp(k->GetName(),"Connection") ) continue;
		auto a = indices.find(k->GetInt("Sender",-1)), b = indices.find(k->GetInt("Receiver",-1));
		if ( a == indices.end() || b == indices.end() || a == b || !*k->GetString("Type") )
			return false;
		c.connections.push_back({a->second,b->second,k->GetString("Type")});
	}
	c.compileTime = root.GetFloat("CompileTime",15.0f);
	info.m_strPuzzleTitle = root.GetString("Title");
	info.m_strDescription = root.GetString("Description");
	info.m_uFileID = root.GetUint64("FileID");
	info.m_uTimeStamp_Created = root.GetUint64("Timestamp_Created");
	info.m_uTimeStamp_Modified = root.GetUint64("Timestamp_Modified");
	info.m_bIsCoop = root.GetBool("Coop");
	dirty = root.GetBool("PreviewDirty",true);
	out = std::move(c);
	return true;
}
}
