#include "game/compatibility/archolos/media.h"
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
  // Raw LeGo CALL SI argument and the bytes expected by the Russian font.
  assert(Archolos::decodeAiText(R"(\xcd\xee\xe2\xee\xe5\_\xe7\xe0\xe4\xe0\xed\xe8\xe5:\_\xcf\xee\xe4\_\xef\xe0\xeb\xf3\xe1\xee\xe9)")==
         "\xcd\xee\xe2\xee\xe5\x20\xe7\xe0\xe4\xe0\xed\xe8\xe5\x3a\x20\xcf\xee\xe4\x20\xef\xe0\xeb\xf3\xe1\xee\xe9");
  assert(Archolos::decodeAiText(R"(\xA8\_\xb8)")=="\xa8 \xb8");
  assert(Archolos::decodeAiText(R"(\\xcd)") == R"(\xcd)");
  assert(Archolos::decodeAiText(R"(\xF\xgg)") == R"(\xF\xgg)");
  assert(Archolos::menuMusic([](std::string_view){return true;})=="02.ogg");
  assert(Archolos::menuMusic([](std::string_view f){return f!="02.ogg";})=="02.oga");
  assert(Archolos::menuMusic([](std::string_view f){return f!="ARCHOLOS_MAINLAND.ZEN";}).empty());
  assert(Archolos::musicRequest("").empty());
  assert(Archolos::musicFile("03.ogg",[](auto&){return false;}).empty());
  assert(Archolos::musicFile("03.wav",[](auto&){return false;})=="03.wav");
  assert(Archolos::musicZoneField(true,true)==std::string_view("MUSICZONE.NIGHTFIGHT"));
  assert(Archolos::musicZoneField(false,false)==std::string_view("MUSICZONE.DAY"));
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
      auto file = Archolos::musicFile(Archolos::musicRequest(stem),exists);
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
