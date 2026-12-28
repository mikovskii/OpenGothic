#pragma once

#include "engineadapter.h"

class Mem32;

namespace Compatibility {
class WorldBindings {
  public:
    using Actor = EngineAdapter::Actor;
    struct Reference {
      uint32_t address;
      uint64_t generation;
      bool worldOwned;
      };

    explicit WorldBindings(Mem32& mem) : mem(mem) {}
    void connect(std::unique_ptr<EngineAdapter> adapter, uint32_t world);
    void disconnect();
    bool connected() const { return engine!=nullptr; }
    Reference reference(uint32_t address) const { return {address,generation,owns(address)}; }
    bool owns(uint32_t address) const;
    bool stale(Reference ref) const {
      // Snapshot instances can be decoded before the adapter reconstructs the tables.
      return ref.generation!=generation && (ref.worldOwned || owns(ref.address));
      }

    void bindStatics();
    uint32_t bindWayNet();
    bool itemPosition(std::string_view name, Tempest::Vec3& pos) const;
    int search(uint32_t world, std::string name, uint32_t out);
    bool isStatic(uint32_t address) const;
    bool setStaticFlags(Reference ref, uint32_t flags);
    bool startAnimation(std::string_view vob, std::string_view anim) {
      return engine && engine->startAnimation(vob,anim);
      }

    bool teleport(const Actor& actor, std::string_view waypoint) {
      return engine && engine->teleport(actor,waypoint);
      }
    uint32_t insert(std::string_view visual, std::string_view waypoint, bool solid = false);
    bool erase(Reference ref);
    bool attach(Reference ref, const Actor& actor, std::string_view slot, int slotId);
    bool remove(const Actor& actor, std::string_view slot, int slotId);
    bool live(const Actor& actor) const { return engine && engine->live(actor); }
    std::vector<Actor> actors() const { return engine ? engine->actors() : std::vector<Actor>(); }
    Actor partner() const;

  private:
    Mem32& mem;
    std::unique_ptr<EngineAdapter> engine;
    uint64_t generation = 1;
    uint32_t world = 0;
    uint32_t staticBase = 0, staticBytes = 0;
    uint32_t wayNetAddress = 0, wayNetBytes = 0;
  };
}
