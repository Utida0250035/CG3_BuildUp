#include "System/AtomF/AtomFEnemyFactory.h"

#include "Math/Transform.h"
#include "Math/Vector4.h"
#include "System/AtomF/AtomFArenaContainmentAttach.h"
#include "System/AtomF/AtomFEnemyHitAttach.h"
#include "System/AtomF/AtomFMeshModelAttach.h"
#include "System/AtomF/AtomFParametersAccess.h"
#include "System/AtomF/CmpAtomFEnemyChainExplosion.h"
#include "System/AtomF/CmpAtomFEnemyKnockback.h"
#include "System/AtomF/CmpAtomFEnemyKnockbackFx.h"
#include "System/AtomF/CmpAtomFEnemyKnockbackPredictCapsule.h"
#include "System/AtomF/CmpAtomFEnemyLaunchData.h"
#include "System/AtomF/CmpAtomFEnemyPeriodicCharge.h"
#include "System/AtomF/CmpAtomFEnemyShooter.h"
#include "System/AtomF/CmpAtomFEnemySpawnIn.h"
#include "System/AtomF/CmpAtomFEnemyTargetedPanic.h"
#include "System/AtomF/CmpAtomFEnemyVariant.h"
#include "System/AtomF/CmpAtomFEnemyWalkToPlayer.h"
#include "System/AtomF/CmpDrawAtomFTelegraph.h"
#include "System/AtomF/CmpDrawAtomFEnemyKnockbackPredictCapsule.h"
#include "System/Entity/Components/CmpChildEntitys.h"
#include "System/Entity/Components/CmpMeshSphere.h"
#include "System/Entity/Components/CmpParticleEmitter.h"
#include "System/Entity/Components/CmpScriptUpd.h"
#include "System/Entity/Entity.h"
#include "System/Entity/EntityTagRegistry.h"

namespace Atrum::AtomF {

const EnemyVariantParameters *FindEnemyVariantByName(const std::string &name) {
  const auto &variants = ParametersRuntime::Instance().Enemy().variants;
  for (const EnemyVariantParameters &variant : variants) {
    if (variant.name == name) {
      return &variant;
    }
  }
  return nullptr;
}

std::unique_ptr<Entity> CreateEnemyEntity(const EnemyVariantParameters &variant,
                                          const Math::Vector3 &groundPosition,
                                          const int serialNumber,
                                          const EnemyLaunchSpec *launch) {
  EntityTagRegistry &tags = EntityTagRegistry::Instance();
  tags.EnsureLoaded();

  const float bodyRadius = ResolveEnemyBodyRadiusMeters();
  const std::string enemyName = "AtomFEnemy_" + std::to_string(serialNumber);

  std::unique_ptr<Entity> enemy = std::make_unique<Entity>(enemyName);
  enemy->AddTag(tags.TagNameForRole("enemy"));

  Math::TransformLH initialTransform{};
  initialTransform.translate = {groundPosition.x, bodyRadius, groundPosition.z};
  enemy->SetInitialTransform(initialTransform);

  enemy->AddUpdCmp<CmpAtomFEnemyVariant>();
  enemy->GetUpdCmp<CmpAtomFEnemyVariant>()->SetParameters(variant);

  enemy->AddUpdCmp<CmpAtomFEnemyKnockback>();
  enemy->AddUpdCmp<CmpAtomFEnemyChainExplosion>();
  enemy->AddUpdCmp<CmpAtomFEnemyTargetedPanic>();
  enemy->AddUpdCmp<CmpAtomFEnemyKnockbackPredictCapsule>();
  enemy->AddDrawCmp<CmpDrawAtomFEnemyKnockbackPredictCapsule>();
  // 挙動（歩行・突進・射撃）は parameters.json の enemy.behavior.mode で C++ / Lua を切り替える。
  const EnemyBehaviorParameters &behavior =
      ParametersRuntime::Instance().Enemy().behavior;
  const bool luaBehavior = behavior.IsLua();
  if (!luaBehavior) {
    enemy->AddUpdCmp<CmpAtomFEnemyWalkToPlayer>();
    enemy->AddUpdCmp<CmpAtomFEnemyPeriodicCharge>();
  }
  if (launch == nullptr) {
    enemy->AddUpdCmp<CmpAtomFEnemySpawnIn>();
  } else {
    // 撃ち出された雑魚: 出現演出なし。飛行・停止の進行は Lua が担う。
    enemy->AddUpdCmp<CmpAtomFEnemyLaunchData>();
    if (CmpAtomFEnemyLaunchData *data =
            enemy->GetUpdCmp<CmpAtomFEnemyLaunchData>()) {
      data->Set(launch->velocityXZ.x, launch->velocityXZ.z,
                launch->flightSeconds, launch->stopSeconds);
      data->SetLocomotionLocked(true);
    }
    // Lua 版の挙動では、撃ち出しの進行も挙動スクリプトが担う（CmpScriptUpd は 1 つだけ）。
    if (!luaBehavior && !launch->scriptPath.empty()) {
      enemy->AddUpdCmp<CmpScriptUpd>();
      if (CmpScriptUpd *script = enemy->GetUpdCmp<CmpScriptUpd>()) {
        script->SetScriptPath(launch->scriptPath);
      }
    }
  }
  enemy->AddDrawCmp<CmpDrawAtomFTelegraph>();
  if (luaBehavior) {
    enemy->AddUpdCmp<CmpScriptUpd>();
    if (CmpScriptUpd *script = enemy->GetUpdCmp<CmpScriptUpd>()) {
      script->SetScriptPath(behavior.scriptPath);
    }
  } else if (variant.shotIntervalSeconds > 0.0f) {
    enemy->AddUpdCmp<CmpAtomFEnemyShooter>();
  }

  enemy->AddDrawCmp<CmpMeshSphere>();
  CmpMeshSphere *mesh = enemy->GetDrawCmp<CmpMeshSphere>();
  if (mesh != nullptr) {
    mesh->SetRadius(bodyRadius);
    mesh->SetColor(
        Math::Vector4{variant.colorR, variant.colorG, variant.colorB, 1.0f});
    mesh->SetSubdivision(10);
    mesh->SetLightingEnabled(false);
    AttachMeshModel(*mesh, ResolveEnemyModelName());
  }

  AttachArenaContainmentForEnemy(*enemy);
  AttachEnemyHitSphere(*enemy);

  // 吹き飛び演出: 子エンティティにエミッタを付け、敵の行列を親として継承する。
  std::unique_ptr<Entity> trailChild =
      std::make_unique<Entity>(enemyName + "_KnockbackTrail");
  trailChild->AddUpdCmp<CmpParticleEmitter>();
  CmpParticleEmitter *trailEmitter = trailChild->GetUpdCmp<CmpParticleEmitter>();
  trailEmitter->SetJsonFilePath("atomf_knockback_trail.json");
  trailEmitter->SetInheritOwnerMatrix(true);
  trailEmitter->SetEmitEnabled(false);
  // 発生範囲の幅を敵の直径と同程度にする（円の半径 = 敵の半径）。
  trailEmitter->SetEmitCircleRadiusOverride(bodyRadius);

  std::unique_ptr<Entity> auraChild =
      std::make_unique<Entity>(enemyName + "_KnockbackAura");
  auraChild->AddUpdCmp<CmpParticleEmitter>();
  CmpParticleEmitter *auraEmitter = auraChild->GetUpdCmp<CmpParticleEmitter>();
  auraEmitter->SetJsonFilePath("atomf_knockback_aura.json");
  auraEmitter->SetInheritOwnerMatrix(true);
  auraEmitter->SetEmitEnabled(false);

  enemy->AddUpdCmp<CmpChildEntitys>();
  enemy->GetUpdCmp<CmpChildEntitys>()->AddChilds(
      {trailChild.release(), auraChild.release()});
  enemy->AddUpdCmp<CmpAtomFEnemyKnockbackFx>();
  CmpAtomFEnemyKnockbackFx *knockbackFx =
      enemy->GetUpdCmp<CmpAtomFEnemyKnockbackFx>();
  knockbackFx->SetTrailEmitter(trailEmitter);
  knockbackFx->SetAuraEmitter(auraEmitter);

  enemy->ResolveDependencies();
  enemy->Initialize();
  return enemy;
}

} // namespace Atrum::AtomF
