#include "utils/fileext.h"
#include <zenkit/DaedalusScript.hh>
#include <zenkit/MultiResolutionMesh.hh>
#include <zenkit/Vfs.hh>
#include <zenkit/World.hh>
#include <zenkit/vobs/Sound.hh>
#include <cassert>
#include <iostream>
#include <set>

using namespace zenkit;

static std::string fixed(std::string name) {
  FileExt::fixMeshExt(name);
  return name;
  }

template<class F>
static void visit(const std::vector<std::shared_ptr<VirtualObject>>& vobs, const F& fn) {
  for(auto& i:vobs) {
    fn(*i);
    visit(i->children,fn);
    }
  }

int main(int argc, char** argv) {
  assert(argc==2);
  assert(fixed("A.3DS")=="A.3DS" && fixed("A.3DSM")=="A.3DS" && fixed("A.3ds ")=="A.3ds");
  assert(fixed("A.MDS")=="A.MDS" && fixed("FIRE.pfx")=="FIRE.pfx" && fixed("A.3D")=="A.3D" && fixed("A")=="A" && fixed("").empty());

  const std::filesystem::path data = argv[1];
  Vfs vfs;
  for(auto name:{"KM_Worlds.mod","KM_Meshes.mod","KM_Sound.mod","Sounds.vdf","Sounds_Addon.vdf","KM_ScriptsRU.mod","KM_Scripts.mod","Meshes.vdf","Meshes_Addon.vdf"})
    vfs.mount_disk(data/name,VfsOverwriteBehavior::OLDER);
  DaedalusScript sfx;
  sfx.load(vfs.find("SFX.DAT")->open_read().get());

  World world;
  world.load(vfs.find("ARCHOLOS_MAINLAND.ZEN")->open_read().get(),GameVersion::GOTHIC_2);
  size_t                meshes = 0, insects = 0;
  std::set<std::string> names;
  visit(world.world_vobs,[&](const VirtualObject& vob) {
    const bool daytime = vob.type==VirtualObjectType::zCVobSoundDaytime;
    if(vob.type==VirtualObjectType::zCVobSound || daytime) {
      std::vector<std::string> sounds = {static_cast<const VSound&>(vob).sound_name};
      if(daytime)
        sounds.push_back(static_cast<const VSoundDaytime&>(vob).sound_name2);
      for(auto& name:sounds) {
        if(name.empty() || sfx.find_symbol_by_name(name)!=nullptr || sfx.find_symbol_by_name(name+"_A1")!=nullptr)
          continue;
        assert(FileExt::hasExt(name,nullptr) && vfs.find(name+".WAV")!=nullptr);
        ++insects;
        }
      }
    if(vob.visual==nullptr || vob.visual->type!=VisualType::MULTI_RESOLUTION_MESH)
      return;
    auto name = fixed(vob.visual->name);
    if(name==vob.visual->name)
      return;
    FileExt::exchangeExt(name,"3DS","MRM");
    auto entry = vfs.find(name);
    assert(entry!=nullptr);
    MultiResolutionMesh mesh;
    mesh.load(entry->open_read().get());
    assert(!mesh.sub_meshes.empty());
    names.insert(name);
    ++meshes;
    });
  assert(meshes==14 && names.size()==6 && insects==4);
  std::cout << "Resolved " << meshes << " objects with malformed mesh names and " << insects << " sound sources\n";
  }
