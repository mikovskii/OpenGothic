#pragma once

#include <Tempest/Event>
#include <zenkit/DaedalusScript.hh>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

#include "game/dialogchoice.h"
#include "game/scriptitem.h"
#include "game/gamescript.h"

#include "archolos/menuitems.h"
#include "adapter/worldbindings.h"
#include "cpu32.h"
#include "scripthooks.h"
#include "scriptoptions.h"
#include "mem32.h"

class Interactive;
class Item;
class Npc;
namespace Tempest {
class Painter;
}

class DirectMemory {
  public:
    DirectMemory(GameScript& owner, zenkit::DaedalusVm& vm);

    static bool isRequired(zenkit::DaedalusScript& vm);

    auto        demangleAddress(uint32_t addr) -> std::string_view;

    //
    auto        menuMain() const -> std::string_view;

    // hooks
    void        tick(uint64_t dt);
    void        setUiSize(int w, int h);
    void        drawUi(Tempest::Painter& p, int width, int height, float barScale, float fontScale);
    bool        isSpriteMapOpen();
    bool        closeSpriteMap();
    void        drawSpriteMap(Tempest::Painter& p);
    // Items added by LeGo's Render_AddItem, placed by the last drawUi.
    auto        renderedItems() const -> const std::vector<ScriptItem>& { return scriptItems; }
    int         focusBarY(int height);
    void        eventPlayAni(Npc& npc, std::string_view ani);
    Npc&        dialogSpeaker(Npc& npc);
    Npc&        dialogBody(Npc& npc);
    void        resetDialogSpeaker();
    bool        setMusicZone(std::string_view zone, uint8_t tags);
    void        setNpcFocus(Npc& npc, Interactive* focus, int pickLockProgress);
    void        setNpcFocus(Npc& npc, Npc* focus);
    Item*       telekinesisTarget() { return worldItem(telekinesisItem); }
    void        setItemFocus(Item* item);
    void        clearNpcFocus(Npc& npc);
    void        invalidateNpcFocus(Npc& npc);
    void        probeNpcFocus(Npc& npc, bool restored);
    void        resetWorldReferences();
    void        bindWayNet();
    bool        itemPosition(std::string_view name, Tempest::Vec3& pos);
    void        probeLockFocus(Npc& npc, Interactive& lock, bool restored);
    void        beginWorldTransitionProbe(Npc& npc, Interactive& lock);
    void        checkWorldTransitionProbe(Npc& npc, Interactive* returnedLock);
    void        verifyWorldTransitionProbe(Npc& npc);
    void        probePersistence(bool finish);
    void        save(Serialize& out);
    void        load(Serialize& in);
    void        restoreHooks();
    bool        isHeapRestored() const { return !restoreQuestCallbacks; }
    void        updateItemDescription(const std::shared_ptr<zenkit::IItem>& item);
    void        eventItemInfo(const std::shared_ptr<zenkit::IItem>& item);
    void        eventItemTaken(Npc& npc, const std::shared_ptr<zenkit::IItem>& item);
    void        eventItemPicked(Npc& npc, const std::shared_ptr<zenkit::IItem>& item);
    void        eventItemUsed(const std::shared_ptr<zenkit::IItem>& item);
    void        eventRangedWeapon(Npc& npc, const std::shared_ptr<zenkit::IItem>& item, bool equip);
    void        eventNpcInserted(Npc& npc);
    void        eventKey(int32_t code);
    void        eventShootArrow(Npc& npc);
    bool        canArrowHit(Npc& shooter, Npc& target);
    bool        dropsWeapon(Npc& npc, bool death);
    bool        isAlly(Npc& npc, Npc& other);
    bool        isItemKept(const zenkit::IItem& item);
    void        countTradeGold(int32_t change);
    int32_t     pickLockLength(std::string_view code);
    bool        isMenuEnabled(bool& canSave);
    bool        isStatusVisible();
    void        setHealthBar(const Tempest::Rect& fill);
    void        applySettings();

    // The scripts work with the items of the open menu
    bool        eventMenuOpen(std::string_view menu, const std::vector<std::pair<std::string,uint32_t>>& items, float scale);
    void        eventMenuClose();
    void        eventMenuSelect(std::string_view list, int32_t topic);
    void        eventMenuShow(std::string_view item, bool show);
    void        eventMenuKey(std::string_view item, std::string_view option);
    auto        menuItems() -> Archolos::MenuState&;
    void        drawMenuUi(Tempest::Painter& p, Tempest::Point offset);
    bool        isCutsceneMode(uint32_t check);
    bool        isHealthBarForced();
    bool        isFinalBoards();
    bool        canAutoEquip(const zenkit::INpc& npc);
    void        eventCheat(uint32_t mode);
    std::string_view diveTakeAnim();
    std::optional<std::string> consoleCommand(std::string_view query);
    void        openDialogView(Npc& player, Npc& npc, const std::vector<DialogChoice>& choice);
    bool        updateDialogView(std::vector<DialogChoice>& choice, size_t selected, bool visible);
    void        closeDialogView();
    bool        eventDialogKey(Tempest::Event::KeyType key, uint32_t code);
    int32_t     changeAttributeValue(Npc& npc, int32_t attribute, int32_t value);
    void        eventFallDamage(Npc& npc);
    void        eventDamage(Npc& victim, DamageEvent& hit, bool applied);
    int32_t     pickLockBreakRange();
    bool        canOpenDeadNpc(Npc& npc);
    void        eventCamera(uint32_t cameraId, bool start);

  private:
    using ptr32_t      = Mem32::ptr32_t;
    using zCParser     = Compatibility::zCParser;
    using zCPar_Symbol = Compatibility::zCPar_Symbol;
    using zCTimer      = Compatibility::zCTimer;
    using oGame        = Compatibility::oGame;
    using zString      = Compatibility::zString;

    struct memory_instance : public zenkit::DaedalusTransientInstance {
      explicit memory_instance(DirectMemory &owner, ptr32_t address) : owner(owner), address(address), worldRef(owner.bindings.reference(address)) {}

      void set_int(zenkit::DaedalusSymbol const& sym, uint16_t index, std::int32_t value) override;
      std::int32_t get_int(zenkit::DaedalusSymbol const& sym, uint16_t index) const override;

      void set_float(zenkit::DaedalusSymbol const& sym, uint16_t index, float value) override;
      float get_float(zenkit::DaedalusSymbol const& sym, uint16_t index) const override;

      void set_string(zenkit::DaedalusSymbol const& sym, uint16_t index, std::string_view value) override;
      const std::string& get_string(zenkit::DaedalusSymbol const& sym, uint16_t index) const override;

      DirectMemory& owner;
      const ptr32_t address;
      const Compatibility::WorldBindings::Reference worldRef;
      };

    struct ScriptVar {
      zString data = {};
      };

    Compatibility::ScriptOptions scriptOptions;
    GameScript&         gameScript;
    zenkit::DaedalusVm& vm;
    Mem32               mem32;
    Compatibility::WorldBindings bindings{mem32};
    Cpu32               cpu;
    ScriptHooks         hooks;
    bool                weaponDropped = false;
    int32_t             scriptVariable(const zenkit::DaedalusSymbol& sym) const;
    uint64_t            scriptFingerprint = 0;
    uint64_t            frameDt = 0;

    bool        restoreQuestCallbacks = false;
    ptr32_t     persistenceProbeRoot = 0;
    ptr32_t     worldProbeReference  = 0;
    ptr32_t     worldProbeItems[2]   = {};
    ptr32_t     worldProbeTimer      = 0;
    ptr32_t     worldProbeRecurringTimer = 0;
    uint32_t    worldProbeDispatches = 0;
    uint32_t    worldProbeRecurringDispatches = 0;
    uint32_t    worldProbeRecurringLastElapsed = 0;
    uint64_t    worldProbeInventory  = 0;
    std::weak_ptr<zenkit::DaedalusInstance> triaSelf, triaSpeaker;       // while a dialog function queues actions
    std::weak_ptr<zenkit::DaedalusInstance> triaSwapSelf, triaSwapOther; // while queued AI_Function calls run
    int                                     aiFunctionDepth = 0;

    uint32_t    versionHint     = 504628679; // G2
    uint32_t    zerrEnabled     = 1;
    uint8_t     spellCollision[6] = {0x8b,0xb5,0xb0,0x04,0x00,0x00}; // mov esi, [ebp+4B0h]
    uint8_t     ambientVobs[6]  = {0x89,0x0d,0xc4,0x8a,0x8a,0x00}; // mov [8A8AC4h], ecx
    uint8_t     highLight[6]    = {0xd9,0x05,0x38,0x59,0x8a,0x00}; // fld [8A5938h]
    uint8_t     comboCheck[4]   = {0x3b,0xc2,0x7d,0x04};           // cmp eax, edx; jge +4
    //int32_t     invMaxItems     = 9;
    zCTimer     zTimer          = {};
    static constexpr char worldTimerTag[] = "oCWorldTimer";
    std::optional<Compatibility::oCWorldTimer> publishedTime;
    oGame       memGame         = {};
    char        menuName[17]    = {};   // 16 bytes for script + null-charater, invisible to the script
    float       spawnRange      = 1000; // 10 meters, for now

    ptr32_t     oGame_Pointer   = 0;
    ptr32_t     gameman_Ptr     = 0;
    ptr32_t     zFactory_Ptr    = 0;
    ptr32_t     fontMan_Ptr     = 0;
    std::map<std::weak_ptr<zenkit::INpc>,ptr32_t,std::owner_less<>> focusNpcAddress;
    std::unordered_map<ptr32_t,std::weak_ptr<zenkit::INpc>> focusNpc;
    std::vector<ptr32_t> retiredNpcAddress;
    static constexpr char npcListTag[] = "Ikarus npc list";
    ptr32_t     focusList[6]    = {};

    ptr32_t     scriptVariables = 0;
    ptr32_t     scriptSymbols   = 0;
    std::multimap<std::pair<std::shared_ptr<zenkit::DaedalusInstance>,uint32_t>,ptr32_t> scriptReferences;
    auto        nativeReference(zenkit::DaedalusSymbol* ref, std::shared_ptr<zenkit::DaedalusInstance> context) -> ptr32_t;
    void        bindReference(zenkit::DaedalusSymbol* ref, std::shared_ptr<zenkit::DaedalusInstance> context, Mem32::Type type);
    void        allocWorldTimer();
    void        syncWorldTimer();
    bool        isLiveNpc(const std::shared_ptr<zenkit::INpc>& npc) const;
    auto        npcVob(Npc& npc) -> ptr32_t;
    Npc*        nativeNpc(ptr32_t address);
    auto        instanceAddress(const std::shared_ptr<zenkit::DaedalusInstance>& inst) -> ptr32_t;
    auto        npcVob(const std::shared_ptr<zenkit::INpc>& instance) -> ptr32_t;
    void        logBuffProbeState(const char* phase);
    void        pruneFocusNpcs();
    void        updateNpcList();
    void        killSummonedNpc(ptr32_t node);
    auto        focusVob(Interactive& focus) -> ptr32_t;
    template<class F>
    Interactive* findMob(const F& pred);
    void        saveReference(Serialize& out, const std::shared_ptr<zenkit::DaedalusInstance>& instance);
    auto        loadReference(Serialize& in) -> std::shared_ptr<zenkit::DaedalusInstance>;

    void        setupFunctionTable();
    void        setupIkarusLoops();
    void        setupEngineMemory();
    void        setupEngineText();

    auto        repeat(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    auto        while_(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    auto        mem_goto(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    void        loop_trap(zenkit::DaedalusSymbol* i);

    uint32_t    traceBackExpression(zenkit::DaedalusVm& vm, uint32_t pc);
    auto        findSymbolByAddress(uint32_t addr) -> const zenkit::DaedalusSymbol*;

    struct LPayload {
      zenkit::DaedalusSymbol* i   = nullptr;
      int32_t                 len = 0;
      };
    std::unordered_map<uint32_t,LPayload>      loopPayload;
    std::unordered_map<uint32_t,uint32_t>      loopBacktrack;
    std::vector<const zenkit::DaedalusSymbol*> symbolsByAddress;

    // memory mappings
    void        memoryCallback(zCParser& p, std::memory_order ord);
    void        memoryCallback(ScriptVar& v, uint32_t index, std::memory_order ord);
    void        memoryCallback(zCPar_Symbol& s, uint32_t index, std::memory_order ord);
    void        memAssignString(zString& str, std::string_view cstr);
    void        memFromString(std::string& dst, const zString& str);

    // Guest copy of the information manager while a dialogue shows its choices
    struct DialogMemory {
      ptr32_t              view = 0;
      std::vector<ptr32_t> infos;   // oCInfo of every line
      std::vector<ptr32_t> lines;   // zCViewText2 of every line
      std::vector<ptr32_t> strings;
      std::vector<ptr32_t> blocks;
      };
    DialogMemory dialog;

    std::vector<ScriptItem> scriptItems;
    std::unordered_map<int32_t,std::shared_ptr<zenkit::IItem>> scriptItemCache;
    ptr32_t     allocDialog(uint32_t size);
    void        setDialogString(ptr32_t at, std::string_view text);
    void        freeDialogView();

    // stacktrace & logs
    void        memPrintstacktraceImplementation();
    void        memSendToSpy(int cat, std::string_view msg);
    void        memReplaceFunc(zenkit::DaedalusFunction dest, zenkit::DaedalusFunction func);

    ptr32_t     ASMINT_InternalStack = 0;
    ptr32_t     ASMINT_CallTarget    = 0;
    ptr32_t     ASMINT_CallTargetPtr = 0;
    void        ASMINT_Init();
    void        ASMINT_CallMyExternal();

    // pointers
    void        setupMemoryFunctions();
    auto        mem_ptrtoinst(ptr32_t address) -> std::shared_ptr<zenkit::DaedalusInstance>;
    int         mem_insttoptr(int index);
    auto        _takeref(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    int         mem_readint       (int address);
    void        mem_writeint      (int address, int val);
    void        mem_copybytes     (int src, int dst, int size);
    std::string mem_readstring    (int address);
    void        mem_writestring(int address, std::string_view val);
    auto        mem_readstatarr   (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    auto        mem_writestatarr  (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    // pointers: MEM_Alloc and MEM_Free ##
    int         mem_alloc  (int amount);
    int         mem_alloc  (int amount, const char* comment);
    void        mem_free   (int address);
    int         mem_realloc(int address, int oldsz, int size);

    // mem-func
    void        setupDirectFunctions();
    int         mem_getfuncidbyoffset(int off);
    void        mem_assigninst       (int index, int ptr);

    void        directCall(zenkit::DaedalusVm& vm, zenkit::DaedalusSymbol& func);
    auto        mem_call (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    auto        mem_callbyid (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    auto        mem_callbyptr(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    // ## Direct calls by id/ptr
    auto        memint_stackpushint (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    //TODO: MEMINT_StackPushString
    auto        memint_stackpushinst(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    auto        memint_stackpushvar (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    //
    auto        memint_popstring    (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    //---
    auto        mem_popintresult   (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    auto        mem_popstringresult(zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;
    auto        mem_popinstresult  (zenkit::DaedalusVm& vm) -> zenkit::DaedalusNakedCall;

    // math
    void        setupMathFunctions();
    static int  mkf(int v);
    static int  truncf(int v);
    static int  roundf(int v);
    static int  addf(int a, int b);
    static int  subf(int a, int b);
    static int  mulf(int a, int b);
    static int  divf(int a, int b);

    // strings
    void        setupStringsFunctions();
    // winapi
    void        setupWinapiFunctions();
    void        setupUtilityFunctions();
    void        setupHookEngine();
    void        setupzCParserFunctions();
    void        setupInitFileFunctions();
    // gothic-ui
    void        setupUiFunctions();
    void        setupMenuFunctions();
    ptr32_t     menuItemAddress(std::string_view name);
    void        drawUiView(Tempest::Painter& p, ptr32_t ptr, Tempest::Point offset);
    Archolos::MenuState  menuState;
    std::string          openedMenu;
    std::vector<ptr32_t> menuViews;
    bool                 statusShown = true;
    void        removeUiView(ptr32_t ptr);
    void        setupFontFunctions();
    void        tickUi(uint64_t dt);
    struct UiView {
      std::string texture;
      };
    std::unordered_map<ptr32_t,UiView> uiViews;
    std::vector<ptr32_t> uiViewOrder;
    std::unordered_map<ptr32_t,std::string> fontNames;
    ptr32_t     nextFontHandle = 0x10000000;
    int         uiWidth = 800;
    int         uiHeight = 600;
    float       uiBarScale = 1;
    float       uiFontScale = 1;
    //
    void        setupNpcFunctions();
    //
    struct ItemRef {
      std::weak_ptr<zenkit::IItem> handle;
      Item*                        item = nullptr;
      };
    ItemRef       focusItem, telekinesisItem;
    Tempest::Vec3 telekinesisStep;
    Item*       worldItem(const ItemRef& ref);
    void        setupTelekinesis();
    int         telekinesisLogic(int manaInvested);
    void        telekinesisStop();
    void        setupWorldFunctions();
    void        setupKmLibFunctions();
    void        setupMusicFunctions();
    void        notifyMusicZone();
    void        resetMusicZone();
    void        updateMusic();
    zenkit::DaedalusSymbol* musicOverride = nullptr;
    std::shared_ptr<zenkit::DaedalusInstance> musicZone;
    uint8_t     musicTags = 0;
    int32_t     musicTrack = 0;
    std::string musicZoneName, musicThemeName;
    zString     musicThemeString = {};
    ptr32_t     musicThemePtr = 0;
  };
