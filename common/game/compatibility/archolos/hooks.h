#pragma once

#include <cstdint>
#include <string_view>

// Archolos 2.0 functions passed to HookEngineI. Anything not listed is reported as not implemented.
namespace Archolos {
  enum HookAddress : uint32_t {
    CutsceneMenu       = 0x42abe7, // zCCSPlayer::GetPlayingGlobal in CGameManager::MenuEnabled, result in EAX
    MenuEnabled        = 0x42ad3c, // end of CGameManager::MenuEnabled, result in EAX, EDX points to the saving flag
    CutsceneStatus     = 0x6c31d6, // the same cutscene check in oCGame::UpdatePlayerStatus
    CutsceneMoving     = 0x69b9f1, // the same cutscene check in oCAIHuman::Moving
    ArrowCollision     = 0x6a1a0a, // oCAIArrow::ReportCollisionToAI, AI in EBP, ESP+24 hit chance, ESP+28 target
    ItemStateEffect    = 0x712b8d, // oCItem::GetStateEffectFunc, item in ECX
    DropUnconscious    = 0x735fab, // DropAllInHand in oCNpc::DropUnconscious, npc in ESI
    DoDie              = 0x736898, // DropAllInHand in oCNpc::DoDie, npc in ESI
    EquipItem          = 0x7323c0, // oCNpc::EquipItem, npc in ECX, item on stack
    UnequipItem        = 0x7326c0, // oCNpc::UnequipItem, same registers
    ShootArrow         = 0x7446b0, // oCNpc::DoShootArrow, npc in ECX
    TakeVob            = 0x75355c, // oCNpc::EV_TakeVob, npc in EBX, item in the focus
    DialogUpdate       = 0x660bb0, // oCInformationManager::Update, reads the manager from memory
    DialogStart        = 0x68ef70, // zCViewDialogChoice::StartSelection
    CameraTrigger      = 0x4c3270, // zCCSCamera::OnTrigger, EAX identifies the trigger to the matching untrigger
    CameraUntrigger    = 0x4c3ac0, // zCCSCamera::OnUntrigger, same EAX
    OnDamage           = 0x6660e0, // oCNpc::OnDamage, victim in ECX, oSDamageDescriptor on stack
    OnDamageScript     = 0x66e220, // oCNpc::OnDamage_Script, same registers, hit points already changed
    CreateFallDamage   = 0x681da0, // oCNpc::CreateFallDamage, npc in ECX
    NpcInventoryInsert = 0x70c8a8, // oCNpcInventory::Insert, inventory in ECX, item in ESI
    DrawItemInfo       = 0x706e40, // oCItemContainer::DrawItemInfo, item and view on stack
    ItemGetDescription = 0x7120e0, // oCItem::GetDescription, item in ECX
    PickLockBreak      = 0x724001, // the lockpick survives if rand()%ECX is below the dexterity
    PickLockBreak2     = 0x724d41,
    ChangeAttribute    = 0x72ff60, // oCNpc::ChangeAttribute, npc in ECX, attribute and value on stack
    GodMode            = 0x43324c, // god mode switched in CGameManager::HandleResultString
    MarvinMode         = 0x4344a3, // test mode enabled, same function
    LogScreenInit      = 0x47b9b0, // oCMenu_Log::ScreenInit
    LogShow            = 0x47f3e0, // oCMenu_Log::Show
    LogSetTopics       = 0x47bf90, // oCMenu_Log::SetLogTopics
    LogClose           = 0x47bde0, // end of oCMenu_Log
    MenuItemHide       = 0x4e03a0, // zCMenuItem::Hide, item in ECX
    MenuItemShow       = 0x4e0360, // zCMenuItem::Show, item in ECX
    MenuListDraw       = 0x4e6550, // zCMenuItemList::DrawFront, list in ECX
    MenuTextEvent      = 0x4e3340, // zCMenuItemText::HandleEvent, ECX is 4 bytes into the item, key on stack
    StatusScreenShow   = 0x47ed60, // oCStatusScreen::Show
    StatusBarsShow     = 0x6c2d90, // oCGame::SetShowPlayerStatus, flag on stack
    OpenDeadNpc        = 0x762996, // oCNpc::OpenDeadNpc, body in EAX
    };

  struct Hook {
    std::string_view function;
    uint32_t         address;
    };

  // The matching native event runs the script function.
  inline constexpr Hook executedHooks[] = {
    {"CGAMEMANAGER__MENUENABLED_REPLACECHECKINGGLOBALCUTSCENE",  CutsceneMenu},
    {"CGAMEMANAGER__MENUENABLED_HOOK",                           MenuEnabled},
    {"OCGAME__UPDATEPLAYERSTATUS_REPLACECHECKINGGLOBALCUTSCENE", CutsceneStatus},
    {"OCAIHUMAN__MOVING_REPLACECHECKINGGLOBALCUTSCENE",          CutsceneMoving},
    {"ARROWCOLLISION_HOOK",              ArrowCollision},
    {"OCITEM__GETSTATEEFFECTFUNC_HOOK",  ItemStateEffect},
    {"OCNPC__DROPUNCONSCIOUS_HOOK",      DropUnconscious},
    {"OCNPC__DODIE_HOOK",                DoDie},
    {"DOSHOOTARROW_HOOK",                ShootArrow},
    {"_EVT_QUIVER_EQUIP",                EquipItem},
    {"_EVT_QUIVER_UNEQUIP",              UnequipItem},
    {"OCNPC__EV_TAKEVOB_HOOK",           TakeVob},
    {"OCINFORMATIONMANAGER__UPDATE_HOOK",        DialogUpdate},
    {"TICKTACTOE_INFOMANAGER_UPDATE_HOOK",       DialogUpdate},
    {"FIGARO_INFOMANAGER_UPDATE_HOOK",           DialogUpdate},
    {"HOUSECRAFT_INFOMANAGER_UPDATE_HOOK",       DialogUpdate},
    {"VOLFZACKEWARRIOR_INFOMANAGER_UPDATE_HOOK", DialogUpdate},
    {"CRAFTINGVIEW_UPDATE",                      DialogUpdate},
    {"CRAFTINGVIEW_RESET",                       DialogStart},
    {"ZCCSCAMERA__ONTRIGGER_HOOK",   CameraTrigger},
    {"ZCCSCAMERA__ONUNTRIGGER_HOOK", CameraUntrigger},
    {"ONDAMAGE_HOOK",               OnDamage},
    {"ONDAMAGESCRIPT_HOOK",         OnDamageScript},
    {"CREATEFALLDAMAGE_HOOK",       CreateFallDamage},
    {"OCNPCINVENTORY__INSERT_HOOK", NpcInventoryInsert},
    {"OCITEM__GETDESCRIPTION_HOOK", ItemGetDescription},
    {"OCITEMCONTAINER__DRAWITEMINFO_HOOK", DrawItemInfo},
    {"BREAKLOCKPICKCHANCE_HOOK",    PickLockBreak},
    {"BREAKLOCKPICKCHANCE_HOOK",    PickLockBreak2},
    {"OCNPC__CHANGEATTRIBUTE_HOOK", ChangeAttribute},
    {"OCNPC__OPENDEADNPC_HOOK",     OpenDeadNpc},
    {"OCMENU_LOG__SCREENINIT",         LogScreenInit},
    {"OCMENU_LOG__SHOW_HOOK",          LogShow},
    {"OCMENU_LOG__SETLOGTOPICS_HOOK",  LogSetTopics},
    {"OCMENU_LOG__CLOSE_HOOK",         LogClose},
    {"MENUITEM_HIDE_HOOK",             MenuItemHide},
    {"MENUITEM_SHOW_HOOK",             MenuItemShow},
    {"ZCMENUITEMLIST__DRAWFRONT_HOOK", MenuListDraw},
    {"ZCMENUITEMTEXT__HANDLEEVENT_HOOK", MenuTextEvent},
    {"STATUSSCREENSHOW_HOOK",          StatusScreenShow},
    {"STATUSBAROVERLAY_SETSHOW",       StatusBarsShow},
    {"STATUSBAROVERLAY_UPDATE",        CutsceneStatus},
    {"HANDLERESULTSTRING_GODMODE_REPLACEHOOK",    GodMode},
    {"HANDLERESULTSTRING_MARVINMODE_REPLACEHOOK", MarvinMode},
    };

  // The effect exists without this registration.
  inline constexpr std::string_view coveredHooks[] = {
    // The engine calls these functions by name.
    "_AI_FUNCTION_EVENT",
    "_BAR_UPDATERESOLUTION",
    "_BOSSUI_UPDATERESOLUTION",
    "_FF_HOOK",
    "_LEGO_CHANGELEVELHOOKBEGIN",
    "_LEGO_CHANGELEVELHOOKEND",
    "ONZONEMUSICCHANGEDHOOK",
    "STATUSSCREENCLOSE_HOOK",
    // Same refresh as OCITEM__GETDESCRIPTION_HOOK, only the UI reads its result.
    "OCITEM__INITBYSCRIPT_HOOK",
    "OCNPC__PUTININV_HOOK",
    // Mark item unpacking for OCNPCINVENTORY__INSERT_HOOK. Native inventories are never packed.
    "OCNPCINVENTORY__UNPACKITEMSINCATEGORY_START_HOOK",
    "OCNPCINVENTORY__UNPACKITEMSINCATEGORY_END_HOOK",
    // The engine makes the same check: Npc::dropItem, sellItem, finishingMove, updateNearestEnemy.
    "OCNPC__EVDROPVOB_HOOK",
    "ITEMIMPORTANTFLAG_CHECKSELLINGITEMS",
    "EV_FINISHINGMOVE_HOOK",
    "OCNPC__GETNEXTENEMY_REPLACEHOOK",
    // Npc::sellItem and buyItem count the gold.
    "TRADECOUNTALLGOLD_ONTRADEBEGIN_HOOK",
    // The engine calls GETPICKLOCKSTRLEN when a lock is opened.
    "HANDLE_CANOPEN",
    "HANDLE_SETPROPERPICKLOCKSTRLEN",
    // Spells for mobs already focus locked chests and doors only.
    "SPELL_PICKLOCK_FOCUS",
    "SPELL_PICKLOCK_PRIO",
    // DirectMemory::eventDialogKey types the answer: the script table knows only Latin letters.
    "ZCVIEWDIALOGCHOICE__HANDLEEVENT_HOOK",
    // The health bar reads ALWAYSSHOWHPBAR.
    "PLAYERSTATUSCONDITION_HOOK",
    "PLAYERSTATUSCONDITIONEND_HOOK",
    // Native npc's continue combos without the flag set by this hook.
    "_HOOK_OCNPC_EV_ATTACKFORWARD_HITCOMBO_NPC",
    // Npc::save keeps the burning torch.
    "TORCHLOADFIX_CHECKTORCH",
    // DirectMemory::consoleCommand searches the same list of commands.
    "_CC_HOOK",
    // DirectMemory::drawSpriteMap draws the maps, the only sprites of the released scripts.
    "_SPRITE_DORENDER",
    // Npc::takeItem picks up items while diving.
    "OCAIHUMAN__PC_DIVING_HOOK",
    // Inventory::autoEquipWeapons makes the same check.
    "_FIXEQUIPBESTWEAPONS",
    // DialogMenu colors subtitles by speaker and shows the final boards without a name.
    "ZCVIEW__DIALOGMESSAGECXY_HOOK",
    // InventoryMenu shows the categories: selection, title, keys and options of CatInv.
    "CATINV_OPEN",
    "CATINV_RIGHT",
    "CATINV_LEFT",
    "CATINV_HANDLEEVENTEDI",
    "CATINV_HANDLEEVENTEBX",
    "CATINV_HANDLEEVENTNPCINVENTORY",
    "CATINV_DEADRESETCATEGORY",
    "CATINV_DRAWCATEGORY",
    "CATINV_CLAMPCATEGORY",
    // They keep filtered copies of item lists. Inventory::Iterator filters the inventory itself.
    "CATINV_CLOSE",
    "CATINV_CONTAINERREMOVE",
    "CATINV_CONTAINERINSERT",
    "CATINV_NPCINVREMOVE",
    "CATINV_NPCINVREMOVEBYPTR",
    "CATINV_NPCINVREMOVEITEM",
    "CATINV_NPCINVINSERT",
    "CATINV_MANIPULATECREATELIST",
    // InventoryMenu closes a body when all its items are taken, not when a category is empty.
    "CATINV_PREVENTCLOSEDEADINV",
    // The weapon key does not move the camera of an open chest.
    "CATINV_DELAYMOBCAMERA",
    // InventoryMenu draws an opaque background and marks unread documents.
    "INVTRANSPARENCYHACK_HOOK",
    "OCITEMCONTAINER__DRAW_HOOK",
    "OCITEM__RENDERITEM_HOOK",
    // GameMenu draws the colors set by scripts.
    "ZCMENUITEM__UPDATEFX_REPLACEFUNC",
    // DirectMemory::drawUi draws script views above the native bars.
    "STATUSBAROVERLAY_KEEPONTOP",
    // The native save holds the script memory, the original one needs a file of its own.
    "_BW_SAVEGAME",
    "_BR_SETSELECTEDSLOT",
    // DirectMemory::load compares the fingerprint of the scripts, SAVE_VERSION is part of it.
    "PATCHSAVEGAMEVERSION_HOOK",
    "PATCHSAVEGAMEVERSIONNAME_HOOK",
    // MainWindow::loadGame picks the same random picture.
    "UPDATELOADINGTEXTURE",
    // GameScript::applySettings runs the parts that do not patch the original renderer.
    "APPLYSOMESETTINGS_HOOK",
    "APPLYSOMESETTINGSEND_HOOK",
    // The called TELEMETRY_* functions are empty in the released scripts.
    "TELEMETRY_ONTRADELEFTHOOK",
    "TELEMETRY_ONTRADERIGHTHOOK",
    };
  }
