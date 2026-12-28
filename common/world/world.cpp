#include "world.h"
#include "world/objects/staticobj.h"

#include <functional>
#include <future>
#include <cctype>

#include <Tempest/Log>
#include <Tempest/Painter>

#include "graphics/mesh/submesh/packedmesh.h"
#include "graphics/visualfx.h"
#include "world/objects/globalfx.h"
#include "world/objects/npc.h"
#include "world/objects/item.h"
#include "world/objects/interactive.h"
#include "world/triggers/abstracttrigger.h"
#include "world/triggers/cscamera.h"
#include "game/globaleffects.h"
#include "game/serialize.h"
#include "utils/string_frm.h"
#include "utils/fileext.h"
#include "gothic.h"
#include "focus.h"
#include "resources.h"

const char* materialTag(ItemMaterial src) {
  switch(src) {
    case ItemMaterial::MAT_WOOD:
      return "WO";
    case ItemMaterial::MAT_STONE:
      return "ST";
    case ItemMaterial::MAT_METAL:
      return "ME";
    case ItemMaterial::MAT_LEATHER:
      return "LE";
    case ItemMaterial::MAT_CLAY:
      return "CL";
    case ItemMaterial::MAT_GLAS:
      return "GL";
    case ItemMaterial::MAT_COUNT:
      return "UD";
    }
  return "UD";
  }

const char* materialTag(zenkit::MaterialGroup src) {
  switch(src) {
    case zenkit::MaterialGroup::UNDEFINED:
    case zenkit::MaterialGroup::NONE:
      return "UD";
    case zenkit::MaterialGroup::METAL:
      return "ME";
    case zenkit::MaterialGroup::STONE:
      return "ST";
    case zenkit::MaterialGroup::WOOD:
      return "WO";
    case zenkit::MaterialGroup::EARTH:
      return "EA";
    case zenkit::MaterialGroup::WATER:
      return "WA";
    case zenkit::MaterialGroup::SNOW:
      return "SA"; // sand?
    }
  return "UD";
  }

static bool isTree(std::string_view visual) {
  for(auto s:{"TREE","TANNE"})
    if(visual.find(s)!=std::string_view::npos)
      return true;
  return false;
  }

static void loadFogVobs(const std::vector<std::shared_ptr<zenkit::VirtualObject>>& vobs, GroundFogMap& map, std::vector<FogZone>& zones) {
  for(auto& v:vobs) {
    if(v==nullptr)
      continue;
    auto& b = v->bbox;
    if(v->type==zenkit::VirtualObjectType::zCZoneZFog) {
      auto& z = reinterpret_cast<const zenkit::VZoneFog&>(*v);
      FogZone f;
      f.min           = {b.min.x,b.min.y,b.min.z};
      f.max           = {b.max.x,b.max.y,b.max.z};
      f.range         = z.range_center;
      f.inner         = z.inner_range_percentage;
      f.color         = Tempest::Vec3(z.color.r,z.color.g,z.color.b)*(1.f/255.f);
      f.fadeOutSky    = z.fade_out_sky;
      f.overrideColor = z.override_color;
      zones.push_back(f);
      }
    if(v->visual!=nullptr && b.max.y-b.min.y>500 && isTree(v->visual->name))
      map.addTree({v->position.x,v->position.y,v->position.z});
    loadFogVobs(v->children,map,zones);
    }
  }

static GroundFogMap loadGround(const zenkit::Mesh& mesh) {
  auto& ibo = mesh.polygons.vertex_indices;
  auto& mid = mesh.polygons.material_indices;
  auto  vec = [&](size_t i) { auto& v = mesh.vertices[ibo[i]]; return Tempest::Vec3(v.x,v.y,v.z); };
  auto  use = [&](size_t i) {
    auto& m = mesh.materials[mid[i]];
    return !m.disable_collision || m.group==zenkit::MaterialGroup::WATER;
    };

  Tempest::Vec3 min(1.e30f,0,1.e30f), max(-1.e30f,0,-1.e30f);
  for(size_t i=0; i<mid.size(); ++i)
    for(size_t r=0; use(i) && r<3; ++r) {
      const auto v = vec(i*3+r);
      min.x = std::min(min.x,v.x); max.x = std::max(max.x,v.x);
      min.z = std::min(min.z,v.z); max.z = std::max(max.z,v.z);
      }
  if(min.x>max.x)
    return GroundFogMap();

  GroundFogMap map(min,max);
  for(size_t i=0; i<mid.size(); ++i)
    if(use(i))
      map.addTriangle(vec(i*3),vec(i*3+1),vec(i*3+2));
  return map;
  }

World::World(GameSession& game, std::string_view file, bool startup, std::function<void(int)> loadProgress)
  :wname(std::move(file)), game(game), wsound(game,*this), wobj(*this) {
  const auto* entry = Resources::vdfsIndex().find(wname);

  if(entry == nullptr) {
    Tempest::Log::e("unable to open Zen-file: \"",wname,"\"");
    return;
    }

  try {
    auto          buf = entry->open_read();
    zenkit::World world;
    world.load(buf.get(), version().game == 1 ? zenkit::GameVersion::GOTHIC_1
                                              : zenkit::GameVersion::GOTHIC_2);

    loadProgress(20);
    auto& worldMesh = world.world_mesh;

    auto wdynamicFut = std::async(std::launch::async, [&]() {
      Workers::setThreadName("Loading: BVH thread");
      return std::unique_ptr<DynamicWorld>(new DynamicWorld(this,worldMesh));
      });
    auto wviewFut = std::async(std::launch::async, [&]() {
      Workers::setThreadName("Loading: PackedMesh thread");
      PackedMesh vmesh(worldMesh,PackedMesh::PK_VisualLnd);
      return std::unique_ptr<WorldView>(new WorldView(vmesh, wname));
      });

    loadProgress(30);

    {
      bsp.nodes             = std::move(world.world_bsp_tree.nodes);
      bsp.sectors           = std::move(world.world_bsp_tree.sectors);
      bsp.leaf_node_indices = std::move(world.world_bsp_tree.leaf_node_indices);
      bsp.sectorsData.resize(bsp.sectors.size());
      const auto mode = world.world_bsp_tree.mode;
      world.world_bsp_tree      = zenkit::BspTree();
      world.world_bsp_tree.mode = mode;
    }
    loadProgress(50);

    wview = wviewFut.get();
    loadProgress(60);

    {
      GroundFogMap ground;
      if(world.world_bsp_tree.mode==zenkit::BspTreeType::OUTDOOR)
        ground = loadGround(worldMesh);
      loadFogVobs(world.world_vobs,ground,fogZones);
      wview->setFogMap(ground);
    }

    wdynamic = wdynamicFut.get();
    wview->setPhysic(wdynamic.get());
    wview->setOutdoor(world.world_bsp_tree.mode==zenkit::BspTreeType::OUTDOOR);
    world.world_mesh = zenkit::Mesh();
    loadProgress(70);

    globFx.reset(new GlobalEffects(*this));
    wmatrix.reset(new WayMatrix(*this, *world.way_net));
    for(auto& vob:world.world_vobs)
      wobj.addRoot(vob,startup);

    wmatrix->buildIndex();
    loadProgress(100);
    }
  catch(...) {
    Tempest::Log::e("unable to load landscape mesh");
    throw;
    }
  }

void World::addScriptView(uint32_t id, MeshObjects::Mesh&& mesh) {
  scriptViews.insert_or_assign(id,std::move(mesh));
  }

MeshObjects::Mesh* World::scriptView(uint32_t id) {
  auto it = scriptViews.find(id);
  return it==scriptViews.end() ? nullptr : &it->second;
  }

void World::removeScriptView(uint32_t id) {
  scriptViews.erase(id);
  std::erase_if(scriptObjects,[id](const ScriptObject& o){ return o.id==id; });
  }

bool World::addScriptObject(uint32_t id, std::string_view visual, const Tempest::Vec3& at) {
  auto mesh = Resources::loadMesh(visual);
  if(mesh==nullptr)
    return false;
  // Gothic2.exe 0x77d130: the floor is searched 10 meters down, the box of the object stands on it
  auto       pos = at;
  const auto hit = physic()->ray(at,at-Tempest::Vec3(0,1000,0));
  if(hit.hasCol)
    pos.y = hit.v.y - mesh->bboxMesh[0].y;
  return createScriptObject(id,visual,pos);
  }

bool World::createScriptObject(uint32_t id, std::string_view visual, const Tempest::Vec3& pos) {
  if(Resources::loadMesh(visual)==nullptr)
    return false;
  zenkit::VMovableObject vob;
  vob.type            = zenkit::VirtualObjectType::oCMOB;
  vob.id              = uint32_t(-1);
  vob.position        = {pos.x,pos.y,pos.z};
  vob.rotation        = zenkit::Mat3::identity();
  vob.show_visual     = true;
  vob.cd_static       = true;
  vob.cd_dynamic      = true;
  vob.anim_mode       = zenkit::AnimationType::NONE;
  vob.visual          = std::make_shared<zenkit::VisualMesh>();
  vob.visual->name    = visual;
  vob.visual->type    = FileExt::hasExt(visual,"3DS") ? zenkit::VisualType::MULTI_RESOLUTION_MESH : zenkit::VisualType::MODEL;
  scriptObjects.push_back({id,std::string(visual),pos,std::make_unique<StaticObj>(nullptr,*this,vob,Vob::None)});
  return true;
  }

World::~World() {
  }

void World::createPlayer(std::string_view cls) {
  size_t id = script().findSymbolIndex(cls);
  if(id==size_t(-1))
    return;
  std::string_view waypoint = wmatrix->startPoint().name;
  auto             npc      = std::make_unique<Npc>(*this, id, waypoint, NpcProcessPolicy::Player);
  npcPlayer = wobj.insertPlayer(std::move(npc), waypoint);
  game.script()->setInstanceNPC("HERO",*npcPlayer);
  }

void World::insertPlayer(std::unique_ptr<Npc> &&npc, std::string_view waypoint) {
  if(npc==nullptr)
    return;
  npcPlayer = wobj.insertPlayer(std::move(npc),waypoint);
  game.script()->setInstanceNPC("HERO",*npcPlayer);
  }

void World::setPlayer(Npc* npc) {
  if(npc==nullptr)
    return;
  npcPlayer->setProcessPolicy(NpcProcessPolicy::AiNormal);
  if(!npcPlayer->isDead()) {
    npcPlayer->resumeAiRoutine();
    }
  
  npc->setProcessPolicy(NpcProcessPolicy::Player);
  npc->clearState(true);
  npc->clearAiQueue();

  for(size_t i=0;i<PERC_Count;++i)
    npc->setPerceptionDisable(PercType(i));
  
  npcPlayer = npc;
  }

void World::postInit() {
  // NOTE: level inspector override player stats globaly
  // lvlInspector.reset(new Npc(*this,script().getSymbolIndex("PC_Levelinspektor"),""));

  // game.script()->inserNpc("Snapper",wmatrix->startPoint().name);
  }

void World::indexStatic(StaticObj& obj, const zenkit::VirtualObject& vob) {
  auto name = vob.vob_name;
  for(char& c:name)
    c = char(std::toupper(static_cast<unsigned char>(c)));
  uint32_t bits = (vob.show_visual ? 1u : 0u) | (vob.vob_static ? 16u : 0u) |
                  (vob.cd_static ? 64u : 0u) | (vob.cd_dynamic ? 128u : 0u);
  named.push_back({std::move(name),&obj,vob.id,bits,bits});
  }

size_t World::findStatic(uint32_t id) const {
  for(size_t i=0;i<named.size();++i)
    if(named[i].id==id)
      return i;
  throw std::runtime_error("Named static does not match world");
  }

void World::setStaticFlags(size_t index,uint32_t flags) {
  auto& v = named.at(index);
  // As in ObjVisual::setVisual, cd_dynamic controls player collision.
  if(((v.flags^flags)&0x81)!=0) {
    if(!v.object->setScriptFlags((flags&1)!=0,(flags&128)!=0)) {
      Tempest::Log::e("[VobList] missing mesh for ",v.name);
      return;
      }
    Tempest::Log::i("[VobList] applied name=",v.name," id=",v.id," visible=",(flags&1)!=0,
                    " collision=",(flags&128)!=0);
    }
  v.flags = flags;
  }

bool World::startStaticAnim(std::string_view name, std::string_view anim) {
  for(auto& v:named)
    if(v.name==name) {
      if(!v.object->startMorphAnim(anim))
        return false;
      v.anim = anim;
      Tempest::Log::i("[VobList] animation name=",v.name," anim=",anim);
      return true;
      }
  return false;
  }

void World::load(Serialize &fin) {
  fin.setContext(this);
  fin.setEntry("worlds/",wname,"/world");

  uint32_t sz=0;
  fin.read(sz);
  std::string tag;
  for(size_t i=0;i<sz;++i) {
    int32_t guild=GIL_NONE;
    fin.read(tag,guild);
    if(auto p = portalAt(tag))
      p->guild = guild;
    }

  if(fin.setEntry("worlds/",wname,"/named-static-flags")) {
    uint32_t count=0;
    fin.read(count);
    if(count>named.size())
      throw std::runtime_error("Invalid named static count");
    for(uint32_t i=0;i<count;++i) {
      uint32_t index,id,bits;
      fin.read(index,id,bits);
      // The index depends on which visuals are listed, the id comes from the world file.
      setStaticFlags(findStatic(id),bits);
      }
    }
  if(fin.setEntry("worlds/",wname,"/named-static-anims")) {
    uint32_t count=0;
    fin.read(count);
    for(uint32_t i=0;i<count;++i) {
      uint32_t    id=0;
      std::string anim;
      fin.read(id,anim);
      auto& v = named[findStatic(id)];
      if(v.object->startMorphAnim(anim))
        v.anim = anim;
      }
    }
  if(fin.setEntry("worlds/",wname,"/script-objects")) {
    uint32_t count=0;
    fin.read(count);
    for(uint32_t i=0;i<count;++i) {
      std::string   visual;
      Tempest::Vec3 pos;
      fin.read(visual,pos);
      createScriptObject(0,visual,pos);
      }
    }
  if(fin.setEntry("worlds/",wname,"/rain"))
    rain.load(fin);
  if(fin.setEntry("worlds/",wname,"/rain-lightning"))
    rain.loadLightning(fin);
  wobj.load(fin);
  npcPlayer = wobj.findHero();
  }

void World::save(Serialize &fout) {
  fout.setContext(this);
  fout.setEntry("worlds/",wname,"/world");

  fout.write(uint32_t(bsp.sectorsData.size()));
  for(size_t i=0;i<bsp.sectorsData.size();++i) {
    fout.write(bsp.sectors[i].name,bsp.sectorsData[i].guild);
    }

  auto count = std::count_if(named.begin(),named.end(),[](auto& v){ return v.flags!=v.original; });
  if(count>0) {
    fout.setEntry("worlds/",wname,"/named-static-flags");
    fout.write(uint32_t(count));
    for(uint32_t i=0;i<named.size();++i)
      if(named[i].flags!=named[i].original)
        fout.write(i,named[i].id,named[i].flags);
    }
  count = std::count_if(named.begin(),named.end(),[](auto& v){ return !v.anim.empty(); });
  if(count>0) {
    fout.setEntry("worlds/",wname,"/named-static-anims");
    fout.write(uint32_t(count));
    for(auto& v:named)
      if(!v.anim.empty())
        fout.write(v.id,v.anim);
    }
  if(!scriptObjects.empty()) {
    fout.setEntry("worlds/",wname,"/script-objects");
    fout.write(uint32_t(scriptObjects.size()));
    for(auto& i:scriptObjects)
      fout.write(i.visual,i.pos);
    }
  fout.setEntry("worlds/",wname,"/rain");
  rain.save(fout);
  fout.setEntry("worlds/",wname,"/rain-lightning");
  rain.saveLightning(fout);
  wobj.save(fout);
  }

bool World::isRaining() const {
  return rain.isRaining(Rain::skyTime(game.time()));
  }

void World::startRain(float passed, float duration) {
  rain.start(Rain::skyTime(game.time()),passed,duration);
  }

uint32_t World::npcId(const Npc *ptr) const {
  return wobj.npcId(ptr);
  }

Npc *World::npcById(uint32_t id) {
  if(id<wobj.npcCount())
    return &wobj.npc(id);
  return nullptr;
  }

uint32_t World::npcCount() const {
  return uint32_t(wobj.npcCount());
  }

uint32_t World::mobsiId(const Interactive* ptr) const {
  return wobj.mobsiId(ptr);
  }

Interactive* World::mobsiById(uint32_t id) {
  if(id<wobj.mobsiCount())
    return &wobj.mobsi(id);
  return nullptr;
  }

uint32_t World::itmId(const void *ptr) const {
  return wobj.itmId(ptr);
  }

Item *World::itmById(uint32_t id) {
  if(id<wobj.itmCount())
    return &wobj.itm(id);
  return nullptr;
  }

void World::runEffect(Effect&& e, uint64_t minTime) {
  wobj.runEffect(std::move(e),minTime);
  }

void World::stopEffect(const VisualFx& root) {
  auto* vfx = &root;
  while(vfx!=nullptr) {
    globFx->stopEffect(*vfx);
    vfx = vfx->emFXCreate;
    }
  wobj.stopEffect(root);
  }

GlobalFx World::addGlobalEffect(std::string_view what, uint64_t len, const std::string* argv, size_t argc) {
  return globFx->startEffect(what,len,argv,argc);
  }

MeshObjects::Mesh World::addView(std::string_view visual) const {
  return addView(visual,0,0,0);
  }

MeshObjects::Mesh World::addView(std::string_view visual, int32_t headTex, int32_t teetTex, int32_t bodyColor) const {
  return view()->addView(visual,headTex,teetTex,bodyColor);
  }

MeshObjects::Mesh World::addView(const zenkit::IItem& itm) {
  return view()->addView(itm.visual,itm.material,0,itm.material);
  }

MeshObjects::Mesh World::addView(const ProtoMesh* visual) {
  return view()->addView(visual);
  }

MeshObjects::Mesh World::addAtachView(const ProtoMesh::Attach& visual, const int32_t version) {
  return view()->addAtachView(visual,version);
  }

MeshObjects::Mesh World::addStaticView(const ProtoMesh* visual, bool staticDraw) {
  return view()->addStaticView(visual,staticDraw);
  }

MeshObjects::Mesh World::addStaticView(std::string_view visual) {
  return view()->addStaticView(visual);
  }

MeshObjects::Mesh World::addDecalView(const zenkit::VisualDecal& decal) {
  return view()->addDecalView(decal);
  }

LightGroup::Light World::addLight(const zenkit::VLight& vob) {
  return view()->addLight(vob, tickCount());
  }

LightGroup::Light World::addLight(std::string_view preset) {
  return view()->addLight(preset, tickCount());
  }

PfxEmitter World::addPfxView(std::string_view visual) {
  return wview->addPfxView(Gothic::inst().loadParticleFx(visual));
  }

PfxEmitter World::addPfxView(const ParticleFx* effect) {
  return wview->addPfxView(effect);
  }

PfxEmitter World::addPfxView(const zenkit::VirtualObject& vob) {
  return wview->addPfxView(vob);
  }

void World::updateAnimation(uint64_t dt) {
  wobj.updateAnimation(dt);
  wview->blood().tick(dt);
  // Scripts and saves change the weather at once, the picture and the sound follow in two seconds.
  const float target = rain.weight(Rain::skyTime(game.time()));
  const float step   = float(dt)*0.0005f;
  rainView += std::clamp(target-rainView,-step,step);
  // The rain plan is replaced at noon, so the ground dries in a minute and a half at most, not at once.
  const float wet     = rain.wetness(Rain::skyTime(game.time()));
  const float wetStep = float(dt)/90000.f;
  wetView = wetView<0 ? wet : wetView+std::clamp(wet-wetView,-wetStep,wetStep);
  wview->setWetness(wetView);
  const float puddles    = rain.puddles(Rain::skyTime(game.time()));
  const float puddleStep = float(dt)/180000.f;
  puddleView = puddleView<0 ? puddles : puddleView+std::clamp(puddles-puddleView,-puddleStep,puddleStep);
  wview->setPuddles(puddleView);

  FogState fog;
  fog.ground = FogState::groundDensity(game.time(),wetView);
  fog.addZones(fogZones,game.camera().originLwc());
  wview->setFog(fog);

  const bool covered = wview->tickRain(dt,game.camera().originLwc(),rainView,*wdynamic);
  const float volume  = rainView*(covered || game.camera().isInWater() ? 0.25f : 1.f);
  wsound.tickRain(dt,volume);
  const float thunder = wview->tickLightning(dt,game.camera().originLwc(),rain.isLightning(Rain::skyTime(game.time())));
  if(thunder>0)
    wsound.addThunder(thunder*volume);
  }

void World::resetPositionToTA() {
  // part of loading: no need to spread the work over frames
  wobj.resetPositionToTA();
  wobj.finishReset();
  }

void World::finishReset() {
  wobj.finishReset();
  }

std::unique_ptr<Npc> World::takeHero() {
  return wobj.takeNpc(npcPlayer);
  }

Item* World::findItemByInstance(size_t instance, size_t n) {
  return wobj.findItemByInstance(instance,n);
  }

Npc *World::findNpcByInstance(size_t instance, size_t n) {
  return wobj.findNpcByInstance(instance,n);
  }

std::string_view World::roomAt(const Tempest::Vec3& p) {
  if(bsp.nodes.empty())
    return "";

  const auto* node=&bsp.nodes[0];

  while(true) {
    const auto v    = node->plane;
    float        sgn  = v.x*p.x + v.y*p.y + v.z*p.z - v.w;
    uint32_t     next = (sgn>0) ? uint32_t(node->front_index) : uint32_t(node->back_index);
    if(next>=bsp.nodes.size())
      break;

    node = &bsp.nodes[next];
    }

  if(node->bbox.min.x <= p.x && p.x <node->bbox.max.x &&
     node->bbox.min.y <= p.y && p.y <node->bbox.max.y &&
     node->bbox.min.z <= p.z && p.z <node->bbox.max.z) {
    return roomAt(*node);
    }

  return "";
  }

std::string_view World::roomAt(const zenkit::BspNode& node) {
  const std::string* ret=nullptr;
  size_t       count=0;
  auto         id = &node-bsp.nodes.data();(void)id;

  for(auto& i:bsp.sectors) {
    for(auto r:i.node_indices)
      if(r<bsp.leaf_node_indices.size()){
        size_t idx = bsp.leaf_node_indices[r];
        if(idx>=bsp.nodes.size())
          continue;
        if(&bsp.nodes[idx]==&node) {
          ret = &i.name;
          count++;
          }
        }
    }
  if(count==1) {
    // TODO: portals
    return *ret;
    }
  static std::string empty;
  return empty;
  }

World::BspSector* World::portalAt(std::string_view tag) {
  if(tag.empty())
    return nullptr;

  for(size_t i=0;i<bsp.sectors.size();++i)
    if(bsp.sectors[i].name==tag)
      return &bsp.sectorsData[i];
  return nullptr;
  }

void World::scaleTime(uint64_t& dt) {
  globFx->scaleTime(dt);
  }

void World::tick(uint64_t dt) {
  static bool doTicks=true;
  if(!doTicks)
    return;
  rain.tick(Rain::skyTime(game.time()),[this]() { return float(script().rand(0x8000))/float(0x7fff); });
  wobj.tick(dt,dt);
  wdynamic->tick(dt);
  if(auto pl = player())
    wsound.tick(*pl);
  globFx->tick(dt);
  }

uint64_t World::tickCount() const {
  return game.tickCount();
  }

void World::setDayTime(int32_t h, int32_t min) {
  // Same as oCGame::SetTime: an earlier hour stays in the current day, scripts ask for the next one with hour+24.
  game.setTime(gtime(game.time().day(),h,min));
  wobj.resetPositionToTA();
  }

gtime World::time() const {
  return game.time();
  }

Focus World::validateFocus(const Focus &def) {
  Focus ret = def;
  ret.npc         = wobj.validateNpc(ret.npc);
  ret.interactive = wobj.validateInteractive(ret.interactive);
  ret.item        = wobj.validateItem(ret.item);

  return ret;
  }

Focus World::findFocus(const Npc &pl, const Focus& def, bool unarmed) {
  auto  opt      = WorldObjects::NoFlg;
  auto  collAlgo = TARGET_COLLECT_FOCUS;
  auto  collType = TARGET_TYPE_ALL;
  auto& policy   = unarmed ? script().focusNorm() : searchPolicy(pl,collAlgo,collType,opt);
  auto  ws       = unarmed ? WeaponState::NoWeapon : pl.weaponState();

  WorldObjects::SearchOpt optNpc {policy.npc_range1,  policy.npc_range2,  policy.npc_azi,  policy.npc_elevdo,  policy.npc_elevup,  collAlgo, collType, opt};
  WorldObjects::SearchOpt optMob {policy.mob_range1,  policy.mob_range2,  policy.mob_azi,  policy.mob_elevdo,  policy.mob_elevup,  collAlgo};
  WorldObjects::SearchOpt optItm {policy.item_range1, policy.item_range2, policy.item_azi, policy.item_elevdo, policy.item_elevup, collAlgo, collType};

  if(ws==WeaponState::Mage && collType==TARGET_TYPE_MOB) {
    const auto* weapon = pl.inventory().activeWeapon();
    const auto& spl = script().spellDesc(weapon->spellId());
    WorldObjects::SearchOpt lockOpt {0.f,float(spl.target_collect_range),float(spl.target_collect_azi),
                                     policy.mob_elevdo,policy.mob_elevup,collAlgo,collType};
    auto lock = wobj.findInteractive(pl,def.interactive,lockOpt);
    return lock ? Focus(*lock) : Focus();
    }

  if(ws==WeaponState::NoWeapon) {
    // used only for dialogs it seems
    optNpc.rangeMax = std::max(optNpc.rangeMax, policy.npc_longrange);
    }

  auto n     = policy.npc_prio <0 ? nullptr : wobj.findNpcNear    (pl,def.npc,        optNpc, unarmed);
  auto it    = policy.item_prio<0 ? nullptr : wobj.findItem       (pl,def.item,       optItm);
  auto inter = policy.mob_prio <0 ? nullptr : wobj.findInteractive(pl,def.interactive,optMob);
  if(ws==WeaponState::Bow || ws==WeaponState::CBow) {
    optMob.flags = WorldObjects::SearchFlg(WorldObjects::FcOverride | WorldObjects::NoRay);
    inter = wobj.findInteractive(pl,def.interactive,optMob);
    }

  if(policy.npc_prio>=policy.item_prio &&
     policy.npc_prio>=policy.mob_prio) {
    if(n)
      return Focus(*n);
    if(policy.item_prio>=policy.mob_prio && it)
      return Focus(*it);
    return inter ? Focus(*inter) : Focus();
    }

  if(policy.mob_prio>=policy.item_prio &&
     policy.mob_prio>=policy.npc_prio) {
    if(inter)
      return Focus(*inter);
    if(policy.npc_prio>=policy.item_prio && n)
      return Focus(*n);
    return it ? Focus(*it) : Focus();
    }

  if(policy.item_prio>=policy.mob_prio &&
     policy.item_prio>=policy.npc_prio) {
    if(it)
      return Focus(*it);
    if(policy.npc_prio>=policy.mob_prio && n)
      return Focus(*n);
    return inter ? Focus(*inter) : Focus();
    }

  return Focus();
  }

Focus World::findFocus(const Focus &def) {
  if(npcPlayer==nullptr || npcPlayer->interactive()!=nullptr)
    return Focus();
  return findFocus(*npcPlayer,def);
  }

bool World::testFocusNpc(Npc* def) {
  auto  opt      = WorldObjects::NoFlg;
  auto  collAlgo = TARGET_COLLECT_FOCUS;
  auto  collType = TARGET_TYPE_ALL;
  auto& policy   = searchPolicy(*npcPlayer,collAlgo,collType,opt);

  WorldObjects::SearchOpt optNpc{policy.npc_range1, policy.npc_range2, policy.npc_azi, policy.npc_elevdo, policy.npc_elevup, collAlgo, collType, opt};
  return wobj.testFocusNpc(*npcPlayer,def,optNpc);
  }

Interactive *World::availableMob(const Npc &pl, std::string_view name) {
  return wobj.availableMob(pl,name);
  }

Interactive* World::findInteractive(const Npc& pl) {
  WorldObjects::SearchOpt optMvMob;
  optMvMob.rangeMax = 100;
  optMvMob.flags    = WorldObjects::SearchFlg::NoAngle;

  return wobj.findInteractive(pl,nullptr,optMvMob);
  }

void World::triggerEvent(const TriggerEvent &e) {
  wobj.triggerEvent(e);
  }

void World::execTriggerEvent(const TriggerEvent& e) {
  if(e.timeBarrier > this->tickCount()) {
    triggerEvent(std::move(e));
    return;
    }

  bool emitted = wobj.execTriggerEvent(e);
  if(!emitted) {
    emitted = wsound.execTriggerEvent(e);
    }

  if(!emitted) {
    if(e.target=="EVT_LEFT_ROOM_01_TRAP_MOVER_FOR_DMG_MASTER" ||
       e.target=="EVT_LEFT_UP_01_TOGGLE_TRIGGER_01" ||
       e.target=="EVT_RIGHT_ROOM_01_SPAWN_ROT_02_SOUND" ||
       e.target=="NULL")
      return; // known problem on dragonisland.zen, skip for now
    Tempest::Log::d("unable to process trigger: \"",e.target,"\"");
    }
  }

void World::enableDefTrigger(AbstractTrigger& t) {
  wobj.enableDefTrigger(t);
  }

void World::enableTicks(AbstractTrigger& t) {
  wobj.enableTicks(t);
  }

void World::disableTicks(AbstractTrigger& t) {
  wobj.disableTicks(t);
  }

void World::setCurrentCs(CsCamera* cs) {
  wobj.setCurrentCs(cs);
  }

CsCamera* World::currentCs() const {
  return wobj.currentCs();
  }

bool World::isCutsceneLock() const {
  if(auto cs = wobj.currentCs())
    if(!cs->isPlayerMovable())
      return true;
  return game.script()->isCutsceneLock();
  }

void World::enableCollizionZone(CollisionZone& z) {
  wobj.enableCollizionZone(z);
  }

void World::disableCollizionZone(CollisionZone& z) {
  wobj.disableCollizionZone(z);
  }

void World::triggerChangeWorld(std::string_view world, std::string_view wayPoint) {
  game.changeWorld(world,wayPoint);
  }

bool World::triggerChangeLevel(std::string_view world, std::string* triggerName, std::string* startVob) {
  return npcPlayer && wobj.triggerChangeLevel(*npcPlayer,world,triggerName,startVob);
  }

void World::setMobRoutine(gtime time, std::string_view scheme, int32_t state) {
  wobj.setMobRoutine(time,scheme,state);
  }

void World::setObjectRoutine(gtime time, std::string_view object, int32_t state) {
  wobj.setObjectRoutine(time,object,state);
  }

void World::marchInteractives(DbgPainter &p) const {
  wobj.marchInteractives(p);
  }

void World::marchPoints(DbgPainter& p) const {
  wmatrix->marchPoints(p);
  }

void World::marchCsCameras(DbgPainter& p) const {
  wobj.marchCsCameras(p);
  }

void World::drawVobBoxNpcNear(DbgPainter& p) const {
  wobj.drawVobBoxNpcNear(p);
  }

AiOuputPipe *World::openDlgOuput(Npc &player, Npc &npc) {
  return game.openDlgOuput(player,npc);
  }

void World::aiOutputSound(Npc &player, std::string_view msg) {
  wsound.aiOutput(player.position(),msg);
  }

bool World::isInDialog() const {
  return game.isInDialog();
  }

bool World::isTargeted(Npc& npc) {
  return wobj.isTargeted(npc);
  }

Npc *World::addNpc(std::string_view name, std::string_view at) {
  size_t id = script().findSymbolIndex(name);
  if(id==size_t(-1))
    return nullptr;
  return wobj.addNpc(id,at);
  }

Npc *World::addNpc(size_t npcInstance, std::string_view at) {
  return wobj.addNpc(npcInstance,at);
  }

Npc* World::addNpc(size_t npcInstance, const Tempest::Vec3& at) {
  return wobj.addNpc(npcInstance,at);
  }

void World::removeNpc(Npc& npc) {
  return wobj.removeNpc(npc);
  }

Item *World::addItem(size_t itemInstance, std::string_view at) {
  return wobj.addItem(itemInstance,at);
  }

Item* World::addItem(const zenkit::VItem& vob) {
  return wobj.addItem(vob);
  }

Item* World::addItem(size_t itemInstance, const Tempest::Vec3& pos) {
  return wobj.addItem(itemInstance, pos);
  }

Item* World::addItemDyn(size_t itemInstance, const Tempest::Matrix4x4& pos, size_t owner) {
  return wobj.addItemDyn(itemInstance, pos, owner);
  }

std::unique_ptr<Item> World::takeItem(Item &it) {
  return wobj.takeItem(it);
  }

void World::removeItem(Item& it) {
  wobj.removeItem(it);
  }

size_t World::hasItems(std::string_view tag, size_t itemCls) {
  return wobj.hasItems(tag,itemCls);
  }

Bullet& World::shootSpell(const Item &itm, const Npc &npc, const Npc *target) {
  Tempest::Vec3   dir     = {1.f,0.f,0.f};
  auto            pos     = npc.collosionCenter();
  const VisualFx* vfx     = script().spellVfx(itm.spellId());
  float           tgRange = vfx==nullptr ? 0 : vfx->emTrjTargetRange;

  if(target!=nullptr) {
    auto tgPos = target->collosionCenter();
    if(vfx!=nullptr && !vfx->emTrjOriginNode.empty()) {
      pos = npc.mapBone(vfx->emTrjOriginNode);
      }
    if(vfx!=nullptr && !vfx->emTrjTargetNode.empty()) {
      tgPos = target->mapBone(vfx->emTrjTargetNode);
      }
    dir = tgPos-pos;
    } else {
    float a = npc.rotationRad();
    dir.x = std::cos(a);
    dir.z = std::sin(a);
    pos  = npc.mapWeaponBone();
    }

  const auto fly = vfx==nullptr ? VisualFx::Flight() : vfx->flight();
  auto& b = wobj.shootBullet(itm, pos, dir, tgRange, fly.speed>0 ? fly.speed : DynamicWorld::spellSpeed, npc.spellParticles());
  b.setTarget(target,fly.homing);
  return b;
  }

void World::shootEffect(const VisualFx& vfx, Npc& npc, const Npc& target, int32_t damage, int32_t damageType) {
  const auto pos = vfx.emTrjOriginNode.empty() ? npc.collosionCenter()    : npc.mapBone(vfx.emTrjOriginNode);
  const auto to  = vfx.emTrjTargetNode.empty() ? target.collosionCenter() : target.mapBone(vfx.emTrjTargetNode);
  if((to-pos).length()<=0.f)
    return;

  DamageCalculator::Damage dmg = {};
  for(size_t i=0; i<zenkit::DamageType::NUM; ++i)
    if((damageType&(1<<i))!=0)
      dmg[i] = damage;

  // spell id of an effect without a spell is zero, same as in oCVisualFX
  const auto fly = vfx.flight();
  auto& b = wobj.shootEffect(vfx,0,pos,to-pos,fly.speed>0 ? fly.speed : DynamicWorld::spellSpeed);
  b.setOrigin(&npc);
  b.setTarget(&target,fly.homing);
  b.setVictim(&target);
  b.setDamage(dmg);
  b.setDamageType(damageType);
  }

Bullet& World::shootBullet(const Item &itm, const Npc &npc, const Npc *target, const Interactive* inter) {
  Tempest::Vec3 dir = {1.f,0.f,0.f};
  auto          pos = npc.mapWeaponBone();

  if(target!=nullptr) {
    dir = target->collosionCenter() - pos;

    float lxz   = std::sqrt(dir.x*dir.x+0*0+dir.z*dir.z);
    float speed = DynamicWorld::bulletSpeed;
    float t     = lxz/speed;

    dir/=t;
    dir.y += 0.5f*DynamicWorld::gravity*t;
    } else
  if(inter!=nullptr) {
    auto  tgPos = inter->position();
    dir = tgPos-pos;

    float lxz   = std::sqrt(dir.x*dir.x+0*0+dir.z*dir.z);
    float speed = DynamicWorld::bulletSpeed;
    float t     = lxz/speed;

    dir/=t;
    dir.y += 0.5f*DynamicWorld::gravity*t;
    } else {
    float a = npc.rotationRad();
    dir.x = std::cos(a);
    dir.z = std::sin(a);
    }

  auto& b = wobj.shootBullet(itm, pos, dir, 0, DynamicWorld::bulletSpeed);
  return b;
  }

void World::sendPassivePerc(Npc &self, Npc &other, int32_t perc) {
  wobj.sendPassivePerc(self,other,nullptr,nullptr,perc);
  }

void World::sendPassivePerc(Npc& self, Npc& other, Npc& victim, int32_t perc) {
  wobj.sendPassivePerc(self,other,&victim,nullptr,perc);
  }

void World::sendPassivePerc(Npc& self, Npc& other, Npc& victim, Item& item, int32_t perc) {
  wobj.sendPassivePerc(self,other,&victim,&item,perc);
  }

void World::sendPassivePerc(Npc &self, Npc &other, Item& item, int32_t perc) {
  wobj.sendPassivePerc(self,other,nullptr,&item,perc);
  }

void World::sendImmediatePerc(Npc& self, Npc& other, Npc& victim, int32_t perc) {
  wobj.sendImmediatePerc(self,other,victim,nullptr,perc);
  }

void World::sendImmediatePerc(Npc& self, Npc& other, Npc& victim, Item& item, int32_t perc) {
  wobj.sendImmediatePerc(self,other,victim,&item,perc);
  }

void World::addWeaponHitEffect(Npc& src, const Bullet* srcArrow, Npc& reciver) {
  auto p0 = src.centerPosition();
  auto p1 = reciver.centerPosition();

  Tempest::Matrix4x4 pos;
  pos.identity();
  pos.translate((p0+p1)*0.5f);

  const char* armor = "FL";
  if(auto a = reciver.currentArmor()) {
    auto m = ItemMaterial(a->handle().material);
    // NOTE: in vanilla only those sfx are defined for armor
    if(m==ItemMaterial::MAT_METAL || m==ItemMaterial::MAT_WOOD)
      armor = materialTag(m);
    }

  if(srcArrow!=nullptr && !srcArrow->isSpell()) {
    auto m = ItemMaterial(srcArrow->itemMaterial());
    addHitEffect(materialTag(m),armor,"IAM",pos);
    return;
    }

  if(auto w = src.inventory().activeWeapon()) {
    auto m = ItemMaterial(w->handle().material);
    addHitEffect(materialTag(m),armor,"IAM",pos);
    return;
    }

  if(src.isMonster())
    addHitEffect("JA",armor,"MAM",pos); else
    addHitEffect("FI",armor,"MAM",pos);
  }

void World::addBlood(Npc& src, Npc& reciver, int32_t damage) {
  // Gothic2.exe 0x66f84c, oCNpc::OnDamage_Effects_Start
  const int32_t detail = Gothic::settingsGetI("GAME","bloodDetail");
  if(detail<=0 || damage<=0 || reciver.isImmortal() || &src==&reciver)
    return;

  auto&        gv = script().guildVal();
  const size_t g  = reciver.guild();
  if(g>=zenkit::IGuildValues::count || gv.blood_disabled[g]!=0)
    return;

  // 0x6a5580: people have no values in the scripts, the engine has its own
  const int32_t    maxDist = gv.blood_max_distance[g]!=0 ? gv.blood_max_distance[g] : 1000;
  const int32_t    amount  = gv.blood_amount[g]!=0       ? gv.blood_amount[g]       : 10;
  const bool       flow    = gv.blood_flow[g]!=0;
  std::string_view emitter = gv.blood_emitter[g].empty() ? "PFX_BLOOD"        : std::string_view(gv.blood_emitter[g]);
  std::string_view texture = gv.blood_texture[g].empty() ? "ZBLOODSPLAT2.TGA" : std::string_view(gv.blood_texture[g]);

  const auto  center = reciver.centerPosition();
  Tempest::Vec3 away = center-src.centerPosition();
  away.y = 0;
  away   = away.length()>1.f ? Tempest::Vec3::normalize(away) : Tempest::Vec3(1,0,0);

  if(Gothic::inst().loadParticleFx(emitter,true)!=nullptr) {
    const auto side = Tempest::Vec3(-away.z,0,away.x);
    const auto at   = center - away*20.f + Tempest::Vec3(0,20,0);
    Tempest::Matrix4x4 pos;
    pos.identity();
    pos.set(0,0, away.x); pos.set(0,1, away.y); pos.set(0,2, away.z);
    pos.set(2,0, side.x); pos.set(2,1, side.y); pos.set(2,2, side.z);
    pos.set(3,0, at.x);   pos.set(3,1, at.y);   pos.set(3,2, at.z);
    Effect e(addPfxView(emitter), "");
    e.setObjMatrix(pos);
    e.setActive(true);
    runEffect(std::move(e),150); // PFX_BLOOD has no duration
    }
  if(detail<2)
    return;

  auto constant = [this](std::string_view name, int32_t def) {
    auto* sym = script().getVm().find_symbol_by_name(name);
    const int32_t v = sym!=nullptr && sym->type()==zenkit::DaedalusDataType::INT ? sym->get_int() : 0;
    return v>0 ? v : def;
    };
  static const float minSize = 22.f, maxSize = 200.f;
  const int32_t dmg  = std::min(damage, constant("BLOOD_DAMAGE_MAX",200));
  const float   size = 100.f*float(amount*dmg)/float(constant("BLOOD_SIZE_DIVISOR",1000)); // a script unit is a meter
  auto rnd = [this](float a, float b) { return a+(b-a)*float(script().rand(1000))/999.f; };

  // a wall behind
  const auto wall = physic()->ray(center, center+away*float(std::min(maxDist,250)));
  if(wall.hasCol && std::abs(wall.n.y)<0.5f)
    wview->blood().add(wall.v, wall.n, std::clamp(size*rnd(0.7f,1.f),minSize,maxSize*0.6f), texture, false);

  // the ground
  const auto side = Tempest::Vec3(-away.z,0,away.x);
  const auto land = physic()->landRay(center + away*rnd(10,70) + side*rnd(-40,40), 1000);
  if(land.hasCol && land.n.y>0.5f)
    wview->blood().add(land.v, land.n, std::clamp(size*rnd(0.9f,1.1f),minSize,maxSize), texture, flow && detail>=3);
  }

void World::addBurnMark(const Tempest::Vec3& pos, const Tempest::Vec3& normal, float size, std::string_view texture) {
  // Gothic2.exe 0x5d276f: alpha falls from 255 by the fade speed in a millisecond, 0.015 for this mark
  if(size>0)
    wview->blood().addMark(pos, normal, size, Resources::loadTexture(texture), BloodFx::Multiply, 17.f);
  }

void World::addLandHitEffect(ItemMaterial src, zenkit::MaterialGroup reciver, const Tempest::Matrix4x4& pos, float volumeMul) {
  // IHI - item hits item
  // IHL - Item hits Level
  addHitEffect(materialTag(src),materialTag(reciver),"IHL",pos,volumeMul);
  }

void World::addWeaponBlkEffect(ItemMaterial src, ItemMaterial reciver, const Tempest::Matrix4x4& pos) {
  // IAI - item attacks item
  addHitEffect(materialTag(src),materialTag(reciver),"IAI",pos);
  }

void World::addHitEffect(std::string_view src, std::string_view dst, std::string_view scheme, const Tempest::Matrix4x4& pos, float volumeMul) {
  Tempest::Vec3 pos3;
  pos.project(pos3);

  string_frm sound("CS_",scheme,'_',src,'_',dst);
  addSound(WorldSound::T_Regular, sound, pos3, 2500.f, false, volumeMul);

  string_frm buf("CPFX_",scheme,'_',src,'_',dst);
  if(Gothic::inst().loadParticleFx(buf,true)==nullptr) {
    if(dst=="ME")
      buf = string_frm("CPFX_",scheme,"_METAL");
    else if(dst=="WO")
      buf = string_frm("CPFX_",scheme,"_WOOD");
    else if(dst=="ST")
      buf = string_frm("CPFX_",scheme,"_STONE");
    else
      return;
    }
  if(Gothic::inst().loadParticleFx(buf,true)==nullptr)
    return;

  Effect e(addPfxView(buf), "");
  e.setObjMatrix(pos);
  e.setActive(true);
  runEffect(std::move(e));
  }

bool World::isInSfxRange(const Tempest::Vec3& pos) const {
  return wsound.isInListenerRange(pos,WorldSound::talkRange);
  }

bool World::canSeeSoundSource(const Tempest::Vec3& pos) const {
  return wsound.canSeeSource(pos);
  }

bool World::isInPfxRange(const Tempest::Vec3& p) const {
  return wview->isInPfxRange(p);
  }

Sound World::addDlgSound(const Tempest::Sound& snd, const Tempest::Vec3& pos, float range) {
  auto sfx = wsound.addDlgSound(snd,pos,range);
  sfx.play();
  return sfx;
  }

bool World::enableMusicZone(std::string_view name, bool enabled) {
  return wsound.enableMusicZone(name,enabled);
  }

void World::addTrigger(AbstractTrigger* trigger) {
  wobj.addTrigger(trigger);
  }

void World::addInteractive(Interactive* inter) {
  wobj.addInteractive(inter);
  }

void World::addStartPoint(const Tempest::Vec3& pos, const Tempest::Vec3& dir, std::string_view name) {
  wmatrix->addStartPoint(pos,dir,name);
  }

void World::addFreePoint(const Tempest::Vec3& pos, const Tempest::Vec3& dir, std::string_view name) {
  wmatrix->addFreePoint(pos,dir,name);
  }

void World::addSound(const zenkit::VirtualObject& vob) {
  if(vob.type==zenkit::VirtualObjectType::zCVobSound || vob.type==zenkit::VirtualObjectType::zCVobSoundDaytime) {
    wsound.addSound(reinterpret_cast<const zenkit::VSound&>(vob));
    }
  else if(vob.type==zenkit::VirtualObjectType::oCZoneMusic) {
    wsound.addZone(reinterpret_cast<const zenkit::VZoneMusic&>(vob));
    }
  else if(vob.type==zenkit::VirtualObjectType::oCZoneMusicDefault) {
    wsound.setDefaultZone(reinterpret_cast<const zenkit::VZoneMusicDefault&>(vob));
    }
  }

void World::addSound(WorldSound::SoundType type, std::string_view s, const Tempest::Vec3& pos, float range,
                     bool freeSlot, float volumeMul, const Npc* source) {
  if(type == WorldSound::T_3D) {
    addSoundHandle(type, s, pos, range, freeSlot, volumeMul);
    return;
    }

  if(range <= 0.f)
    range = 3500.f;

  if(!wsound.isInListenerRange(pos, range))
    return;
  if(freeSlot && !wsound.hasFreeSoundSlot(std::string(s)))
    return;

  Gothic::inst().emitWorldSound(type, s, pos, range, freeSlot, volumeMul, nullptr, source);
  }

void World::stopSound(const Npc* source, bool freeSlot) {
  // the sound may still be loading
  if(!wsound.stopSound(source,freeSlot))
    Gothic::inst().cancelWorldSound(source,freeSlot);
  }

Sound World::addSound(WorldSound::SoundType type, const Tempest::Sound& s, const Tempest::Vec3& pos, float range,
                     bool freeSlot, std::string_view slot, float volumeMul, bool loop, const Npc* source) {
  return wsound.addSound(type, s, pos, range, freeSlot, slot, volumeMul, loop, source);
  }

Sound World::addSoundHandle(WorldSound::SoundType type, std::string_view s, const Tempest::Vec3& pos, float range,
                            bool freeSlot, float volumeMul) {
  if(range <= 0.f)
    range = 3500.f;

  if(!wsound.isInListenerRange(pos, range))
    return Sound();
  if(freeSlot && !wsound.hasFreeSoundSlot(std::string(s)))
    return Sound();

  return Gothic::inst().emitWorldSound(type, s, pos, range, freeSlot, volumeMul, this);
  }

void World::invalidateVobIndex() {
  wobj.invalidateVobIndex();
  }

const zenkit::IFocus& World::searchPolicy(const Npc& pl, TargetCollect& collAlgo, TargetType& collType, WorldObjects::SearchFlg& opt) const {
  opt      = WorldObjects::NoFlg;
  collAlgo = TARGET_COLLECT_FOCUS;
  collType = TARGET_TYPE_ALL;

  switch(pl.weaponState()) {
    case WeaponState::Fist:
    case WeaponState::W1H:
    case WeaponState::W2H:
      opt = WorldObjects::NoDeath;
      return game.script()->focusMelee();
    case WeaponState::Bow:
    case WeaponState::CBow:
      opt = WorldObjects::SearchFlg(WorldObjects::NoDeath | WorldObjects::NoUnconscious);
      return game.script()->focusRange();
    case WeaponState::Mage:{
      if(auto weapon = pl.inventory().activeWeapon()) {
        int32_t id  = weapon->spellId();
        auto&   spl = script().spellDesc(id);
        collAlgo = TargetCollect(spl.target_collect_algo);
        collType = TargetType(spl.target_collect_type);
        }
      opt = WorldObjects::SearchFlg(WorldObjects::NoDeath | WorldObjects::NoUnconscious);
      return game.script()->focusMage();
      }
    case WeaponState::NoWeapon:
      return game.script()->focusNorm();
    }
  return game.script()->focusNorm();
  }

void World::triggerOnStart(bool firstTime) {
  wobj.triggerOnStart(firstTime);
  }

const WayPoint *World::findPoint(std::string_view name, bool inexact) const {
  return wmatrix->findPoint(name,inexact);
  }

const WayPoint* World::findWayPoint(std::string_view name) const {
  return wmatrix->findWayPoint(name);
  }

const WayPoint* World::findWayPoint(const Tempest::Vec3& pos) const {
  return wmatrix->findWayPoint(pos,[](const WayPoint&){ return true; });
  }

const WayPoint* World::findWayPoint(const Tempest::Vec3& pos, const std::function<bool(const WayPoint&)>& f) const {
  return wmatrix->findWayPoint(pos,f);
  }

const WayPoint* World::findWayPoint(const Tempest::Vec3& pos, std::string_view name) const {
  return wmatrix->findWayPoint(pos,name);
  }

const WayPoint* World::findFreePoint(const Npc &npc, std::string_view name) const {
  const auto pos = npc.centerPosition();
  if(auto p = npc.currentWayPoint()){
    // the point can be far away, if npc was moved by script
    if(p->isFreePoint() && p->checkName(name) && wmatrix->isInRange(pos,*p)) {
      return p;
      }
    }

  return wmatrix->findFreePoint(pos,name,[&npc](const WayPoint& wp) -> bool {
    if(wp.isLocked())
      return false;
    if(!npc.canRayHitPoint(Tempest::Vec3(wp.pos.x,wp.pos.y+10,wp.pos.z)))
      return false;
    return true;
    });
  }

const WayPoint* World::findFreePoint(const Tempest::Vec3& pos, std::string_view name) const {
  return wmatrix->findFreePoint(pos,name,[](const WayPoint& wp) -> bool {
    if(wp.isLocked())
      return false;
    return true;
    });
  }

const WayPoint* World::findNextFreePoint(const Npc &npc, std::string_view name) const {
  auto pos = npc.centerPosition();
  auto cur = npc.currentWayPoint();
  if(cur!=nullptr && !cur->checkName(name)) {
    cur = nullptr;
    }
  auto filter = [&](const WayPoint& wp) {
    if(wp.isLocked() || &wp==cur)
      return false;
    if(!npc.canRayHitPoint(Tempest::Vec3(wp.pos.x,wp.pos.y+10,wp.pos.z)))
      return false;
    return true;
    };
  auto wp  = wmatrix->findFreePoint(pos, name, filter);
  return wp;
  }

const WayPoint* World::findNextWayPoint(const Npc &npc) const {
  auto pos     = npc.centerPosition();
  auto nearest = npc.currentWayPoint();
  if(nearest==nullptr || nearest->isFreePoint()) {
    nearest = findWayPoint(pos);
    }
  auto filter  = [&](const WayPoint& wp) {
    if(!npc.canRayHitPoint(Tempest::Vec3(wp.pos.x,wp.pos.y+10,wp.pos.z)))
      return false;
    return nearest != &wp;
    };
  return nearest ? findWayPoint(pos, filter) : nullptr;
  }

const WayPoint *World::findNextPoint(const WayPoint &pos) const {
  return wmatrix->findNextPoint(pos.position());
  }

const WayPoint& World::startPoint() const {
  return wmatrix->startPoint();
  }

const WayPoint& World::deadPoint() const {
  return wmatrix->deadPoint();
  }

void World::detectNpcNear(std::function<void (Npc &)> f) {
  wobj.detectNpcNear(f);
  }

void World::detectNpc(const Tempest::Vec3& p, const float r, const std::function<void(Npc&)>& f) {
  wobj.detectNpc(p.x,p.y,p.z,r,f);
  }

void World::detectItem(const Tempest::Vec3& p, const float r, const std::function<void(Item&)>& f) {
  wobj.detectItem(p.x,p.y,p.z,r,f);
  }

WayPath World::wayTo(const Npc &npc, const WayPoint &end) const {
  const auto npcPos = npc.centerPosition();

  auto begin = npc.currentWayPoint();
  if(begin==&end && MoveAlgo::isClose(npc,end)) {
    return WayPath();
    }
  if(begin==&end && !end.isConnected() && npc.canRayHitPoint(end.position()+Tempest::Vec3(0,10,0))) {
    WayPath ret;
    ret.add(end);
    return ret;
    }
  if(begin && begin->isConnected() && MoveAlgo::isClose(npc,*begin)) {
    return wmatrix->wayTo(&begin,1,npcPos,end);
    }
  auto near = wmatrix->findWayPoint(npcPos, [&npc](const WayPoint &wp) {
    if(!npc.canRayHitPoint(wp.pos))
      return false;
    return true;
    });

  if(near==nullptr) {
    // fallback to any closest point
    near = wmatrix->findWayPoint(npcPos, [](const WayPoint &wp) { return true; });
    }

  if(MoveAlgo::isClose(npc,*near) && near==&end)
    return WayPath();

  std::vector<const WayPoint*> wpoint;
  wpoint.push_back(near);
  for(auto& i:near->connections()) {
    auto p = i.point->position();
    if(npc.canRayHitPoint(Tempest::Vec3(p.x,p.y+10,p.z)))
      wpoint.push_back(i.point);
    }

  return wmatrix->wayTo(wpoint.data(),wpoint.size(),npcPos,end);
  }

GameScript& World::script() const {
  return *game.script();
  }

const VersionInfo& World::version() const {
  return game.version();
  }

void World::assignRoomToGuild(std::string_view r, int32_t guildId) {
  auto room = std::string(r);
  for(auto& i:room)
    i = char(std::toupper(i));

  if(auto rx=portalAt(room)){
    rx->guild=guildId;
    return;
    }

  Tempest::Log::d("room not found: ",room);
  }

int32_t World::guildOfRoom(const Tempest::Vec3& pos) {
  std::string_view tg = roomAt(pos);
  if(auto room=portalAt(tg)) {
    if(room->guild==GIL_PUBLIC) //FIXME: proper portal implementation
      return room->guild;
    }
  return GIL_NONE;
  }

int32_t World::guildOfRoom(std::string_view portalName) {
  size_t b = portalName.find(':');
  if(b==std::string::npos)
    return -1;
  b++;

  size_t e=portalName.find('_');
  if(e==std::string::npos || b>e)
    return -1;

  auto name = portalName.substr(b,e-b);

  for(size_t i=0;i<bsp.sectors.size();++i) {
    auto& s = bsp.sectors[i].name;
    if(s==name)
      return bsp.sectorsData[i].guild;
    }
  return GIL_NONE;
  }
