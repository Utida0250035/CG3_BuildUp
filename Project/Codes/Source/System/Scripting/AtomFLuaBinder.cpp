#include "System/Scripting/AtomFLuaBinder.h"

#include "Math/Vector3.h"
#include "Math/Vector4.h"
#include "System/AtomF/AtomFEnemyFactory.h"
#include "System/AtomF/AtomFEnemyProjectileSpawn.h"
#include "System/AtomF/AtomFParametersRuntime.h"
#include "System/AtomF/AtomFSceneEntityAdoptQueue.h"
#include "System/AtomF/AtomFScenePlayerLocator.h"
#include "System/AtomF/AtomFSe.h"
#include "System/AtomF/CmpAtomFEnemyChainExplosion.h"
#include "System/AtomF/CmpAtomFEnemyKnockback.h"
#include "System/AtomF/CmpAtomFEnemyLaunchData.h"
#include "System/AtomF/CmpAtomFEnemySpawnIn.h"
#include "System/AtomF/CmpAtomFEnemyTargetedPanic.h"
#include "System/AtomF/CmpAtomFEnemyVariant.h"
#include "System/AtomF/CmpDrawAtomFTelegraph.h"
#include "System/Entity/Components/CmpMeshSphere.h"
#include "System/Entity/Entity.h"
#include "System/Particle/GameCombatParticleEffects.h"
#include "System/Scripting/EntityLuaBinder.h"
#include "System/Scripting/LuaSystem.h"

#include <string>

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

// ---------------------------------------------------------------------------
// パラメータ（parameters.json の読み取り専用ビュー）
// ---------------------------------------------------------------------------

sol::table VariantToTable(sol::state_view lua,
                          const AtomF::EnemyVariantParameters &v) {
  sol::table t = lua.create_table();
  t["name"] = v.name;
  t["moveSpeedMultiplier"] = v.moveSpeedMultiplier;
  t["chargeIntervalSeconds"] = v.chargeIntervalSeconds;
  t["chargeEnabled"] = v.chargeEnabled;
  t["weaveAmplitudeMeters"] = v.weaveAmplitudeMeters;
  t["weaveHz"] = v.weaveHz;
  t["colorR"] = v.colorR;
  t["colorG"] = v.colorG;
  t["colorB"] = v.colorB;
  t["orbitRadiusMeters"] = v.orbitRadiusMeters;
  t["orbitShrinkPerSecond"] = v.orbitShrinkPerSecond;
  t["orbitMinRadiusMeters"] = v.orbitMinRadiusMeters;
  t["keepDistanceMeters"] = v.keepDistanceMeters;
  t["retreatDistanceMeters"] = v.retreatDistanceMeters;
  t["shotIntervalSeconds"] = v.shotIntervalSeconds;
  t["shotTelegraphSeconds"] = v.shotTelegraphSeconds;
  t["shotSpeedMetersPerSecond"] = v.shotSpeedMetersPerSecond;
  t["shotRadiusMeters"] = v.shotRadiusMeters;
  return t;
}

/// self の種類パラメータ。種類を持たなければ nil。
sol::object GetEnemyVariant(sol::this_state state,
                            const LuaEntityHandle &handle) {
  sol::state_view lua(state);
  Entity *entity = LiveEntity(handle);
  if (entity == nullptr || !entity->HasUpdCmp<CmpAtomFEnemyVariant>()) {
    return sol::make_object(lua, sol::lua_nil);
  }
  const CmpAtomFEnemyVariant *variant =
      entity->GetUpdCmp<CmpAtomFEnemyVariant>();
  if (variant == nullptr) {
    return sol::make_object(lua, sol::lua_nil);
  }
  return sol::make_object(lua, VariantToTable(lua, variant->Parameters()));
}

sol::object GetEnemyVariantByName(sol::this_state state,
                                  const std::string &name) {
  sol::state_view lua(state);
  const AtomF::EnemyVariantParameters *variant =
      AtomF::FindEnemyVariantByName(name);
  if (variant == nullptr) {
    return sol::make_object(lua, sol::lua_nil);
  }
  return sol::make_object(lua, VariantToTable(lua, *variant));
}

sol::table GetEnemyParams(sol::this_state state) {
  sol::state_view lua(state);
  const AtomF::EnemyParameters &e =
      AtomF::ParametersRuntime::Instance().Enemy();
  sol::table t = lua.create_table();
  t["hitRadiusMeters"] = e.hitRadiusMeters;
  t["moveSpeedMetersPerSecond"] = e.moveSpeedMetersPerSecond;
  t["chargeIntervalSeconds"] = e.chargeIntervalSeconds;
  t["knockbackSpeedMetersPerSecond"] = e.knockbackSpeedMetersPerSecond;

  sol::table charge = lua.create_table();
  charge["shakeDurationSeconds"] = e.periodicCharge.shakeDurationSeconds;
  charge["chargeDurationSeconds"] = e.periodicCharge.chargeDurationSeconds;
  charge["shakeAmplitudeMeters"] = e.periodicCharge.shakeAmplitudeMeters;
  charge["shakeAngularSpeed"] = e.periodicCharge.shakeAngularSpeed;
  t["periodicCharge"] = charge;

  sol::table replacement = lua.create_table();
  replacement["variantName"] = e.shotReplacement.variantName;
  replacement["flightSeconds"] = e.shotReplacement.flightSeconds;
  replacement["stopSeconds"] = e.shotReplacement.stopSeconds;
  replacement["scriptPath"] = e.shotReplacement.scriptPath;
  t["shotReplacement"] = replacement;
  return t;
}

// ---------------------------------------------------------------------------
// 状態・参照
// ---------------------------------------------------------------------------

/// player 役エンティティ。居なければ nil。
sol::object GetPlayer(sol::this_state state) {
  sol::state_view lua(state);
  Entity *player = AtomF::ScenePlayerLocator::Instance().PlayerEntity();
  if (player == nullptr || !player->IsActive()) {
    return sol::make_object(lua, sol::lua_nil);
  }
  return sol::make_object(lua, MakeEntityHandle(player, false));
}

/// 雑魚の状態 {spawning, dying, knockback, panicking}。
sol::table GetEnemyStatus(sol::this_state state,
                          const LuaEntityHandle &handle) {
  sol::state_view lua(state);
  sol::table t = lua.create_table();
  bool spawning = false;
  bool dying = false;
  bool knockback = false;
  bool panicking = false;
  if (Entity *entity = LiveEntity(handle)) {
    if (entity->HasUpdCmp<CmpAtomFEnemySpawnIn>()) {
      const CmpAtomFEnemySpawnIn *spawnIn =
          entity->GetUpdCmp<CmpAtomFEnemySpawnIn>();
      spawning = spawnIn != nullptr && spawnIn->BlocksLocomotion();
    }
    if (entity->HasUpdCmp<CmpAtomFEnemyChainExplosion>()) {
      const CmpAtomFEnemyChainExplosion *chain =
          entity->GetUpdCmp<CmpAtomFEnemyChainExplosion>();
      dying = chain != nullptr && chain->IsDying();
    }
    if (entity->HasUpdCmp<CmpAtomFEnemyKnockback>()) {
      const CmpAtomFEnemyKnockback *kb =
          entity->GetUpdCmp<CmpAtomFEnemyKnockback>();
      knockback = kb != nullptr && kb->HasActiveKnockback();
    }
    if (entity->HasUpdCmp<CmpAtomFEnemyTargetedPanic>()) {
      const CmpAtomFEnemyTargetedPanic *panic =
          entity->GetUpdCmp<CmpAtomFEnemyTargetedPanic>();
      panicking = panic != nullptr && panic->BlocksLocomotion();
    }
  }
  t["spawning"] = spawning;
  t["dying"] = dying;
  t["knockback"] = knockback;
  t["panicking"] = panicking;
  return t;
}

// ---------------------------------------------------------------------------
// 描画の指示（メッシュの震え・攻撃予告）
// ---------------------------------------------------------------------------

void SetDrawOffset(const LuaEntityHandle &handle, const Math::Vector3 &offset) {
  Entity *entity = LiveEntity(handle);
  if (entity == nullptr || !entity->HasDrawCmp<CmpMeshSphere>()) {
    return;
  }
  if (CmpMeshSphere *mesh = entity->GetDrawCmp<CmpMeshSphere>()) {
    mesh->SetDrawOffset(offset);
  }
}

CmpDrawAtomFTelegraph *TelegraphOf(const LuaEntityHandle &handle) {
  Entity *entity = LiveEntity(handle);
  if (entity == nullptr || !entity->HasDrawCmp<CmpDrawAtomFTelegraph>()) {
    return nullptr;
  }
  return entity->GetDrawCmp<CmpDrawAtomFTelegraph>();
}

void ClearTelegraph(const LuaEntityHandle &handle) {
  if (CmpDrawAtomFTelegraph *telegraph = TelegraphOf(handle)) {
    telegraph->Clear();
  }
}

void AddTelegraphLine(const LuaEntityHandle &handle, const Math::Vector3 &from,
                      const Math::Vector3 &to, const float width, const float r,
                      const float g, const float b, const float a) {
  if (CmpDrawAtomFTelegraph *telegraph = TelegraphOf(handle)) {
    telegraph->AddLine(from, to, width, Math::Vector4{r, g, b, a});
  }
}

void AddTelegraphRing(const LuaEntityHandle &handle,
                      const Math::Vector3 &center, const float radius,
                      const float width, const float r, const float g,
                      const float b, const float a) {
  if (CmpDrawAtomFTelegraph *telegraph = TelegraphOf(handle)) {
    telegraph->AddRing(center, radius, width, Math::Vector4{r, g, b, a});
  }
}

// ---------------------------------------------------------------------------
// 生成（更新中に呼んでよい。更新走査後にシーンへ採用される）
// ---------------------------------------------------------------------------

void SpawnProjectile(const Math::Vector3 &position,
                     const Math::Vector3 &directionXZ, const float speed,
                     const float radius, const float r, const float g,
                     const float b) {
  AtomF::SpawnEnemyProjectile(position, directionXZ, speed, radius,
                              Math::Vector4{r, g, b, 1.0f});
}

/// 種類名で雑魚を 1 体生成する。launch を渡すと弾として撃ち出す雑魚になる
/// （{vx, vz, flightSeconds, stopSeconds, scriptPath}）。種類が無ければ false。
bool SpawnEnemy(const std::string &variantName, const Math::Vector3 &position,
                const sol::optional<sol::table> launch) {
  const AtomF::EnemyVariantParameters *variant =
      AtomF::FindEnemyVariantByName(variantName);
  if (variant == nullptr) {
    return false;
  }
  static int serial = 2000000;
  if (launch) {
    const sol::table &t = *launch;
    AtomF::EnemyLaunchSpec spec{};
    spec.velocityXZ = Math::Vector3{t.get_or("vx", 0.0f), 0.0f,
                                    t.get_or("vz", 0.0f)};
    spec.flightSeconds = t.get_or("flightSeconds", spec.flightSeconds);
    spec.stopSeconds = t.get_or("stopSeconds", spec.stopSeconds);
    spec.scriptPath = t.get_or<std::string>("scriptPath", std::string{});
    AtomF::EnqueueSceneEntityAdopt(
        AtomF::CreateEnemyEntity(*variant, position, ++serial, &spec));
  } else {
    AtomF::EnqueueSceneEntityAdopt(
        AtomF::CreateEnemyEntity(*variant, position, ++serial));
  }
  return true;
}

// ---------------------------------------------------------------------------
// 演出（パーティクル・SE）
// ---------------------------------------------------------------------------

void PlayEffect(const std::string &fileName, const Math::Vector3 &position) {
  Particle::Combat::PlayNamedOneShotEffect(fileName.c_str(), position);
}

/// name: enemyShot / bossBulletWarn / bossMeleeWarn / bossShot / bossHit /
///       bossHpBarGlow / bossDeathBoom
void PlaySe(const std::string &name) {
  if (name == "enemyShot") {
    AtomF::PlayAtomFEnemyShotSe();
  } else if (name == "bossBulletWarn") {
    AtomF::PlayBossBulletWarnSe();
  } else if (name == "bossMeleeWarn") {
    AtomF::PlayBossMeleeWarnSe();
  } else if (name == "bossShot") {
    AtomF::PlayBossShotSe();
  } else if (name == "bossHit") {
    AtomF::PlayBossHitSe();
  } else if (name == "bossHpBarGlow") {
    AtomF::PlayBossHpBarGlowSe();
  } else if (name == "bossDeathBoom") {
    AtomF::PlayBossDeathBoomSe();
  }
}

} // namespace

void AtomFLuaBinder::Register(sol::state &lua) {
  sol::table atomF = lua.create_named_table("AtomF");
  // 撃ち出された雑魚
  atomF.set_function("getEnemyLaunch", &GetEnemyLaunch);
  atomF.set_function("setEnemyLocomotionLocked", &SetEnemyLocomotionLocked);
  atomF.set_function("isEnemyInterrupted", &IsEnemyInterrupted);
  // パラメータ
  atomF.set_function("getEnemyVariant", &GetEnemyVariant);
  atomF.set_function("getEnemyVariantByName", &GetEnemyVariantByName);
  atomF.set_function("getEnemyParams", &GetEnemyParams);
  // 状態・参照
  atomF.set_function("getPlayer", &GetPlayer);
  atomF.set_function("getEnemyStatus", &GetEnemyStatus);
  // 描画の指示
  atomF.set_function("setDrawOffset", &SetDrawOffset);
  atomF.set_function("clearTelegraph", &ClearTelegraph);
  atomF.set_function("addTelegraphLine", &AddTelegraphLine);
  atomF.set_function("addTelegraphRing", &AddTelegraphRing);
  // 生成
  atomF.set_function("spawnProjectile", &SpawnProjectile);
  atomF.set_function("spawnEnemy", &SpawnEnemy);
  // 演出
  atomF.set_function("playEffect", &PlayEffect);
  atomF.set_function("playSe", &PlaySe);
}

} // namespace Atrum::Script
