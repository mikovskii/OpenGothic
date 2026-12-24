#include "soundfx.h"

#include <Tempest/Log>
#include <cctype>

#include "game/definitions/sounddefinitions.h"
#include "resources.h"
#include "utils/fileext.h"
#include "utils/string_frm.h"

SoundFx::SoundFx(const SoundDefinitions& sfxDef, std::string_view name) {
  loadVariants(sfxDef, name);
  if(!inst.empty())
    return;

  std::string upper(name);
  for(auto& ch : upper)
    ch = char(std::toupper(static_cast<unsigned char>(ch)));
  if(upper != name)
    loadVariants(sfxDef, upper);

  if(inst.empty() && FileExt::hasExt(upper, "WAV") && Resources::hasFile(upper))
    inst.push_back({upper, 1.f/127.f});

  // Sound vob can name a wave without extension and without a C_SFX instance
  if(inst.empty() && sfxDef.find(upper)==nullptr && FileExt::hasExt(upper, nullptr)) {
    auto wav = upper + ".WAV";
    if(Resources::hasFile(wav))
      inst.push_back({std::move(wav)});
    }

  if(inst.empty())
    Tempest::Log::d("unable to load sound fx: ", upper);
  }

void SoundFx::loadVariants(const SoundDefinitions& sfxDef, std::string_view name) {
  if(auto* sfx = sfxDef.find(name); sfx != nullptr && !sfx->file.empty())
    inst.push_back({sfx->file, float(sfx->vol)/127.f, sfx->loop != 0});

  for(int i = 1; i < 100; ++i) {
    auto* sfx = sfxDef.find(string_frm(name, "_A", i));
    if(sfx == nullptr)
      break;
    if(!sfx->file.empty())
      inst.push_back({sfx->file, float(sfx->vol)/127.f, sfx->loop != 0});
    }
  }
