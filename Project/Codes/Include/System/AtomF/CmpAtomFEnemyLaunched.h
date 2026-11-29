#pragma once

#include "Math/Vector3.h"
#include "System/Entity/ComponentUpd.h"

namespace Atrum {

/// 射手に「弾」として撃ち出された雑魚用。一定時間まっすぐ飛び、止まったあと通常挙動へ移る。
/// 飛行中・停止中は BlocksLocomotion() が true になり、歩行（CmpAtomFEnemyWalkToPlayer）を抑える。
/// 吹き飛び中・爆散中・焦り中は進行を一時停止する（それぞれの挙動に任せる）。
class CmpAtomFEnemyLaunched final : public ComponentUpd {
public:
  constexpr UpdCmpGroup UpdGroup() const override {
    return UpdCmpGroup::MOVEMENT;
  }

  void ResolveDependence() override;
  void Update() override;

  /// 撃ち出しを開始する。velocityXZ は飛行中の速度（Y は無視）。
  void Launch(const Math::Vector3 &velocityXZ, float flightSeconds,
              float stopSeconds);

  bool BlocksLocomotion() const { return active_; }

private:
  class FrameDeltaTime *frameDeltaTime_ = nullptr;
  bool active_ = false;
  Math::Vector3 velocity_{};
  float flightSeconds_ = 0.0f;
  float stopSeconds_ = 0.0f;
  float elapsedSeconds_ = 0.0f;
};

} // namespace Atrum
