#include "System/AtomF/CmpAtomFFacing.h"

#include "System/AtomF/AtomFScenePlayerLocator.h"
#include "System/AtomF/CmpAtomFBoss.h"
#include "System/AtomF/CmpAtomFEnemyChainExplosion.h"
#include "System/AtomF/CmpAtomFEnemyKnockback.h"
#include "System/AtomF/CmpAtomFEnemyLaunchData.h"
#include "System/AtomF/CmpAtomFEnemyShooter.h"
#include "System/AtomF/CmpAtomFEnemyTargetedPanic.h"
#include "System/DeltaTime.h"
#include "System/Entity/Components/CmpMeshSphere.h"
#include "System/Entity/Components/CmpScriptUpd.h"
#include "System/Entity/Entity.h"

#include <algorithm>
#include <cmath>

namespace Atrum {

namespace {

constexpr float kPi = 3.14159265f;
/// 旋回の速さ（ラジアン毎秒）。半回転に 0.25 秒。
constexpr float kTurnRadiansPerSecond = kPi * 4.0f;

} // namespace

void CmpAtomFFacing::ResolveDependence() {
  frameDeltaTime_ = ::Atrum::EngineFrameDeltaTime();
}

bool CmpAtomFFacing::TryResolveDirectionXZ(Math::Vector3 &outDirection) {
  Entity &owner = RefOwner();

  if (owner.HasUpdCmp<CmpAtomFBoss>()) {
    const CmpAtomFBoss *boss = owner.GetUpdCmp<CmpAtomFBoss>();
    return boss != nullptr && boss->TryGetFacingDirectionXZ(outDirection);
  }

  if (owner.HasUpdCmp<CmpAtomFEnemyChainExplosion>()) {
    if (const CmpAtomFEnemyChainExplosion *chain =
            owner.GetUpdCmp<CmpAtomFEnemyChainExplosion>();
        chain != nullptr && chain->IsDying()) {
      return false;
    }
  }
  if (owner.HasUpdCmp<CmpAtomFEnemyKnockback>()) {
    if (const CmpAtomFEnemyKnockback *knockback =
            owner.GetUpdCmp<CmpAtomFEnemyKnockback>();
        knockback != nullptr && knockback->HasActiveKnockback()) {
      return false;
    }
  }
  if (owner.HasUpdCmp<CmpAtomFEnemyTargetedPanic>()) {
    if (const CmpAtomFEnemyTargetedPanic *panic =
            owner.GetUpdCmp<CmpAtomFEnemyTargetedPanic>();
        panic != nullptr && panic->BlocksLocomotion()) {
      return false;
    }
  }

  if (owner.HasUpdCmp<CmpAtomFEnemyShooter>()) {
    if (const CmpAtomFEnemyShooter *shooter =
            owner.GetUpdCmp<CmpAtomFEnemyShooter>();
        shooter != nullptr && shooter->BlocksLocomotion()) {
      outDirection = shooter->AimDirectionXZ();
      return true;
    }
  }

  // 撃ち出された直後は飛んでいく向き（歩行を抑えている条件と同じ）。
  if (owner.HasUpdCmp<CmpAtomFEnemyLaunchData>()) {
    const CmpAtomFEnemyLaunchData *launch =
        owner.GetUpdCmp<CmpAtomFEnemyLaunchData>();
    const CmpScriptUpd *script = owner.HasUpdCmp<CmpScriptUpd>()
                                     ? owner.GetUpdCmp<CmpScriptUpd>()
                                     : nullptr;
    if (launch != nullptr && launch->IsLocomotionLocked() &&
        script != nullptr && !script->IsDisabled()) {
      outDirection = {launch->VelocityX(), 0.0f, launch->VelocityZ()};
      return true;
    }
  }

  const Entity *player = AtomF::ScenePlayerLocator::Instance().PlayerEntity();
  if (player == nullptr || !player->IsActive()) {
    return false;
  }
  outDirection = player->GetWorldPosition() - owner.GetWorldPosition();
  return true;
}

void CmpAtomFFacing::Update() {
  if (frameDeltaTime_ == nullptr || !RefOwner().HasDrawCmp<CmpMeshSphere>()) {
    return;
  }
  CmpMeshSphere *mesh = RefOwner().GetDrawCmp<CmpMeshSphere>();
  if (mesh == nullptr) {
    return;
  }

  Math::Vector3 direction{};
  if (!TryResolveDirectionXZ(direction) ||
      direction.x * direction.x + direction.z * direction.z < 1e-6f) {
    return;
  }

  // Matrix4x4::RotateY はモデル正面の +Z を (-sin, 0, cos) へ向ける。
  const float targetYaw = std::atan2(-direction.x, direction.z);
  if (!hasYaw_) {
    hasYaw_ = true;
    yawRadians_ = targetYaw;
  } else {
    const float difference =
        std::remainder(targetYaw - yawRadians_, kPi * 2.0f);
    const float step =
        kTurnRadiansPerSecond * frameDeltaTime_->GetDeltaTime();
    yawRadians_ += std::clamp(difference, -step, step);
  }
  mesh->SetModelYaw(yawRadians_);
}

} // namespace Atrum
