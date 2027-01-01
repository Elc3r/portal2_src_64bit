#include "itemexitdoor.h"
#include "itemcatapult.h"
#include <cstdlib>
#include "itembarrieranchor.h"
#include "itembarrierhazard.h"
#include "itemrailplatform.h"
#include "itempistonplatform.h"
#include "itemangledpanel.h"
#include "viewport.h"
#include "baserenderable.h"
#include "wheelzoom.h"
#include "assets.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imesh.h"
#include "texture_group_names.h"
#include "vtf/vtf.h"
#include <cmath>
#include <utility>

namespace peti
{
namespace
{
Vector Point( Cell c ) { return Vector( c.x, c.y, c.z ); }

Vector Origin( const Item &item )
{
	return Point(item.pos) + Vector(0.5f,0.5f,0.5f) + Vector(item.local[0],item.local[1],item.local[2]);
}

// ResetTestChamber stores yaw relative to +Y. AngleVectors measures it from +X.
constexpr float InitialYaw = 90.0f - 22.5f;
constexpr float InitialPitch = 24.0f;
constexpr float InitialDistance = 39.0f;

struct Camera
{
	Vector eye, right, up, forward;
	Vector offset = Vector(0,0,0);
	float unitsPerPixel = 0;
	VMatrix view, projection;
	int width = 0, height = 0;

	void Fit( Cell size, float yaw, float pitch, float zoom )
	{
		Vector extent = Point(size) * 0.5f;
		float aspect = float(width) / height;
		AngleVectors( QAngle(pitch,yaw,0), &forward, &right, &up );
		const float halfWidth = tanf(DEG2RAD(10.0f))*aspect;
		const float distance = InitialDistance;
		unitsPerPixel = 2*halfWidth*distance/(zoom*width);
		eye = extent + offset - forward * (distance / zoom);
		view.Init( right.x, right.y, right.z, -DotProduct(right,eye),
		           up.x, up.y, up.z, -DotProduct(up,eye),
		           -forward.x, -forward.y, -forward.z, DotProduct(forward,eye),
		           0, 0, 0, 1 );
		MatrixBuildPerspectiveX( projection, RAD2DEG(2*atanf(halfWidth)), aspect, 0.05, 512 );
	}

	Vector Ray( int x, int y ) const
	{
		float u = (2.0f*(x+0.5f)/width - 1 + projection[0][2])/projection[0][0];
		float v = (1 - 2.0f*(y+0.5f)/height)/projection[1][1];
		return forward + right*u + up*v;
	}
};

struct PixelSource final : public ITextureRegenerator
{
	Image image;
	void Release() override { delete this; }
	void RegenerateTextureBits( ITexture *, IVTFTexture *vtf, Rect_t * ) override
	{
		if ( vtf->Width() == int(image.width) && vtf->Height() == int(image.height) )
			ImageLoader::ConvertImageFormat( image.rgba.data(), IMAGE_FORMAT_RGBA8888,
				vtf->ImageData(0,0,0), vtf->Format(), image.width, image.height );
	}
};

struct SurfaceMaterial
{
	IMaterial *material = nullptr;
	ITexture *texture = nullptr;

	void Release()
	{
		if ( material )
		{
			material->DecrementReferenceCount();
			material->DeleteIfUnreferenced();
		}
		if ( texture )
		{
			texture->DecrementReferenceCount();
			texture->DeleteIfUnreferenced();
		}
	}
};

struct DrawVertex
{
	Vector point, normal;
	float u, v;
	Color color;
};
using Triangles = std::vector<DrawVertex>;

void Draw( IMatRenderContext *ctx, IMaterial *material, const Triangles &vertices )
{
	if ( !material || vertices.empty() )
		return;
	ctx->Bind(material);
	int limit = MIN( ctx->GetMaxVerticesToRender(material), ctx->GetMaxIndicesToRender() ) / 3;
	if ( limit < 1 )
		return;
	for ( size_t offset = 0; offset < vertices.size(); )
	{
		int count = int(MIN( size_t(limit), (vertices.size()-offset)/3 ));
		IMesh *mesh = ctx->GetDynamicMesh();
		bool normals = (mesh->GetVertexFormat() & VERTEX_NORMAL) != 0;
		CMeshBuilder builder;
		builder.Begin( mesh, MATERIAL_TRIANGLES, count );
		for ( int i = 0; i < count*3; ++i )
		{
			const DrawVertex &v = vertices[offset++];
			builder.Position3fv(v.point.Base());
			if ( normals )
				builder.Normal3fv(v.normal.Base());
			builder.Color4ub( v.color.r(), v.color.g(), v.color.b(), v.color.a() );
			builder.TexCoord2f( 0, v.u, v.v );
			builder.AdvanceVertex();
		}
		builder.End();
		mesh->Draw();
	}
}

void Quad( Triangles &out, Vector center, Vector u, Vector v, Vector normal, Color color )
{
	const DrawVertex corners[] = {
		{ center-u-v, normal, 0, 1, color }, { center+u-v, normal, 1, 1, color },
		{ center+u+v, normal, 1, 0, color }, { center-u+v, normal, 0, 0, color }
	};
	for ( int i : { 0,1,2, 0,2,3 } )
		out.push_back(corners[i]);
}

struct Hit
{
	Cell cell;
	int face, item;
	Vector a, b, c;
	bool Intersect( Vector eye, Vector dir, float &nearest ) const
	{
		const Vector e = b-a, f = c-a, p = CrossProduct(dir,f);
		float determinant = DotProduct(e,p);
		if ( fabsf(determinant) < 1e-8f )
			return false;
		Vector delta = eye-a, q = CrossProduct(delta,e);
		float u = DotProduct(delta,p) / determinant, v = DotProduct(dir,q) / determinant;
		if ( u < 0 || v < 0 || u+v > 1 )
			return false;
		float depth = DotProduct(f,q) / determinant;
		if ( depth < 0.05f || depth >= nearest )
			return false;
		nearest = depth;
		return true;
	}
};

struct RenderScope
{
	IMatRenderContext *ctx;
	MaterialFogMode_t fog;
	bool flashlight;
	RenderScope( IMatRenderContext *ctx ) : ctx(ctx), fog(ctx->GetFogMode()), flashlight(ctx->GetFlashlightMode())
	{
		ctx->FogMode(MATERIAL_FOG_NONE);
		ctx->SetFlashlightMode(false);
		for ( auto mode : { MATERIAL_PROJECTION, MATERIAL_VIEW, MATERIAL_MODEL } )
		{
			ctx->MatrixMode(mode);
			ctx->PushMatrix();
			ctx->LoadIdentity();
		}
	}
	~RenderScope()
	{
		for ( auto mode : { MATERIAL_PROJECTION, MATERIAL_VIEW, MATERIAL_MODEL } )
		{
			ctx->MatrixMode(mode);
			ctx->PopMatrix();
		}
		ctx->SetFlashlightMode(flashlight);
		ctx->FogMode(fog);
	}
	void SetCamera( const Camera &camera )
	{
		ctx->MatrixMode(MATERIAL_PROJECTION);
		ctx->LoadMatrix(camera.projection);
		ctx->MatrixMode(MATERIAL_VIEW);
		ctx->LoadMatrix(camera.view);
		ctx->MatrixMode(MATERIAL_MODEL);
	}
};
}

struct Viewport::Scene
{
	IFileSystem *fs;
	IMaterialSystem *materials;
	vgui::ISurface *surface;
	Camera camera;
	WheelZoom wheel;
	float yaw = InitialYaw, pitch = InitialPitch, zoom = 1;
	Cell size;
	bool highlight[Grid::MaxSize][Grid::MaxSize] = {};
	int highlightedFace = -1, plane = -1;
	int highlightedConnection = -1, menuOwner = -1;
	AnimatedIcons hearts, errors;
	SelectionCursor cursor;
	std::map<std::string,Mesh> meshes;
	std::map<std::string,SurfaceMaterial> materialsByName;
	std::map<IMaterial *,Triangles> batches;
	Triangles glow, panes, rim, guides, shadow;
	struct CatapultGrip
	{
		int sender = -1, receiver = -1;
		Vector position;
	} grip, pressed;
	Item previewPlate;
	float pressHeight = 0;
	Triangles gripMesh;

	// DragCatapultHandle (ELF 0x125c30). The plane contains world Z
	// and faces the eye at the initial grip position.
	bool GripHeight( int x, int y, float &height ) const
	{
		Vector normal = camera.eye-pressed.position;
		normal.z = 0;
		Vector ray = camera.Ray(x,y);
		float denom = DotProduct(normal,ray);
		if ( denom >= -1e-5f ) return false;
		float t = -normal.LengthSqr()/denom;
		height = camera.eye.z + t*ray.z;
		return std::isfinite(height);
	}

	std::vector<Hit> hits;
	bool routesCached = false;
	ConnectionSigns signs;
	std::map<size_t,std::vector<IndicatorStrip>> routes;
	Triangles fullDots, turnDots, outlines;

	IMaterial *Material( const std::string &name )
	{
		auto found = materialsByName.find(name);
		if ( found != materialsByName.end() )
			return found->second.material;
		SurfaceMaterial &entry = materialsByName[name];
		std::string id = "__peti_" + name.substr(0,name.find_last_of('.'));
		const bool glass = name == "barrier_preview";
		if ( !name.empty() && !glass )
		{
			CUtlBuffer data;
			Image image;
			if ( fs->ReadFile(("materials/puzzlemaker/"+name).c_str(),"GAME",data) &&
			     LoadPNG(static_cast<const uint8_t *>(data.Base()),data.TellPut(),image) )
			{
				entry.texture = materials->CreateProceduralTexture( id.c_str(), TEXTURE_GROUP_OTHER,
					image.width, image.height, IMAGE_FORMAT_RGBA8888, TEXTUREFLAGS_NOMIP | TEXTUREFLAGS_NOLOD );
				if ( !IsErrorTexture(entry.texture) )
				{
					PixelSource *source = new PixelSource;
					source->image = std::move(image);
					entry.texture->SetTextureRegenerator(source);
					entry.texture->Download();
				}
			}
			if ( IsErrorTexture(entry.texture) )
				Warning( "PuzzleMaker: unable to load texture %s\n", name.c_str() );
		}
		KeyValues *params = new KeyValues("UnlitGeneric");
		params->SetString( "$basetexture", IsErrorTexture(entry.texture) ? "white" : id.c_str() );
		if ( glass || name.find("antline_circle_") == 0 || name.find("signage_shape_") == 0 )
		{
			params->SetInt("$translucent",1);
			params->SetInt("$vertexalpha",1);
		}
		params->SetInt( "$vertexcolor", 1 );
		params->SetInt( "$nocull", 1 );
		params->SetInt( "$receiveflashlight", 1 );
		entry.material = materials->CreateMaterial(id.c_str(),params);
		entry.material->Refresh();
		return entry.material;
	}

	const Mesh &ModelMesh( const std::string &name )
	{
		auto found = meshes.find(name);
		if ( found != meshes.end() )
			return found->second;
		Mesh &mesh = meshes[name];
		CUtlBuffer data;
		if ( (!fs->ReadFile(("models/puzzlemaker/"+name).c_str(),"GAME",data) &&
		      !fs->ReadFile(("models/puzzlemaker/selection_"+name).c_str(),"GAME",data)) ||
		     !Load3DS(static_cast<const uint8_t *>(data.Base()),data.TellPut(),mesh) )
			Warning( "PuzzleMaker: unable to load model %s\n", name.c_str() );
		return mesh;
	}

	// Edges where two exposed faces meet. A pair of hidden faces leaves
	// a dotted guide. A single hidden face exposes the wall thickness.
	void BuildEdges( const Grid &grid, Cell cell, int face, Vector center, Vector normal, bool visible )
	{
		for ( int other = 0; other < 6; ++other )
		{
			if ( other%3 == face%3 || (!visible && other < face) || !grid.Exposed(cell,other) )
				continue;
			Vector outward = Point(Grid::Normal(other));
			Vector edge = center + outward*0.5f;
			if ( DotProduct(camera.eye-edge,outward) < 0 ) continue;
			Vector along = CrossProduct(normal,outward);
			if ( visible )
			{
				const float thickness = 0.18f;
				Vector a = edge-along*0.5f, b = edge+along*0.5f;
				// Join two visible walls at the outside corner of the cut.
				const int axis = 3 - face%3 - other%3;
				for ( int end : { axis, axis+3 } )
				{
					if ( !grid.Exposed(cell,end) ) continue;
					Vector side = Point(Grid::Normal(end));
					if ( DotProduct(camera.eye-edge,side) >= 0.5f ) continue;
					Vector &endpoint = DotProduct(along,side) > 0 ? b : a;
					endpoint += side*thickness;
				}
				Vector mid = (a+b)*0.5f, span = (b-a)*0.5f;
				Vector halfDepth = normal*(thickness*0.5f);
				Quad(rim,mid-halfDepth,span,halfDepth,outward,Color(106,106,105));
				Quad(rim,mid-normal*thickness,span,normal*0.018f,outward,Color(59,59,58));
			}
			else
			{
				Vector across = CrossProduct(along,camera.forward);
				if ( VectorNormalize(across) == 0 ) continue;
				across *= camera.unitsPerPixel*0.7f;
				for ( int i = 0; i < 8; ++i )
					Quad(guides,edge+along*((i-3.5f)/8),along*0.03125f,across,-camera.forward,Color(44,44,44,72));
			}
		}
	}

	// Project each occupied column only once, even in a multilevel room.
	// Merge runs before sampling the penumbra so the shadow follows cutouts.
	void BuildFootprint( const Grid &grid )
	{
		if ( camera.eye.z <= 0 ) return;
		for ( int y = 0; y < size.y; ++y )
		{
			int start = -1;
			for ( int x = 0; x <= size.x; ++x )
			{
				int z = 0;
				while ( z < size.z && grid.Solid(Cell(x,y,z)) ) ++z;
				if ( z < size.z )
				{
					if ( start < 0 ) start = x;
					continue;
				}
				if ( start < 0 ) continue;
				// Linear interpolation between samples avoids visible bands.
				// Adjacent runs have complementary weights over their shared edge.
				const float offsets[] = { -0.5f,-0.25f,0.25f,0.5f };
				const float weights[] = { 0,0.14f,0.86f,1 };
				auto sample = [&](int i, int j) -> DrawVertex {
					int u = i < 4 ? i : 7-i, v = j < 4 ? j : 7-j;
					float px = i < 4 ? start+offsets[u] : x-offsets[u];
					float py = j < 4 ? y+offsets[v] : y+1-offsets[v];
					int alpha = int(56*weights[u]*weights[v]+0.5f);
					return { Vector(px,py,-1.25f),Vector(0,0,1),0,0,Color(0,0,0,alpha) };
				};
				for ( int j = 0; j < 7; ++j )
					for ( int i = 0; i < 7; ++i )
					{
						if ( j == 3 || (i == 3 && x-start == 1) ) continue;
						DrawVertex a = sample(i,j), b = sample(i+1,j);
						DrawVertex c = sample(i+1,j+1), d = sample(i,j+1);
						shadow.insert(shadow.end(),{a,b,c,a,c,d});
					}
				start = -1;
			}
		}
	}

	void BuildWalls( const Grid &grid )
	{
		Triangles &walls = batches[Material("grid0.png")];
		Triangles &black = batches[Material("grid0b.png")];
		Triangles &floor = batches[Material("grid3.png")];
		Triangles &darkFloor = batches[Material("grid3b.png")];
		for ( int x = 0; x < size.x; ++x )
			for ( int y = 0; y < size.y; ++y )
				for ( int z = 0; z < size.z; ++z )
				{
					Cell p(x,y,z);
					if ( grid.Solid(p) )
						continue;
					for ( int face = 0; face < 6; ++face )
					{
						Cell step = Grid::Normal(face);
						if ( !grid.Solid(p+step) )
							continue;
						Vector normal = -Point(step);
						Vector center = Point(p) + Vector(0.5f,0.5f,0.5f) - normal*0.5f;
						bool visible = DotProduct(camera.eye-center,normal) > 0;
						BuildEdges(grid,p,face,center,normal,visible);
						if ( !visible )
							continue;
						Vector u = Point(Grid::Normal((face+1)%3))*0.5f;
						Vector v = Point(Grid::Normal((face+2)%3))*0.5f;
						hits.push_back( {p,face,-1,center-u-v,center+u-v,center+u+v} );
						hits.push_back( {p,face,-1,center-u-v,center+u+v,center-u+v} );
						bool marked = face == highlightedFace && p.Axis(face%3) == plane &&
						              highlight[p.Axis((face+1)%3)][p.Axis((face+2)%3)];
						bool white = grid.At(face < 3 ? p : p+step).portal[face%3];
						int shade = (white ? 202 : 181) + int(32*normal.z - 23*fabsf(normal.x));
						Color tile = marked ? Color(102,206,244) : Color(shade,shade,shade);
						Triangles &lightTiles = face == 2 ? floor : walls;
						Triangles &darkTiles = face == 2 ? darkFloor : black;
						Quad(white || marked ? lightTiles : darkTiles,center,u,v,normal,tile);
						if ( marked )
							Quad(glow,center,u,v,normal,Color(56,162,255));
					}
				}
	}

	void BuildModel( const Item &item, const Definition &def, int index, bool selected, size_t modelIndex )
	{
		const SubType *sub = item.Variant(def);
		if ( !item.Active() || !sub || modelIndex >= sub->models.size() ) return;
		const Model &model = sub->models[modelIndex];
		const Mesh &mesh = ModelMesh(model.mesh);
		if ( mesh.vertices.empty() )
			return;
		Triangles &batch = batches[Material(model.texture)];
		matrix3x4_t transform;
		AngleMatrix( QAngle(item.angles.x,item.angles.y,item.angles.z), Origin(item), transform );
		Vector down;
		VectorRotate(Vector(0,0,-1),transform,down);
		int face = 0;
		for ( int f = 1; f < 6; ++f )
			if ( DotProduct(down,Point(Grid::Normal(f))) > DotProduct(down,Point(Grid::Normal(face))) )
				face = f;
		for ( size_t i = 0; i < mesh.vertices.size(); i += 3 )
		{
			Vector normal;
			VectorRotate( mesh.vertices[i].normal, transform, normal.Base() );
			float light = MAX( 0.0f, DotProduct(normal, Vector(-0.4f,-0.5f,0.76f)) );
			int shade = 160 + int(94*light);
			for ( size_t j = i; j < i+3; ++j )
			{
				const Vertex &v = mesh.vertices[j];
				Vector pos;
				VectorTransform(v.position,transform,pos.Base());
				DrawVertex vertex = { pos, normal, v.uv[0], 1-v.uv[1], Color(shade,shade,shade) };
				batch.push_back(vertex);
				if ( selected )
				{
					vertex.color = Color(58,180,255);
					glow.push_back(vertex);
				}
			}
			size_t end = batch.size();
			hits.push_back( {item.pos,face,index,batch[end-3].point,batch[end-2].point,batch[end-1].point} );
		}
	}

	void BuildBarrier( const Chamber &chamber, int index, bool selected )
	{
		Barrier span;
		if ( !span.Read(chamber,index) ) return;
		const Item &item = chamber.items[index];
		const Basis basis(item.angles);
		const Vector normal = Point(basis.x);
		const Vector u = Point(basis.y)*0.5f, v = Point(basis.z)*0.5f;
		const auto property = item.properties.find("ITEM_PROPERTY_BARRIER_TYPE");
		const bool grate = property != item.properties.end() && property->second == "1";
		Triangles &frame = batches[Material("")];
		const Color edge = selected ? Color(31,177,242) : Color(63,79,91);
		int face = 0;
		while ( face < 6 && !(Grid::Normal(face) == basis.Apply({0,0,-1})) ) ++face;
		if ( face == 6 ) return;
		for ( Cell p : span.Tiles(item) )
		{
			const Vector center = Point(p)+Vector(0.5f,0.5f,0.5f)-normal*(63.0f/128);
			if ( !grate )
				Quad(panes,center,u,v,normal,selected ? Color(22,165,251,110) : Color(86,186,222,72));
			const int steps = grate ? 7 : 1;
			for ( int i = 0; i <= steps; ++i )
			{
				float t = i*2.0f/steps-1.0f;
				float width = (i == 0 || i == steps) ? 0.022f : 0.008f;
				Quad(frame,center+u*t,u*width,v,normal,edge);
				Quad(frame,center+v*t,u,v*width,normal,edge);
			}
			hits.push_back({p,face,index,center-u-v,center+u-v,center+u+v});
			hits.push_back({p,face,index,center-u-v,center+u+v,center-u+v});
		}
	}

	void BuildHazard( const Chamber &chamber, const Definition &def, int index, bool selected )
	{
		std::vector<HazardLine> lines;
		if ( !HazardLines(chamber,index,lines) ) return;
		const Item &item = chamber.items[index];
		const Basis basis(item.angles);
		const Vector normal = Point(basis.x), u = Point(basis.y)*0.5f;
		auto prop = item.properties.find("ITEM_PROPERTY_BARRIER_HAZARD_TYPE");
		bool laser = prop != item.properties.end() && prop->second == "1";
		auto start = item.properties.find("ITEM_PROPERTY_START_ENABLED");
		bool enabled = start == item.properties.end() || start->second != "0";
		for ( const HazardLine &line : lines )
		{
			Item from = item, to = item;
			from.pos = line.Position(item,line.first);
			to.pos = line.Position(item,line.last);
			to.angles.z = (to.angles.z%360+180)%360;
			BuildModel(from,def,index,selected,0);
			BuildModel(to,def,index,selected,0);
			const Vector center = (Origin(from)+Origin(to))*0.5f;
			const Vector v = Point(basis.z)*(line.Length()*0.5f);
			const int alpha = enabled ? (selected ? 145 : 96) : 33;
			Quad(panes,center,u,v,normal,laser ? Color(255,51,24,alpha) : Color(40,187,255,alpha));
			if ( laser && enabled )
				for ( int i = -7; i <= 7; i += 2 )
					Quad(panes,center+u*(i/8.0f),u*0.02f,v,normal,Color(255,46,15,225));
			// Picking the plane selects the anchor. Both end meshes also
			// use the anchor index, so the entire field moves together.
			int face = 0;
			while ( face < 6 && !(Grid::Normal(face) == basis.Apply({0,0,-1})) ) ++face;
			if ( face == 6 ) continue;
			hits.push_back({item.pos,face,index,center-u-v,center+u-v,center+u+v});
			hits.push_back({item.pos,face,index,center-u-v,center+u+v,center-u+v});
		}
	}

	void BuildExitSigns( const Grid &grid, const Item &door )
	{
		// Match Exporter::ExitSigns in 128-unit tiles. Keep the two decals
		// slightly in front of the backing wall to avoid depth fighting.
		const Basis basis(door.angles);
		const Cell above = door.pos + Cell(0,0,1);
		if ( basis.z.z || grid.Solid(above) || !grid.Solid(above+basis.Apply(Cell(0,0,-1))) )
			return;
		const Vector normal = Point(basis.z), right = -Point(basis.y);
		const Vector base = Origin(door) + Vector(0,0,0.625f) - normal*0.49f;
		if ( DotProduct(camera.eye-base,normal) <= 0 ) return;
		for ( int i = 0; i < 2; ++i )
		{
			Triangles &sign = batches[Material(i ? "signage_doorexit01.png" : "signage_doorexit02.png")];
			Quad(sign,base-right*(i ? 0.125f : 0.375f),right*0.125f,Vector(0,0,0.125f),
			     normal,Color(255,255,255));
		}
	}

	void BuildItem( const Chamber &chamber, const Definition &def, int index, bool selected )
	{
		const Item &item = chamber.items[index];
		if ( !item.Active() || def.pseudoHandle ) return;
		if ( item.type == "ITEM_BARRIER_HAZARD" ) return BuildHazard(chamber,def,index,selected);
		if ( item.type == "ITEM_BARRIER" ) BuildBarrier(chamber,index,selected);
		if ( item.type == "ITEM_PISTON_PLATFORM" )
		{
			std::vector<PistonModel> parts;
			if ( PistonModels(chamber,index,parts) )
			{
				const Cell normal = Basis(item.angles).z;
				for ( const auto &part : parts )
				{
					Item segment = item;
					for ( int i = 0; i < 3; ++i ) segment.local[i] += normal.Axis(i)*part.offset;
					BuildModel(segment,def,index,selected,part.index);
				}
				return;
			}
		}
		if ( item.type == "ITEM_RAIL_PLATFORM" )
		{
			Rail rail;
			if ( rail.Read(chamber,index) )
			{
				Item track = item;
				// The long axis of arm_motionplatform_rail.3ds is local Y.
				if ( !rail.axis ) RotateOnSurface(track);
				for ( int i = 0; i <= rail.Length(); ++i )
				{
					track.pos = rail.Position(item,i);
					BuildModel(track,def,index,selected,1);
				}
			}
		}
		int model = IsAngledPanel(item) ? AngledPanelModel(item) : 0;
		if ( item.type == "ITEM_DROPPER_PAINT" )
		{
			auto paint = item.properties.find("ITEM_PROPERTY_PAINT_TYPE");
			if ( paint != item.properties.end() && paint->second.size() == 1 &&
			     paint->second[0] >= '0' && paint->second[0] <= '3' )
				model = paint->second[0]-'0';
		}
		if ( item.type == "ITEM_EXIT_DOOR" ) BuildExitSigns(chamber.grid,item);
		if ( IsExitDoor(item) && ExitOpen(item) ) model = 1;
		if ( item.type == "ITEM_PANEL_CLEAR" && model >= 8 ) model -= 8;
		BuildModel(item,def,index,selected,model < 0 ? 0 : model);
	}

	template <typename Curve>
	void DottedArc( Triangles &lines, Color color, Curve at )
	{
		for ( int i = 0; i < 21; i += 2 )
		{
			Vector a = at(i/21.0f), b = at((i+1)/21.0f);
			Vector width = CrossProduct(b-a,camera.forward);
			VectorNormalize(width);
			Quad(lines,(a+b)*0.5f,(b-a)*0.5f,width*0.029f,-camera.forward,color);
		}
	}

	// DrawHandles (Mach-O 0x11a3e4). Hide the height control when
	// looking nearly parallel to the drag axis.
	void BuildCatapultGrip( const Connection &link, const Vector &position )
	{
		if ( fabsf(camera.forward.z) >= 0.97f ) return;
		const Mesh &mesh = ModelMesh("handle_grip_sphere.3ds");
		if ( mesh.vertices.empty() ) return;
		grip.sender = link.sender;
		grip.receiver = link.receiver;
		grip.position = position;
		for ( const Vertex &v : mesh.vertices )
		{
			Vector normal(v.normal[0],v.normal[1],v.normal[2]);
			Vector local(v.position[0],v.position[1],v.position[2]);
			float light = MAX(0.0f,DotProduct(normal,Vector(-0.4f,-0.5f,0.76f)));
			int shade = 160+int(94*light);
			gripMesh.push_back({position+local,normal,v.uv[0],1-v.uv[1],
			                    Color(shade,shade*228/255,shade*68/255)});
		}
	}

	// RenderArc (ELF 0xd0340) samples the same 21 intervals as paint.
	// Use distance/speed for flight time and an upward velocity offset
	// that brings the arc back to the target at the end of the flight.
	void CatapultArc( const Connection &link, const Item &plate, const Item &target, bool selected )
	{
		const Cell n = Basis(plate.angles).z, t = Basis(target.angles).z;
		if ( n == t && plate.pos == target.pos ) return;
		Vector start = Point(plate.pos)+Vector(0.5f,0.5f,0.5f)-Point(n)*0.5f;
		Vector end = Point(target.pos)+Vector(0.5f,0.5f,0.5f)-Point(t)*0.5f;
		Vector delta = end-start;
		Color color(255,255,255,selected ? 255 : 75);
		const bool opposite = OppositeTarget(plate,target);
		if ( opposite || n.z < 0 )
		{
			// GetCatapultHandlePosition (Mach-O 0xaa1e5) uses the apex
			// as the end of the guide for a vertical launch.
			if ( opposite )
			{
				delta = Point(n)*plate.catapultHeight;
				color = Color(85,91,99,255);
				if ( selected ) BuildCatapultGrip(link,start+delta);
			}
			else color = Color(255,70,55,255);
			DottedArc(guides,color,[&]( float u ) { return start+delta*u; });
			return;
		}
		auto prop = plate.properties.find("ITEM_PROPERTY_CATAPULT_SPEED");
		float speed = prop == plate.properties.end() ? 500.0f : std::strtof(prop->second.c_str(),nullptr);
		if ( !std::isfinite(speed) || speed <= 0 ) return;
		float time = MAX(1.0f,delta.Length())*128.0f/speed;
		float lift = 300.0f/128.0f*time*time;
		if ( !std::isfinite(lift) || lift > 4*Grid::MaxSize ) return;
		auto point = [&]( float u ) {
			return start + delta*u + Vector(0,0,lift*u*(1-u));
		};
		DottedArc(guides,color,point);
		if ( selected ) BuildCatapultGrip(link,point(0.5f));
	}

	void PaintArc( Triangles &lines, const Item &dropper, const Item &splat, Color color )
	{
		// ELF 0xdf810 draws alternating segments of a 21-step arc. The
		// guide starts at the mounting plane, but the launch speed is
		// measured from the nozzle, 48 map units in front of that plane.
		Vector normal = Point(Basis(dropper.angles).z);
		Vector start = Point(dropper.pos)+Vector(0.5f,0.5f,0.5f)-normal*0.5f;
		Vector target = Point(splat.pos)+Vector(0.5f,0.5f,0.5f)-Point(Basis(splat.angles).z)*0.5f;
		float travel = DotProduct(target-start,normal)-48.0f/128.0f;
		auto at = [&]( float t ) {
			return start + normal*(travel*t) + Vector(0,0,(target.z-start.z)*t*t);
		};
		DottedArc(lines,color,at);
	}

	void CacheIndicators( const Chamber &chamber, const Catalog &catalog )
	{
		signs = LayoutConnectionSigns(chamber,catalog);
		routesCached = true;
		std::map<int,std::vector<size_t>> senders;
		for ( size_t i = 0; i < chamber.connections.size(); ++i )
		{
			const Connection &link = chamber.connections[i];
			if ( link.type != "CONNECTION_STANDARD" && link.type != "CONNECTION_TBEAM_POLARITY" ) continue;
			if ( size_t(link.sender) >= chamber.items.size() || size_t(link.receiver) >= chamber.items.size() )
				continue;
			if ( !chamber.items[link.sender].Active() || !chamber.items[link.receiver].Active() ) continue;
			if ( LinkVisibility(chamber.items[link.sender],chamber.items[link.receiver]) == ConnectionVisibility::Antline )
				senders[link.sender].push_back(i);
		}
		for ( const auto &sender : senders )
		{
			std::vector<std::vector<LineSegment>> paths;
			for ( size_t i : sender.second )
			{
				const Connection &link = chamber.connections[i];
				paths.push_back(RouteConnection(chamber.grid,chamber.items[link.sender],chamber.items[link.receiver]));
				// A fully shared path already draws through another link. Only
				// genuinely unroutable links need the straight-line fallback.
				if ( !paths.back().empty() ) routes.emplace(i,std::vector<IndicatorStrip>());
			}
			for ( const IndicatorStrip &strip : LayoutIndicators(paths) )
				routes[sender.second[strip.route]].push_back(strip);
		}
	}

	// DrawAntLine (Mach-O 0x3ac50) draws the path texture first, then
	// texture 2 over the same dots. Keep both passes out of shadow depth.
	void BuildIndicator( const IndicatorStrip &strip, Color color )
	{
		Vector normal = -Point(Grid::Normal(strip.face));
		Vector center = Point(strip.center)/128.0f + normal*0.01f;
		if ( DotProduct(camera.eye-center,normal) <= 0 ) return;
		Vector v = Point(strip.axis)*0.0625f, u = CrossProduct(v,normal);
		for ( int i = 0; i < strip.dots; ++i )
		{
			Vector pos = center + v*float(2*i+1-strip.dots);
			Quad(strip.corner ? turnDots : fullDots,pos,u,v,normal,color);
			Quad(outlines,pos,u,v,normal,color);
		}
	}

	void BuildLinks( const Chamber &chamber, const Catalog &catalog, int selected )
	{
		Triangles &lines = batches[Material("")];
		for ( size_t i = 0; i < chamber.connections.size(); ++i )
		{
			const Connection &link = chamber.connections[i];
			if ( size_t(link.sender) >= chamber.items.size() || size_t(link.receiver) >= chamber.items.size() )
				continue;
			if ( link.type == "CONNECTION_BARRIER_ANCHOR_TO_EXTENT" ) continue;
			if ( !chamber.items[link.sender].Active() || !chamber.items[link.receiver].Active() )
				continue;
			bool active = link.sender == selected || link.receiver == selected;
			if ( link.type == "CONNECTION_CATAPULT_TARGET" )
			{
				const Item &plate = pressed.sender == link.sender ? previewPlate : chamber.items[link.sender];
				CatapultArc(link,plate,chamber.items[link.receiver],active);
				continue;
			}
			if ( !active && link.type != "CONNECTION_STANDARD" && link.type != "CONNECTION_TBEAM_POLARITY" )
				continue;
			Color color = active ? Color(255,176,35,255) : Color(65,194,249,255);
			if ( link.type == "CONNECTION_PAINT_DROPPER" && !Basis(chamber.items[link.receiver].angles).z.z )
			{
				PaintArc(lines,chamber.items[link.receiver],chamber.items[link.sender],color);
				continue;
			}
			if ( link.type == "CONNECTION_STANDARD" || link.type == "CONNECTION_TBEAM_POLARITY" )
			{
				if ( !routesCached ) CacheIndicators(chamber,catalog);
				const auto mode = LinkVisibility(chamber.items[link.sender],chamber.items[link.receiver]);
				if ( mode == ConnectionVisibility::Hidden ) continue;
				if ( mode == ConnectionVisibility::Signage )
				{
					auto pair = signs.find(i);
					if ( pair == signs.end() ) continue;
					for ( const ConnectionSign &sign : pair->second )
					{
						Vector normal = -Point(Grid::Normal(sign.face));
						Vector center = Point(sign.center)/128.0f + normal*0.01f;
						if ( DotProduct(camera.eye-center,normal) <= 0 ) continue;
						Vector u = Point(sign.axis)*0.125f;
						Quad(batches[Material(sign.texture)],center,u,CrossProduct(normal,u),normal,Color(255,255,255,255));
					}
					continue;
				}
				// ELF 0x873d3 reads the per-link highlight flag, independently
				// of endpoint selection. The two RGBA constants are at 0x379cb.
				color = int(i) == highlightedConnection ? Color(255,148,0,225) : Color(77,238,255,225);
				auto found = routes.find(i);
				if ( found != routes.end() )
				{
					for ( const IndicatorStrip &strip : found->second ) BuildIndicator(strip,color);
					continue;
				}
			}
			Vector from = Origin(chamber.items[link.sender]);
			Vector to = Origin(chamber.items[link.receiver]);
			Vector axis = to-from;
			float length = axis.Length();
			if ( !(length > 0.001f && length < 64) )
				continue;
			Vector width = CrossProduct(axis,camera.forward);
			VectorNormalize(width);
			width *= active ? 0.029f : 0.018f;
			int steps = 1 + int(length*5);
			Vector step = axis / float(steps);
			for ( int i = 0; i < steps; ++i )
				Quad(lines,from+step*(i+0.5f),step*0.31f,width,-camera.forward,color);
		}
	}

	void BuildCursor()
	{
		Cell a, b;
		if ( plane >= 0 || !cursor.Bounds(a,b) ) return;
		Triangles &lines = batches[Material("")];
		const Vector lo = Point(a), hi = Point(b + Cell(1,1,1));
		const Vector corners[8] = {
			{lo.x,lo.y,lo.z}, {hi.x,lo.y,lo.z}, {lo.x,hi.y,lo.z}, {hi.x,hi.y,lo.z},
			{lo.x,lo.y,hi.z}, {hi.x,lo.y,hi.z}, {lo.x,hi.y,hi.z}, {hi.x,hi.y,hi.z}
		};
		static const int edges[12][2] = {
			{0,1},{2,3},{4,5},{6,7},
			{0,2},{1,3},{4,6},{5,7},
			{0,4},{1,5},{2,6},{3,7}
		};
		const Color color(56,162,255);
		for ( const auto &edge : edges )
		{
			const Vector a = corners[edge[0]], b = corners[edge[1]];
			Vector width = CrossProduct(b-a,camera.forward);
			if ( width.LengthSqr() < 1e-6f ) continue;
			VectorNormalize(width);
			Quad(lines,(a+b)*0.5f,(b-a)*0.5f,width*0.024f,-camera.forward,color);
		}
	}

	void DrawScene( IMatRenderContext *ctx )
	{
		for ( const auto &batch : batches )
			Draw(ctx,batch.first,batch.second);
	}
};

void Viewport::Init( IFileSystem *fs, IMaterialSystem *materials, vgui::ISurface *surface )
{
	Shutdown();
	if ( fs && materials && surface )
	{
		scene = new Scene;
		scene->fs = fs;
		scene->materials = materials;
		scene->surface = surface;
	}
}

void Viewport::InitIcons( IMDLCache *cache, IStudioRender *studio, KeyValues *renderables )
{
	if ( !scene ) return;
	scene->hearts.Init(cache,studio,renderables,AnimatedIcons::ConnectionHeart);
	scene->errors.Init(cache,studio,renderables,AnimatedIcons::ErrorState);
}

void Viewport::SetErrors( const std::vector<uint32_t> &issues, bool reset )
{
	if ( scene ) scene->errors.SetErrors(issues,reset);
}

void Viewport::ConnectionFeedback( int item, bool connected )
{
	if ( scene ) scene->hearts.Feedback(item,connected);
}

void Viewport::Shutdown()
{
	if ( scene )
	{
		for ( auto &entry : scene->materialsByName )
			entry.second.Release();
		delete scene;
		scene = nullptr;
	}
}

void Viewport::InvalidateRoutes( bool connectionsOnly )
{
	if ( !scene ) return;
	CancelCatapultDrag();
	scene->grip.sender = -1;
	if ( !connectionsOnly ) scene->hearts.Reset();
	scene->routes.clear();
	scene->routesCached = false;
}

bool Viewport::OverCatapultGrip( int x, int y ) const
{
	if ( !scene || scene->grip.sender < 0 ) return false;
	const Vector ray = scene->camera.Ray(x,y);
	const Vector delta = scene->grip.position-scene->camera.eye;
	float t = DotProduct(delta,ray)/ray.LengthSqr();
	return t > 0 && (delta-ray*t).LengthSqr() <= 0.18f*0.18f;
}

bool Viewport::BeginCatapultDrag( const Chamber &room, int selected, int x, int y )
{
	if ( !OverCatapultGrip(x,y) ) return false;
	const auto &grip = scene->grip;
	if ( (selected != grip.sender && selected != grip.receiver) ||
	     size_t(grip.sender) >= room.items.size() || size_t(grip.receiver) >= room.items.size() ) return false;
	scene->pressed = grip;
	if ( !scene->GripHeight(x,y,scene->pressHeight) )
	{
		CancelCatapultDrag();
		return false;
	}
	scene->previewPlate = room.items[grip.sender];
	return true;
}

bool Viewport::DragCatapult( const Chamber &room, int x, int y )
{
	if ( !scene || scene->pressed.sender < 0 ) return false;
	float z;
	if ( scene->GripHeight(x,y,z) && size_t(scene->pressed.receiver) < room.items.size() )
	{
		// Returning the mouse to its original position must not replace
		// a loaded chamber's precise height with a rounded speed inverse.
		if ( z == scene->pressHeight )
		{
			scene->previewPlate = room.items[scene->pressed.sender];
			return true;
		}
		Item &plate = scene->previewPlate;
		float start = plate.pos.z+0.5f-0.5f*Basis(plate.angles).z.z;
		AdjustCatapultHeight(plate,room.items[scene->pressed.receiver],
		                     scene->pressed.position.z - start + (z-scene->pressHeight));
	}
	return true;
}

bool Viewport::FinishCatapultDrag( Chamber &room, History &history )
{
	if ( !scene || scene->pressed.sender < 0 ) return false;
	const int index = scene->pressed.sender;
	CancelCatapultDrag();
	if ( size_t(index) >= room.items.size() ||
	     fabsf(room.items[index].catapultHeight-scene->previewPlate.catapultHeight) < 0.0001f ) return false;
	history.Record(room);
	room.items[index] = std::move(scene->previewPlate);
	return true;
}

void Viewport::CancelCatapultDrag()
{
	if ( scene ) scene->pressed.sender = -1;
}

void Viewport::Orbit( int dx, int dy )
{
	if ( scene )
	{
		scene->yaw = fmodf(scene->yaw - dx*0.4f,360);
		scene->pitch = clamp(scene->pitch + dy*0.4f, -89.0f,89.0f);
	}
}

void Viewport::Pan( int dx, int dy )
{
	if ( !scene || !scene->camera.unitsPerPixel ) return;
	Camera &camera = scene->camera;
	camera.offset += (camera.up*dy-camera.right*dx)*camera.unitsPerPixel;
}

void Viewport::ResetCamera()
{
	if ( !scene ) return;
	scene->yaw = InitialYaw;
	scene->pitch = InitialPitch;
	scene->zoom = 1;
	scene->camera.offset.Init();
}

void Viewport::CameraAngles( float &yaw, float &pitch ) const
{
	yaw = scene ? scene->yaw : InitialYaw;
	pitch = scene ? scene->pitch : InitialPitch;
}

void Viewport::Zoom( int delta, int x, int y, int mode, bool control )
{
	if ( !scene || !delta ) return;
	Camera &camera = scene->camera;
	if ( camera.width <= 0 || camera.height <= 0 ) return;
	// Source passes notches. The original clamps the Qt delta / 120
	// to one step and scales camera distance by 0.85 per step.
	const float oldZoom = scene->zoom;
	scene->zoom = clamp(delta > 0 ? oldZoom/0.85f : oldZoom*0.85f,0.4f,4.0f);
	if ( scene->wheel.FollowCursor(mode,x,y,delta,control) )
	{
		camera.Fit(scene->size,scene->yaw,scene->pitch,oldZoom);
		const float distance = DotProduct(Point(scene->size)*0.5f+camera.offset-camera.eye,camera.forward);
		camera.offset += (camera.Ray(x,y)-camera.forward)*(distance*(1-oldZoom/scene->zoom));
	}
}

void Viewport::Highlight( const std::vector<Cell> &selection, const SelectionCursor &cursor, int connection, int menuOwner )
{
	if ( !scene ) return;
	scene->menuOwner = menuOwner;
	scene->highlightedConnection = connection;
	scene->cursor = cursor;
	const int face = scene->highlightedFace = cursor.face;
	if ( !cursor.Valid() ) return;
	scene->plane = selection.empty() ? -1 : selection.front().Axis(face%3);
	V_memset(scene->highlight,0,sizeof(scene->highlight));
	for ( Cell p : selection )
		scene->highlight[p.Axis((face+1)%3)][p.Axis((face+2)%3)] = true;
}

bool Viewport::Pick( int x, int y, Cell &cell, int &face, int &item )
{
	if ( !scene || scene->hits.empty() )
		return false;
	Vector direction = scene->camera.Ray(x,y);
	float nearest = 512;
	const Hit *best = nullptr;
	for ( const Hit &hit : scene->hits )
		if ( hit.Intersect(scene->camera.eye,direction,nearest) )
			best = &hit;
	if ( !best )
		return false;
	cell = best->cell;
	face = best->face;
	item = best->item;
	return true;
}

bool Viewport::Shadow( FlashlightState_t &state )
{
	if ( !scene || scene->size.x == 0 )
		return false;
	state.m_pSpotlightTexture = scene->materials->FindTexture("white", TEXTURE_GROUP_OTHER, false);
	if ( IsErrorTexture(state.m_pSpotlightTexture) )
		return false;
	Vector center = Point(scene->size)*0.5f;
	float distance = center.Length()*2.5f;
	QAngle orientation(64,43,0);
	Vector forward;
	AngleVectors(orientation,&forward);
	state.m_vecLightOrigin = center-forward*distance;
	AngleQuaternion(orientation,state.m_quatOrientation);
	state.m_NearZ = distance*0.3f;
	state.m_FarZ = state.m_FarZAtten = distance*1.6f;
	state.m_fHorizontalFOVDegrees = state.m_fVerticalFOVDegrees = 55;
	state.m_fLinearAtten = state.m_fQuadraticAtten = 0;
	state.m_fConstantAtten = 1;
	state.m_Color[0] = state.m_Color[1] = state.m_Color[2] = 0.24f;
	state.m_Color[3] = 0;
	state.m_nSpotlightTextureFrame = 0;
	state.m_bEnableShadows = true;
	state.m_nShadowQuality = 1;
	return true;
}

void Viewport::Render( const Chamber &chamber, const Catalog &catalog, int selected,
                       FlashlightState_t *light, CTextureReference *depth,
                       CTextureReference *color, VMatrix *worldToShadow )
{
	if ( !scene )
		return;
	Camera &camera = scene->camera;
	scene->surface->GetScreenSize(camera.width,camera.height);
	if ( camera.width <= 0 || camera.height <= 0 )
		return;
	scene->size = chamber.grid.Size();
	camera.Fit(scene->size,scene->yaw,scene->pitch,scene->zoom);
	for ( auto &batch : scene->batches )
		batch.second.clear();
	scene->hits.clear();
	scene->glow.clear();
	scene->panes.clear();
	scene->fullDots.clear();
	scene->turnDots.clear();
	scene->outlines.clear();
	scene->rim.clear();
	scene->guides.clear();
	scene->gripMesh.clear();
	scene->grip.sender = -1;
	scene->shadow.clear();
	scene->BuildFootprint(chamber.grid);
	scene->BuildWalls(chamber.grid);
	scene->BuildCursor();
	Cell lo, hi;
	const bool volume = scene->cursor.VolumeBounds(lo,hi);
	for ( size_t i = 0; i < chamber.items.size(); ++i )
	{
		const Item &item = chamber.items[i];
		auto found = catalog.find(item.type);
		if ( found == catalog.end() ) continue;
		const bool highlight = int(i) == selected || (volume && item.AnchorIn(found->second,lo,hi));
		scene->BuildItem(chamber,found->second,int(i),highlight);
	}
	scene->BuildLinks(chamber,catalog,selected);

	CMatRenderContextPtr ctx(scene->materials);
	RenderScope scope(ctx);
	bool shadows = light && depth && color && worldToShadow && depth->IsValid() && color->IsValid();
	if ( shadows )
	{
		// ClientShadowMgr supplies world-to-texture. Undo the UV remap to
		// rasterize identical clip-space positions into its depth buffer.
		VMatrix clip(2,0,0,-1, 0,-2,0,1, 0,0,1,0, 0,0,0,1);
		ctx->PushRenderTargetAndViewport(*color,*depth,0,0,(*depth)->GetActualWidth(),(*depth)->GetActualHeight());
		ctx->ClearBuffers(false,true,false);
		ctx->MatrixMode(MATERIAL_PROJECTION);
		ctx->LoadMatrix(clip * *worldToShadow);
		ctx->MatrixMode(MATERIAL_MODEL);
		scene->DrawScene(ctx);
		ctx->PopRenderTargetAndViewport();
	}
	scope.SetCamera(camera);
	ctx->ClearColor4ub(206,206,206,255);
	ctx->ClearBuffers(true,true,true);
	if ( !scene->shadow.empty() ) Draw(ctx,scene->Material("barrier_preview"),scene->shadow);
	scene->DrawScene(ctx);
	if ( !scene->rim.empty() ) Draw(ctx,scene->Material(""),scene->rim);
	if ( shadows )
	{
		ctx->SetFlashlightMode(true);
		ctx->SetFlashlightStateEx(*light,*worldToShadow,*depth);
		scene->DrawScene(ctx);
		ctx->SetFlashlightMode(false);
	}
	if ( !scene->fullDots.empty() ) Draw(ctx,scene->Material("antline_circle_full.png"),scene->fullDots);
	if ( !scene->turnDots.empty() ) Draw(ctx,scene->Material("antline_circle_aperture.png"),scene->turnDots);
	if ( !scene->outlines.empty() ) Draw(ctx,scene->Material("antline_circle_hollow.png"),scene->outlines);
	if ( !scene->panes.empty() ) Draw(ctx,scene->Material("barrier_preview"),scene->panes);
	if ( !scene->guides.empty() ) Draw(ctx,scene->Material("barrier_preview"),scene->guides);
	if ( !scene->gripMesh.empty() ) Draw(ctx,scene->Material(""),scene->gripMesh);
	scene->errors.Update(chamber);
	scene->errors.Draw(ctx,chamber,scene->camera.forward,scene->camera.up);
	scene->hearts.UpdateConnections(chamber,scene->menuOwner,scene->highlightedConnection);
	scene->hearts.Draw(ctx,chamber,scene->camera.forward,scene->camera.up);
}

void Viewport::Glow()
{
	if ( !scene || scene->glow.empty() )
		return;
	// The client owns the stencil mask, blur and composite operations.
	CMatRenderContextPtr ctx(scene->materials);
	RenderScope scope(ctx);
	scope.SetCamera(scene->camera);
	Draw(ctx,scene->Material(""),scene->glow);
}
}
