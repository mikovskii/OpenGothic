#pragma once

#include <Tempest/Vec>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace zenkit { struct INpc; }
class World;

namespace Compatibility {
// One adapter per loaded world. The snapshots never expose native object pointers.
class EngineAdapter {
  public:
    using Actor = std::shared_ptr<zenkit::INpc>;
    struct Static {
      std::string name;
      uint32_t id, flags;
      };
    struct Point {
      std::string name;
      Tempest::Vec3 pos, dir;
      bool underWater;
      };

    virtual ~EngineAdapter() = default;
    virtual bool setStaticFlags(size_t index, uint32_t id, uint32_t flags) = 0;
    virtual bool startAnimation(std::string_view vob, std::string_view anim) = 0;
    virtual std::optional<Tempest::Vec3> position(std::string_view name) const = 0;
    virtual bool teleport(const Actor& actor, std::string_view waypoint) = 0;
    virtual bool insert(uint32_t address, std::string_view visual, const Tempest::Vec3& pos, bool solid) = 0;
    virtual void erase(uint32_t address) = 0;
    virtual bool attach(uint32_t address, const Actor& actor, std::string_view slot, int slotId) = 0;
    virtual bool remove(const Actor& actor, std::string_view slot, int slotId) = 0;
    virtual bool live(const Actor& actor) const = 0;
    virtual std::vector<Actor> actors() const = 0;
    virtual Actor partner() const = 0;

    const auto& statics() const { return objects; }
    const auto& wayPoints() const { return points; }

  protected:
    std::vector<Static> objects;
    std::vector<Point>  points;
  };

std::unique_ptr<EngineAdapter> makeOpenGothicAdapter(World& world);
}
