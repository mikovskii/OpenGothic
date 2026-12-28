#pragma once

#include <Tempest/Event>
#include <Tempest/Matrix4x4>
#include <Tempest/Point>

#include <zenkit/addon/daedalus.hh>

#include "utils/cameratremor.h"

class World;
class Npc;
class DbgPainter;
class Serialize;

class Camera final {
  public:
    static constexpr uint32_t shadowMapSize = 2048;

    Camera();

    constexpr static const float minShadowY = -0.025f;

    enum Mode {
      Dialog,
      Normal,
      Inventory,
      Melee,
      Ranged,
      Magic,
      Mobsi,
      Death,
      Swim,
      Dive,
      Fall,
      Cutscene,
      FirstPerson,
      };

    enum MarvinMode {
      M_Normal,
      M_Freeze,
      M_Free,
      M_Pinned,
      };

    struct ListenerPos {
      Tempest::Vec3 up;
      Tempest::Vec3 front;
      Tempest::Vec3 pos;
      };

    void reset();
    void reset(const Npc* pl);

    void save(Serialize &s);
    void load(Serialize &s, Npc* pl);

    void changeZoom(int delta);
    void setViewport(uint32_t w, uint32_t h);

    void rotateLeft(uint64_t dt);
    void rotateRight(uint64_t dt);

    void moveForward(uint64_t dt);
    void moveBack(uint64_t dt);
    void moveLeft(uint64_t dt);
    void moveRight(uint64_t dt);

    void setMode(const Mode m);
    void setMarvinMode(MarvinMode m);
    bool isMarvin() const;
    bool isFree() const;
    bool isInWater() const;
    bool isCutscene() const;

    void setToggleEnable(bool e);
    bool isToggleEnabled() const;

    void setInertiaTargetEnable(bool e);
    bool isInertiaTargetEnabled() const;

    void setFirstPerson(bool fp);
    bool isFirstPerson() const;

    void setLookBack(bool lb);

    void toggleDebug();

    void tick(uint64_t dt);
    void debugDraw(DbgPainter& p);

    Tempest::PointF    spin() const;
    Tempest::Vec3      destTarget() const;
    float              azimuth() const;

    void               setSpin(const Tempest::PointF& p);
    void               setTarget(const Tempest::Vec3& pos);

    void               setAngles(const Tempest::PointF& pos);
    void               setPosition(const Tempest::Vec3& pos);
    /// Shot of a talk by positions of the talkers, 'side' - preferred side of the line between them, 1 or -1.
    void               setDialogShot(const Tempest::Vec3& listener, const Tempest::Vec3& speaker, float side);

    /// Orbit of the gamepad: turns without lag, any direction around the hero.
    void               setOrbit(bool e);
    void               onRotateMouse(const Tempest::PointF& dpos);

    Tempest::Matrix4x4 projective() const;
    Tempest::Matrix4x4 view() const;
    Tempest::Matrix4x4 viewProj() const;
    Tempest::Matrix4x4 viewShadow(const Tempest::Vec3& ldir, size_t layer) const;

    Tempest::Matrix4x4 viewLwc() const;
    Tempest::Matrix4x4 viewProjLwc() const;
    Tempest::Matrix4x4 viewShadowLwc(const Tempest::Vec3& ldir, size_t layer) const;

    Tempest::Matrix4x4 viewShadowVsm(const Tempest::Vec3& ldir) const;
    Tempest::Matrix4x4 viewShadowVsmLwc(const Tempest::Vec3& ldir) const;

    ListenerPos        listenerPosition() const;
    Tempest::Vec3      originLwc() const { return origin+shake+tremor.offset(); };
    void               addTremor(const CameraTremor::Event& e, const Tempest::Vec3& at);

    float              zNear() const;
    float              zFar()  const;

  private:
    struct Pin {
      Tempest::Vec3       origin = {};
      Tempest::Vec3       spin   = {};
      };

    struct State {
      float               range  = 3.f;
      Tempest::Vec3       spin   = {};
      Tempest::Vec3       target = {};
      };

    struct Interpolated {
      Tempest::Vec3       target    = {};
      Tempest::Vec3       rotOffset = {};
      };

    State                 state;
    Interpolated          inter;
    Pin                   pin;

    Tempest::Vec3         origin    = {};
    Tempest::Vec3         angles    = {};
    Tempest::Vec3         veloTrans = {};
    float                 userRange  = 0;
    Tempest::Vec3         shake      = {};
    CameraTremor          tremor;

    float                 targetVelo = 0;

    float                 dlgRange   = 0;
    struct {
      Tempest::Vec3 target;
      float         yaw      = 0;
      float         distance = 0;
      float         angle    = 0;
      bool          valid    = false;
      } dlgShot;

    Tempest::Matrix4x4    proj;
    uint32_t              vpWidth=0;
    uint32_t              vpHeight=0;
    float                 depthNear = 0;

    bool                  dbg           = false;
    bool                  tgEnable      = true;
    bool                  fpEnable      = false;
    bool                  lbEnable      = false;
    bool                  inertiaTarget = true;
    bool                  orbit         = false;
    bool                  orbitInit     = false; // tickOrbit owns the position
    float                 orbitRange    = 0;
    float                 orbitLimit    = 0;     // distance to the obstacle
    Mode                  camMod        = Normal;
    MarvinMode            camMarvinMod  = M_Normal;
    bool                  inWater       = false;

    mutable int           raysCasted = 0;

    static const float    minLength;

    void                  tickFirstPerson(float dtF);
    void                  tickThirdPerson(float dtF);
    void                  tickOrbit(float dtF);

    Tempest::Vec3         clampRotation(Tempest::Vec3 spin);
    float                 freeRange(const Tempest::Vec3& target, const Tempest::Vec3& spin, float range, Tempest::Vec3& at) const;
    float                 calcCameraColision(const Tempest::Vec3& target, const Tempest::Vec3& dir, const Tempest::Vec3& rotSpin, float dist) const;
    Tempest::Vec3         calcCameraColision(const Tempest::Vec3& from, const Tempest::Vec3& dir) const;

    Tempest::Vec3         calcLookAtAngles(const Tempest::Vec3& origin, const Tempest::Vec3& target,
                                           const Tempest::Vec3& rotOffset, const Tempest::Vec3& defSpin) const;

    void                  implMove(Tempest::KeyEvent::KeyType t, uint64_t dt);

    Tempest::Matrix4x4    mkView    (const Tempest::Vec3& pos, const Tempest::Vec3& spin) const;
    Tempest::Matrix4x4    mkRotation(const Tempest::Vec3& spin) const;
    Tempest::Matrix4x4    mkViewShadow(const Tempest::Vec3& origin, const Tempest::Vec3& lightDir, size_t layer) const;
    Tempest::Matrix4x4    mkViewShadowVsm(const Tempest::Vec3& cameraPos, const Tempest::Vec3& ldir) const;

    Tempest::Vec3         followTarget(Tempest::Vec3 pos,  Tempest::Vec3 dest, float dtF);
    Tempest::Vec3         followTrans (Tempest::Vec3 pos,  Tempest::Vec3 dest, float dtF, float velo);
    Tempest::Vec3         followRot   (Tempest::Vec3 spin, Tempest::Vec3 dest, float dtF, float velo);

    void                  followAng   (Tempest::Vec3& spin, Tempest::Vec3 dest, float dtF);
    static void           followAng   (float& ang, float dest, float speed, float dtF);

    const zenkit::ICamera& cameraDef() const;
  };
