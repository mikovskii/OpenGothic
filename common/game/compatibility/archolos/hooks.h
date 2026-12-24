#pragma once

#include <cstdint>
#include <string_view>

// Archolos 2.0 functions passed to HookEngineI. Anything not listed is reported as not implemented.
namespace Archolos {
  enum HookAddress : uint32_t {
    CameraTrigger      = 0x4c3270, // zCCSCamera::OnTrigger, EAX identifies the trigger to the matching untrigger
    CameraUntrigger    = 0x4c3ac0, // zCCSCamera::OnUntrigger, same EAX
    OnDamage           = 0x6660e0, // oCNpc::OnDamage, victim in ECX, oSDamageDescriptor on stack
    OnDamageScript     = 0x66e220, // oCNpc::OnDamage_Script, same registers, hit points already changed
    CreateFallDamage   = 0x681da0, // oCNpc::CreateFallDamage, npc in ECX
    NpcInventoryInsert = 0x70c8a8, // oCNpcInventory::Insert, inventory in ECX, item in ESI
    ItemGetDescription = 0x7120e0, // oCItem::GetDescription, item in ECX
    PickLockBreak      = 0x724001, // the lockpick survives if rand()%ECX is below the dexterity
    PickLockBreak2     = 0x724d41,
    ChangeAttribute    = 0x72ff60, // oCNpc::ChangeAttribute, npc in ECX, attribute and value on stack
    OpenDeadNpc        = 0x762996, // oCNpc::OpenDeadNpc, body in EAX
    };

  struct Hook {
    std::string_view function;
    uint32_t         address;
    };

  // The matching native event runs the script function.
  inline constexpr Hook executedHooks[] = {
    {"ZCCSCAMERA__ONTRIGGER_HOOK",   CameraTrigger},
    {"ZCCSCAMERA__ONUNTRIGGER_HOOK", CameraUntrigger},
    {"ONDAMAGE_HOOK",               OnDamage},
    {"ONDAMAGESCRIPT_HOOK",         OnDamageScript},
    {"CREATEFALLDAMAGE_HOOK",       CreateFallDamage},
    {"OCNPCINVENTORY__INSERT_HOOK", NpcInventoryInsert},
    {"OCITEM__GETDESCRIPTION_HOOK", ItemGetDescription},
    {"BREAKLOCKPICKCHANCE_HOOK",    PickLockBreak},
    {"BREAKLOCKPICKCHANCE_HOOK",    PickLockBreak2},
    {"OCNPC__CHANGEATTRIBUTE_HOOK", ChangeAttribute},
    {"OCNPC__OPENDEADNPC_HOOK",     OpenDeadNpc},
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
    // The called TELEMETRY_* functions are empty in the released scripts.
    "TELEMETRY_ONTRADELEFTHOOK",
    "TELEMETRY_ONTRADERIGHTHOOK",
    };
  }
