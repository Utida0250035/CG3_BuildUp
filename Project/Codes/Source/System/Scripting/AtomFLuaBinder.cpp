#include "System/Scripting/AtomFLuaBinder.h"

#include "System/AtomF/CmpAtomFEnemyChainExplosion.h"
#include "System/AtomF/CmpAtomFEnemyKnockback.h"
#include "System/AtomF/CmpAtomFEnemyLaunchData.h"
#include "System/AtomF/CmpAtomFEnemyTargetedPanic.h"
#include "System/Entity/Entity.h"
#include "System/Scripting/EntityLuaBinder.h"
#include "System/Scripting/LuaSystem.h"

namespace Atrum::Script {

namespace {

sol::object GetEnemyLaunch(sol::this_state state,
                           const LuaEntityHandle &handle) {
  sol::state_view lua(state);
  Entity *entity = LiveEntity(handle);
  if (entity == nullptr || !entity->HasUpdCmp<CmpAtomFEnemyLaunchData>()) {
    return sol::make_object(lua, sol::lua_nil);
  }
  const CmpAtomFEnemyLaunchData *data =
      entity->GetUpdCmp<CmpAtomFEnemyLaunchData>();
  if (data == nullptr) {
    return sol::make_object(lua, sol::lua_nil);
  }
  sol::table result = lua.create_table();
  result["vx"] = data->VelocityX();
  result["vz"] = data->VelocityZ();
  result["flightSeconds"] = data->FlightSeconds();
  result["stopSeconds"] = data->StopSeconds();
  return sol::make_object(lua, result);
}

void SetEnemyLocomotionLocked(const LuaEntityHandle &handle,
                              const bool locked) {
  Entity *entity = LiveEntity(handle);
  if (entity == nullptr || !entity->HasUpdCmp<CmpAtomFEnemyLaunchData>()) {
    return;
  }
  if (CmpAtomFEnemyLaunchData *data =
          entity->GetUpdCmp<CmpAtomFEnemyLaunchData>()) {
    data->SetLocomotionLocked(locked);
  }
}

bool IsEnemyInterrupted(const LuaEntityHandle &handle) {
  Entity *entity = LiveEntity(handle);
  if (entity == nullptr) {
    return false;
  }
  if (entity->HasUpdCmp<CmpAtomFEnemyChainExplosion>()) {
    if (const CmpAtomFEnemyChainExplosion *chain =
            entity->GetUpdCmp<CmpAtomFEnemyChainExplosion>();
        chain != nullptr && chain->IsDying()) {
      return true;
    }
  }
  if (entity->HasUpdCmp<CmpAtomFEnemyKnockback>()) {
    if (const CmpAtomFEnemyKnockback *knockback =
            entity->GetUpdCmp<CmpAtomFEnemyKnockback>();
        knockback != nullptr && knockback->HasActiveKnockback()) {
      return true;
    }
  }
  if (entity->HasUpdCmp<CmpAtomFEnemyTargetedPanic>()) {
    if (const CmpAtomFEnemyTargetedPanic *panic =
            entity->GetUpdCmp<CmpAtomFEnemyTargetedPanic>();
        panic != nullptr && panic->BlocksLocomotion()) {
      return true;
    }
  }
  return false;
}

} // namespace

void AtomFLuaBinder::Register(sol::state &lua) {
  sol::table atomF = lua.create_named_table("AtomF");
  atomF.set_function("getEnemyLaunch", &GetEnemyLaunch);
  atomF.set_function("setEnemyLocomotionLocked", &SetEnemyLocomotionLocked);
  atomF.set_function("isEnemyInterrupted", &IsEnemyInterrupted);
}

} // namespace Atrum::Script
