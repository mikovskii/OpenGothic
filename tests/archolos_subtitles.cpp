#include "game/compatibility/archolos/subtitles.h"
#include <zenkit/Vfs.hh>
#include <zenkit/Stream.hh>
#include <cassert>
#include <iostream>

int main(int argc, char** argv) {
  if(argc!=3)
    return 2;
  assert(Archolos::subtitleFile("INTROKM.bik")=="INTROKM.SRT");
  assert(Archolos::subtitleFile("OUTROKM")=="OUTROKM.SRT");
  zenkit::Vfs vfs;
  vfs.mount_disk(argv[1]);
  vfs.mount_disk(argv[2]);
  zenkit::DaedalusScript script;
  script.load(vfs.find("GOTHIC.DAT")->open_read().get());
  for(auto name:{"INTROKM.SRT","OUTROKM.SRT"}) {
    auto input = vfs.find(name)->open_read();
    input->seek(0,zenkit::Whence::END);
    std::string data(input->tell(),' ');
    input->seek(0,zenkit::Whence::BEG);
    assert(input->read(data.data(),data.size())==data.size());
    auto cues = Archolos::videoCues(data,script);
    assert(cues.size()==(name[0]=='I' ? 18u : 4u));
    assert(Archolos::videoText(cues,0).empty());
    for(auto& c:cues) {
      assert(c.text.find_first_of("$")==std::string::npos);
      assert(Archolos::videoText(cues,c.begin)==c.text);
      assert(Archolos::videoText(cues,c.end-1)==c.text);
      assert(Archolos::videoText(cues,c.end)!=c.text);
      }
    if(name[0]=='I') {
      assert(cues.front().begin==11557 && cues.front().end==15904);
      assert(cues.front().text.starts_with("\xca\xee\xf0\xee\xeb"));
      }
    std::cout << name << " cues=" << cues.size() << std::endl;
    }
  }
