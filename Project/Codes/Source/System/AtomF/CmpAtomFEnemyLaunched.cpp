#include "System/AtomF/CmpAtomFEnemyLaunched.h"

#include "System/AtomF/CmpAtomFEnemyChainExplosion.h"
#include "System/AtomF/CmpAtomFEnemyKnockback.h"
#include "System/AtomF/CmpAtomFEnemyTargetedPanic.h"
#include "System/DeltaTime.h"
#include "System/Entity/Entity.h"

namespace Atrum {

void CmpAtomFEnemyLaunched::ResolveDependence() {
  frameDeltaTime_ = ::Atrum::EngineFrameDeltaTime();
}

void CmpAtomFEnemyLaunched::Launch(const Math::Vector3 &velocityXZ,
                                   const float flightSeconds,
                                   const float stopSeconds) {
  velocity_ = velocityXZ;
  velocity_.y = 0.0f;
  flightSeconds_ = flightSeconds;
  stopSeconds_ = stopSeconds;
  elapsedSeconds_ = 0.0f;
  active_ = true;
}

void CmpAtomFEnemyLaunched::Update() {
  if (!active_ || frameDeltaTime_ == nullptr) {
    return;
  }

  // 爆散中・吹き飛び中・焦り中は、それぞれの挙動に任せて進行を止める。
  if (RefOwner().HasUpdCmp<CmpAtomFEnemyChainExplosion>()) {
    if (const CmpAtomFEnemyChainExplosion *chain =
            RefOwner().GetUpdCmp<CmpAtomFEnemyChainExplosion>();
        chain != nullptr && chain->IsDying()) {
      return;
    }
  }
  if (RefOwner().HasUpdCmp<CmpAtomFEnemyKnockback>()) {
    if (const CmpAtomFEnemyKnockback *knockback =
            RefOwner().GetUpdCmp<CmpAtomFEnemyKnockback>();
        knockback != nullptr && knockback->HasActiveKnockback()) {
      return;
    }
  }
  if (RefOwner().HasUpdCmp<CmpAtomFEnemyTargetedPanic>()) {
    if (const CmpAtomFEnemyTargetedPanic *panic =
            RefOwner().GetUpdCmp<CmpAtomFEnemyTargetedPanic>();
        panic != nullptr && panic->BlocksLocomotion()) {
      return;
    }
  }

  const float dt = frameDeltaTime_->GetDeltaTime();
  elapsedSeconds_ += dt;

  if (elapsedSeconds_ < flightSeconds_) {
    RefOwner().RefTransform().translate += velocity_ * dt;
    return;
  }
  if (elapsedSeconds_ < flightSeconds_ + stopSeconds_) {
    return; // 停止中
  }
  active_ = false; // 以降は runner 本来の挙動（自機へ向かって走る）
}

} // namespace Atrum
