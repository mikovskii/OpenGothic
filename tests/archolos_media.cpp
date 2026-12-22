#include "game/compatibility/archolosmedia.h"
#include <Tempest/MemReader>
#include <Tempest/Sound>
#include <zenkit/Vfs.hh>
#include <zenkit/Stream.hh>
#include <cassert>
#include <iostream>

int main(int argc, char** argv) {
  if(argc!=2)
    return 2;
  assert(Archolos::decodeAiText(R"(Новое\_задание:\_Под\_палубой)")=="Новое задание: Под палубой");
  assert(Archolos::musicFile("02",[](auto&){return true;})=="02.ogg");
  assert(Archolos::musicFile("03",[](auto&){return false;}).empty());
  zenkit::Vfs vfs;
  vfs.mount_disk(argv[1]);
  auto exists = [&](const std::string& file){ return vfs.find(file)!=nullptr; };
  size_t decoded = 0, silent = 0;
  auto visit = [&](auto& self, const zenkit::VfsNode& dir) -> void {
    for(auto& child:dir.children()) {
      if(child.type()==zenkit::VfsNodeType::DIRECTORY) {
        self(self,child);
        continue;
        }
      auto name = child.name();
      if(!name.ends_with(".OGA"))
        continue;
      auto stem = name.substr(0,name.size()-4);
      auto file = Archolos::musicFile(stem,exists);
      assert(!file.empty());
      auto stream = vfs.find(file)->open_read();
      stream->seek(0,zenkit::Whence::END);
      std::vector<char> bytes(stream->tell());
      stream->seek(0,zenkit::Whence::BEG);
      if(stream->read(bytes.data(),bytes.size())!=bytes.size())
        throw std::runtime_error(file);
      Tempest::MemReader input(bytes.data(),bytes.size());
      Tempest::Sound sound(input);
      if(Archolos::silenceTrack(file)) {
        assert(sound.timeLength()==0);
        ++silent;
        continue;
        }
      assert(sound.timeLength()>0);
      if(stem=="02" || stem=="03" || stem=="12")
        std::cout << file << " " << sound.timeLength() << " ms" << std::endl;
      ++decoded;
      }
    };
  visit(visit,vfs.root());
  std::cout << decoded << " Vorbis tracks decoded\n";
  return decoded==70 && silent==1 ? 0 : 1;
  }
