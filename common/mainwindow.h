#pragma once

#include "camera.h"
#include "resources.h"

#include <Tempest/Window>
#include <Tempest/CommandBuffer>
#include <Tempest/Fence>
#include <Tempest/VulkanApi>
#include <Tempest/Device>
#include <Tempest/VertexBuffer>
#include <Tempest/UniformBuffer>
#include <Tempest/VectorImage>
#include <Tempest/Event>
#include <Tempest/Pixmap>
#include <Tempest/Sprite>
#include <Tempest/Font>
#include <Tempest/TextureAtlas>
#include <Tempest/Timer>
#include <Tempest/Swapchain>

#include <deque>
#include <vector>
#include <thread>

#include "world/world.h"
#include "world/focus.h"
#include "game/playercontrol.h"
#include "graphics/renderer.h"
#include "ui/dialogmenu.h"
#include "ui/inventorymenu.h"
#include "ui/chapterscreen.h"
#include "ui/documentmenu.h"
#include "ui/videowidget.h"
#include "ui/menuroot.h"
#include "ui/consolewidget.h"
#include "ui/touchinput.h"

#include "utils/framelimiter.h"
#include "utils/gamepadbindings.h"
#include "utils/keycodec.h"
#include "resources.h"

class MenuRoot;
class GameSession;
class Interactive;

class MainWindow : public Tempest::Window {
  public:
    explicit MainWindow(Tempest::Device& device);
    ~MainWindow() override;

    float uiScale() const;

  private:
    void paintEvent     (Tempest::PaintEvent& event) override;
    void resizeEvent    (Tempest::SizeEvent & event) override;
    void metricsEvent   (Tempest::DisplayMetricsEvent& event) override;

    void mouseDownEvent (Tempest::MouseEvent& event) override;
    void mouseUpEvent   (Tempest::MouseEvent& event) override;
    void mouseDragEvent (Tempest::MouseEvent& event) override;
    void mouseMoveEvent (Tempest::MouseEvent& event) override;
    void mouseWheelEvent(Tempest::MouseEvent& event) override;

    void keyDownEvent   (Tempest::KeyEvent&   event) override;
    void keyRepeatEvent (Tempest::KeyEvent&   event) override;
    void keyUpEvent     (Tempest::KeyEvent&   event) override;

    void focusEvent     (Tempest::FocusEvent&  event) override;

    void paintFocus     (Tempest::Painter& p, const Focus& fc, const Tempest::Matrix4x4& vp);
    void paintFocus     (Tempest::Painter& p, Tempest::Rect rect);
    void paintTargetLock(Tempest::Painter& p, const Npc& npc, const Tempest::Matrix4x4& vp);

    Tempest::Rect drawBar(Tempest::Painter& p, const Tempest::Texture2d *bar, int x, int y, float v, Tempest::AlignFlag flg);
    float statusBarScale() const;
    void drawMsg(Tempest::Painter& p);
    void drawProgress(Tempest::Painter& p, int x, int y, int w, int h, float v);
    void drawLoading (Tempest::Painter& p,int x,int y,int w,int h);
    void drawSaving  (Tempest::Painter& p);
    void drawSaving  (Tempest::Painter& p, const Tempest::Texture2d& back, int w, int h, float scale);

    void startGame(std::string_view slot);
    void loadGame (std::string_view slot);
    void saveGame (std::string_view slot, std::string_view name);

    void onVideo(std::string_view fname);
    void onStartLoading();
    void onWorldLoaded();
    void onSessionExit();
    void onBenchmarkFinished();
    void setGameImpl(std::unique_ptr<GameSession>&& w);
    void clearInput();
    void setFullscreen(bool fs);
    bool windowed = true;

    void processMouse(Tempest::MouseEvent& event, bool enable);
    void tickMouse(uint64_t dt);
    void tickMouseCapture();
    void releaseLostModifiers();

    // see mainwindow_gamepad.cpp
    struct PadEvent {
      Gamepad::Button button = Gamepad::Button::None; // none releases everything
      bool            down   = false;
      };
    struct PadHeld {
      Gamepad::Button         button   = Gamepad::Button::None;
      Gamepad::Command        command  = Gamepad::Command::None;
      Tempest::Event::KeyType key      = Tempest::Event::K_NoKey;
      uint32_t                id       = 0;
      uint64_t                repeatAt = 0;
      // a button with a second action, nothing is done yet
      uint64_t                holdAt   = 0;
      Gamepad::Context        context  = Gamepad::Context::None;
      Gamepad::Action         tap, hold;
      };
    void setupGamepad();
    void pollGamepad();
    void processGamepad();
    void tickGamepad(uint64_t dt);
    auto gamepadContext() const -> Gamepad::Context;
    void padSendKey(Tempest::Event::KeyType key, uint32_t id, bool down);
    void padButtonDown(Gamepad::Button b);
    void padStart(Gamepad::Button b, const Gamepad::Action& act);
    void padButtonUp  (Gamepad::Button b);
    void padCommand   (Gamepad::Command c);
    void padCommandEnd(Gamepad::Command c);
    void assignQuickItem(int slot, bool remove);
    auto quickItemKey   (int slot) const -> std::string;
    auto quickItem      (int slot) const -> size_t; // class of the item, or -1
    static auto quickItemKey(int set, int slot) -> std::string;
    static auto quickItem   (int set, int slot) -> size_t;
    int  quickSets() const;
    void loadGamepadBindings();
    void drawQuickPanel   (Tempest::Painter& p);
    void drawPadHints     (Tempest::Painter& p);
    void drawQuickCounters(Tempest::PaintEvent& e);
    void padRumble(float low, float high, uint32_t durationMs);
    void tickPadFeedback();
    void onFightFeedback(bool block);
    void useQuickItem   (int slot);
    void openScreen(KeyCodec::Action act);
    void onSettings();

    void setupUi();

    void render() override;

    uint64_t tick();
    void     updateAnimation(uint64_t dt);
    void     tickCamera(uint64_t dt);
    void     isDialogClosed(bool& ret);

    template<Tempest::KeyEvent::KeyType k>
    void     onMarvinKey();

    Camera::Mode solveCameraMode() const;

    enum RuntimeMode : uint8_t {
      R_Normal,
      R_Suspended,
      R_Step,
      };

    Tempest::Device&      device;
    Tempest::Swapchain    swapchain;
    Tempest::TextureAtlas atlas;
    Shaders               shaders;
    Renderer              renderer;

    Tempest::VectorImage  uiLayer, numOverlay;
    Tempest::VectorImage::Mesh uiMesh [Resources::MaxFramesInFlight];
    Tempest::VectorImage::Mesh numMesh[Resources::MaxFramesInFlight];

    Tempest::Fence         fence   [Resources::MaxFramesInFlight];
    Tempest::CommandBuffer commands[Resources::MaxFramesInFlight];
    uint8_t                cmdId = 0;

    Tempest::Texture2d        background;
    const Tempest::Texture2d* loadBox=nullptr;
    const Tempest::Texture2d* loadVal=nullptr;

    const Tempest::Texture2d* barBack=nullptr;
    const Tempest::Texture2d* barHp  =nullptr;
    const Tempest::Texture2d* barMisc=nullptr;
    const Tempest::Texture2d* barMana=nullptr;

    const Tempest::Texture2d* focusImg=nullptr;
    Tempest::Texture2d        lockImg;

    const Tempest::Texture2d* saveback=nullptr;

    bool                      mouseP[Tempest::MouseEvent::ButtonBack]={};

    KeyCodec                  keycodec;

    MenuRoot                  rootMenu;
    VideoWidget               video;
    InventoryMenu             inventory;
    DialogMenu                dialogs;
    DocumentMenu              document;
    ChapterScreen             chapter;
    ConsoleWidget             console;
#if defined(__MOBILE_PLATFORM__)
    TouchInput                mobileUi;
#endif
    RuntimeMode               runtimeMode = R_Normal;

    Tempest::Widget*          uiKeyUp=nullptr;
    Tempest::Event::KeyType   spriteMapCloseKey=Tempest::Event::K_NoKey;
    bool                      spriteMapCloseMouse=false;
    Tempest::Point            dMouse;
    bool                      mouseFocused=false;
    bool                      mouseFree=true; // till a click into the window
    PlayerControl             player;
    uint64_t                  lastTick=0;

    Tempest::Timer            padTimer;
    std::vector<Tempest::GameController> padDevices;
    size_t                    padCurrent=0;
    std::deque<PadEvent>      padEvents;
    std::vector<PadHeld>      padHeld;
    Gamepad::Button           padMask=Gamepad::Button::None;
    Gamepad::Button           padDir[2]={};
    Tempest::Vec2             padStick[2];
    uint32_t                  padKeyId=0;
    bool                      padActive=false;  // the last input came from a gamepad
    bool                      padSending=false;
    Gamepad::Pace             padPace;
    bool                      padCamera=false;  // the camera doesn't follow the hero's rotation
    bool                      padWalk=false;
    Gamepad::Bindings         padBindings;
    bool                      padQuickEdit=false; // assigning quick items in the inventory
    uint32_t                  padChordTime=0;     // L1 is held, ms
    int                       padQuickSet=0;
    int32_t                   padHealth=-1;
    bool                      padLight=false;
    std::vector<Tempest::Rect> quickSlots; // where to draw item counters
    std::vector<int>          quickCount;

    Tempest::Shortcut         funcKey[11];
    Tempest::Shortcut         displayPos;

    struct BenchmarkData {
      std::vector<uint64_t> low1procent;
      size_t                numFrames = 0;
      double                fpsSum = 0;
      void                  push(uint64_t t);
      void                  clear();
      };
    struct Fps {
      uint64_t dt[10]={};
      double   get() const;
      void     push(uint64_t t);
      };
    Fps           fps;
    BenchmarkData benchmark;
    FrameLimiter  frameLimiter;
  };
