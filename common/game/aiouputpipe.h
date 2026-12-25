#pragma once
#include <cstdint>
#include <string_view>

class Npc;

/// Where a line spoken outside of the dialog window is shown.
enum class SpeechPlace : uint8_t {
  Boards, // final boards: top, no name
  Scene,  // camera scene: top, can be skipped
  World,  // bottom of the screen
  };

class AiOuputPipe {
  public:
    virtual ~AiOuputPipe()=default;

    virtual bool output   (Npc& npc, Npc& target, std::string_view text, Npc* speaker)=0;
    virtual bool outputSvm(Npc& npc, Npc& target, std::string_view text)=0;
    virtual bool outputOv (Npc& npc, Npc& target, std::string_view text)=0;
    virtual bool printScr (Npc& npc, int time, std::string_view msg, int x,int y, std::string_view font)=0;

    virtual bool isFinished()=0;
    virtual bool close()=0;
  };
