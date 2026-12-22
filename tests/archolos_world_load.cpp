#include <zenkit/Vfs.hh>
#include <zenkit/World.hh>
#include <iostream>

int main(int argc, char** argv) {
  if(argc<3)
    return 2;
  zenkit::Vfs vfs;
  vfs.mount_disk(argv[1]);
  for(int i=2;i<argc;++i) {
    auto entry = vfs.find(argv[i]);
    if(!entry)
      return 3;
    auto input = entry->open_read();
    zenkit::World world;
    world.load(input.get(),zenkit::GameVersion::GOTHIC_2);
    const auto& mesh = world.world_mesh;
    std::cout << argv[i] << " materials=" << mesh.materials.size()
              << " vertices=" << mesh.vertices.size() << " roots=" << world.world_vobs.size() << std::endl;
    if(mesh.materials.empty() || mesh.vertices.empty() || !world.way_net)
      return 4;
    }
  }
