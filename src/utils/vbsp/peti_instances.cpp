#include "vbsp.h"
#include "tier1/strtools.h"
#include "peti_instances.h"

// LoadConnectionsKeyCallback links each output into both lists. Detach
// both references before instance parameter replacement and name fixups.
static void RemovePetiOutput( CMapFile &instance, entity_t &entity, epair_t *output )
{
	epair_t **pair = &entity.epairs;
	while ( *pair && *pair != output ) pair = &(*pair)->next;
	CMapFile::CConnectionPairs **link = &instance.m_ConnectionPairs;
	while ( *link && (*link)->m_Pair != output ) link = &(*link)->m_Next;
	if ( !*pair || !*link ) return;

	CMapFile::CConnectionPairs *connection = *link;
	*link = connection->m_Next;
	*pair = output->next;
	delete connection;
	delete[] output->key;
	delete[] output->value;
	delete output;
}

// Called before the FGD prefixes local names, for instances/p2editor only.
static void FixPetiEntrance( CMapFile &instance, const char *filename )
{
	if ( !Q_stricmp( filename, "elevator_entrance.vmf" ) )
	{
		// The SDK elevator has two logic_autos sending the same one-shot
		// environment selection. The extra one belongs to global_pti_ents.
		// Keep the output next to global_ents and its normal refire policy.
		const char *select = "global_ents\x1binstance:environment_testchamber;Trigger\x1b\x1b" "0\x1b-1";
		bool target = false, original = false;
		entity_t *extra = nullptr;
		epair_t *output = nullptr;
		for ( int i = 0; i < instance.num_entities; ++i )
		{
			entity_t *ent = &instance.entities[i];
			const char *type = ValueForKey( ent, "classname" );
			const char *file = ValueForKey( ent, "file" );
			if ( !Q_stricmp( type, "func_instance" ) &&
			     !Q_stricmp( ValueForKey( ent, "targetname" ), "global_ents" ) &&
			     !Q_stricmp( file, "instances/p2editor/global_ents.vmf" ) )
				target = true;
			if ( Q_stricmp( type, "logic_auto" ) || IntForKey( ent, "spawnflags" ) != 1 ||
			     *ValueForKey( ent, "globalstate" ) ) continue;
			for ( epair_t *ep = ent->epairs; ep; ep = ep->next )
			{
				if ( Q_stricmp( ep->key, "OnMapSpawn" ) || Q_stricmp( ep->value, select ) ) continue;
				if ( !*file ) original = true;
				else if ( !Q_stricmp( file, "instances/p2editor/global_pti_ents.vmf" ) )
				{
					extra = ent;
					output = ep;
				}
			}
		}
		if ( target && original && extra ) RemovePetiOutput( instance, *extra, output );
		return;
	}

	const char prefix[] = "door_entrance_";
	if ( Q_strnicmp( filename, prefix, sizeof(prefix)-1 ) ) return;
	const char *variant = filename + sizeof(prefix)-1;
	if ( *variant < '1' || *variant > '7' || Q_stricmp( variant+1, ".vmf" ) ) return;

	// All seven solo corridors keep the @ teleport alive. The template's
	// stale local reference never resolves. Pointing it at the global one
	// would remove that entity until ForceSpawn and duplicate it on reuse.
	bool teleport = false, gun = false;
	entity_t *spawn = nullptr;
	for ( int i = 0; i < instance.num_entities; ++i )
	{
		entity_t *ent = &instance.entities[i];
		const char *type = ValueForKey( ent, "classname" );
		const char *name = ValueForKey( ent, "targetname" );
		if ( !Q_stricmp( name, "player_start_teleport" ) ) return;
		if ( !Q_stricmp( type, "point_teleport" ) && !Q_stricmp( name, "@player_start_teleport" ) )
			teleport = true;
		if ( !Q_stricmp( type, "weapon_portalgun" ) && !Q_stricmp( name, "player_start_portalgun" ) )
			gun = true;
		if ( !Q_stricmp( type, "point_template" ) && !Q_stricmp( name, "@player_start_template" ) &&
		     !Q_stricmp( ValueForKey( ent, "Template02" ), "player_start_portalgun" ) )
			spawn = ent;
	}
	if ( !teleport || !gun || !spawn ) return;
	for ( epair_t *ep = spawn->epairs; ep; ep = ep->next )
	{
		if ( Q_stricmp( ep->key, "Template01" ) ) continue;
		if ( Q_stricmp( ep->value, "player_start_teleport" ) ) return;
		// RemoveKey releases only the epair, not the two copystring buffers.
		char *key = ep->key, *value = ep->value;
		RemoveKey( spawn, "Template01" );
		free( key );
		free( value );
		break;
	}
}

// The SDK ships development demo recording hooks even in retail PeTI
// instances. Preserve them in games whose FGD declares the recorder.
static void RemovePetiRecorder( CMapFile &instance )
{
	entity_t *recorder = nullptr;
	for ( int i = 0; i < instance.num_entities; ++i )
	{
		entity_t *ent = &instance.entities[i];
		if ( Q_stricmp( ValueForKey( ent, "targetname" ), "@playtest" ) ) continue;
		if ( recorder || Q_stricmp( ValueForKey( ent, "classname" ), "playtest_manager" ) ) return;
		recorder = ent;
	}
	if ( !recorder ) return;

	for ( int i = 0; i < instance.num_entities; ++i )
	{
		entity_t &ent = instance.entities[i];
		epair_t *next;
		for ( epair_t *ep = ent.epairs; ep; ep = next )
		{
			next = ep->next;
			if ( ( !Q_stricmp( ep->key, "OnMapSpawn" ) || !Q_stricmp( ep->key, "OnLoadGame" ) ) &&
			     !Q_stricmp( ep->value, "@playtest\x1bStartRecording\x1b\x1b" "0\x1b-1" ) )
				RemovePetiOutput( instance, ent, ep );
			else if ( !Q_stricmp( ep->key, "OnTrigger" ) &&
			          !Q_stricmp( ep->value, "@playtest\x1bStopRecording\x1b\x1b" "0\x1b-1" ) )
				RemovePetiOutput( instance, ent, ep );
		}
	}
	// Keep entity indices stable for the instance's brushes and connections.
	recorder->epairs = nullptr;
}

// The SDK places the switch on top of its invisible no-portal volume.
// switch001's mesh starts at its origin. Seat just the prop on the tile
// in instance space, before VBSP transforms both the origin and its key.
static void FixPetiPedestal( CMapFile &instance )
{
	for ( int i = 0; i < instance.num_entities; ++i )
	{
		entity_t &ent = instance.entities[i];
		if ( Q_stricmp( ValueForKey( &ent, "classname" ), "prop_button" ) ||
		     Q_stricmp( ValueForKey( &ent, "targetname" ), "button" ) ||
		     ent.origin != Vector( -48, 0, -56 ) )
			continue;
		ent.origin.z = -64;
		SetKeyValue( &ent, "origin", "-48 0 -64" );
	}
}

const char *PreparePetiInstance( CMapFile &instance, const char *path, GameData &gameData )
{
	const char prefix[] = "instances/p2editor/";
	char directory[sizeof(prefix)];
	V_strncpy( directory, path, sizeof(directory) );
	V_FixSlashes( directory, '/' );
	if ( Q_stricmp( directory, prefix ) ) return nullptr;
	const char *file = path + sizeof(prefix)-1;
	if ( strchr( file, '/' ) || strchr( file, '\\' ) ) return nullptr;

	if ( !Q_stricmp( file, "global_pti_ents.vmf" ) && !gameData.ClassForName( "playtest_manager" ) )
		RemovePetiRecorder( instance );
	if ( !Q_stricmp( file, "pedestal_button.vmf" ) )
		FixPetiPedestal( instance );
	FixPetiEntrance( instance, file );
	return file;
}

// The SDK dropper precaches both templates before its logic_case removes
// the unused spawner. Fill model only after resolving $cube_type.
void FixPetiCube( entity_t &entity, const char *filename )
{
	const bool dropper = !Q_stricmp( filename, "item_dropper.vmf" );
	if ( !dropper && Q_stricmp( filename, "cube_standard.vmf" ) &&
	     Q_stricmp( filename, "cube_companion.vmf" ) && Q_stricmp( filename, "cube_reflection.vmf" ) &&
	     Q_stricmp( filename, "cube_sphere.vmf" ) && Q_stricmp( filename, "cube_monster.vmf" ) )
		return;
	if ( *ValueForKey( &entity, "model" ) ) return;

	const char *classname = ValueForKey( &entity, "classname" );
	if ( !Q_stricmp( classname, "prop_monster_box" ) )
	{
		// Match CPropMonsterBox::Spawn for loose and boxed Frankenturrets.
		SetKeyValue( &entity, "model", IntForKey( &entity, "StartAsBox" ) ?
			"models/npcs/monsters/monster_A_box.mdl" : "models/npcs/monsters/monster_a.mdl" );
		return;
	}
	if ( Q_stricmp( classname, "prop_weighted_cube" ) || IntForKey( &entity, "NewSkins" ) != 1 )
		return;

	// CPhysicsProp precaches before SetCubeType. Type 6 never spawns
	// the weighted template, so use the standard box for its precache.
	const char *type = ValueForKey( &entity, "CubeType" );
	if ( !*type || !Q_strcmp( type, "0" ) || !Q_strcmp( type, "1" ) || (dropper && !Q_strcmp( type, "6" )) )
		SetKeyValue( &entity, "model", "models/props/metal_box.mdl" );
	else if ( !Q_strcmp( type, "2" ) )
		SetKeyValue( &entity, "model", "models/props/reflection_cube.mdl" );
	else if ( !Q_strcmp( type, "3" ) )
		SetKeyValue( &entity, "model", "models/props_gameplay/mp_ball.mdl" );
}
