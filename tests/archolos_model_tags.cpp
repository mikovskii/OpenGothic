#include <zenkit/Logger.hh>
#include <zenkit/ModelScript.hh>
#include <zenkit/Stream.hh>
#include <zenkit/Vfs.hh>
#include <cassert>
#include <iostream>

int main(int argc,char** argv) {
  if(argc!=4)
    return 2;
  size_t diagnostics=0, badEvents=0, scripts=0, tags=0, animations=0, songs=0;
  zenkit::Logger::set(zenkit::LogLevel::WARNING,[&](auto,const char*,const char* msg) {
    if(std::string_view(msg).find("f590")!=std::string_view::npos)
      ++diagnostics;
    if(std::string_view(msg).find("f5a3")!=std::string_view::npos || std::string_view(msg).find("MdsEventType")!=std::string_view::npos)
      ++badEvents;
    });
  for(int i=1;i<argc;++i) {
    zenkit::Vfs vfs;
    vfs.mount_disk(argv[i]);
    auto visit = [&](auto& recurse,const zenkit::VfsNode& dir) -> void {
      for(auto& child:dir.children()) {
        if(child.type()==zenkit::VfsNodeType::DIRECTORY) {
          recurse(recurse,child);
          continue;
          }
        if(!child.name().ends_with(".MSB"))
          continue;
        auto input = child.open_read();
        zenkit::ModelScript model;
        model.load(input.get());
        ++scripts;
        tags += model.model_tags.size();
        animations += model.animations.size();
        // Slot number of the original engine: Npc::stopSound(0) has to find the flute songs.
        for(auto& a:model.animations)
          if(a.name.starts_with("R_FLUTE_SONG_"))
            for(auto& e:a.sfx) {
              assert(!e.empty_slot);
              ++songs;
              }
        for(auto& t:model.model_tags)
          assert(!t.bone.empty());
        if(child.name()=="BEAR.MSB" && i==1) {
          assert(!model.model_tags.empty() && model.model_tags.front().bone=="BIP01 JAW");
          assert(!model.animations.empty());
          }
        }
      };
    visit(visit,vfs.root());
    }
  zenkit::Logger::set_default(zenkit::LogLevel::WARNING);
  std::cout << "MSB scripts=" << scripts << " tags=" << tags << " animations=" << animations
            << " f590 diagnostics=" << diagnostics << " event diagnostics=" << badEvents << " flute songs=" << songs << std::endl;
  // Broken records of the mod itself, the original engine ignores them too: an empty event of LURKER in
  // every archive, DEF_DAM_MULTIPLIER of GSKELETON, an extra argument in HUMANS_MARVIN_DRINK.
  return tags==194 && songs>0 && diagnostics==0 && badEvents==9 ? 0 : 1;
  }
