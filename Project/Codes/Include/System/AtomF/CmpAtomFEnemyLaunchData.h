#pragma once

#include "System/Entity/ComponentUpd.h"

namespace Atrum {

/// 射手に「弾」として撃ち出された雑魚のデータ。ロジックは持たない。
/// 飛行→停止→通常挙動への切り替えは Lua（Assets/Scripts/atomF/enemy_launched.lua）が行い、
/// この値を AtomF.getEnemyLaunch / setEnemyLocomotionLocked 経由で読み書きする。
/// locomotionLocked_ が true の間は CmpAtomFEnemyWalkToPlayer が歩かない
/// （付随する CmpScriptUpd が無効化されている場合は、固着を避けるため無視される）。
class CmpAtomFEnemyLaunchData final : public ComponentUpd {
public:
  constexpr UpdCmpGroup UpdGroup() const override {
    return UpdCmpGroup::MOVEMENT;
  }

  void ResolveDependence() override {}
  void Update() override {}

  void Set(const float velocityX, const float velocityZ,
           const float flightSeconds, const float stopSeconds) {
    velocityX_ = velocityX;
    velocityZ_ = velocityZ;
    flightSeconds_ = flightSeconds;
    stopSeconds_ = stopSeconds;
  }
  float VelocityX() const { return velocityX_; }
  float VelocityZ() const { return velocityZ_; }
  float FlightSeconds() const { return flightSeconds_; }
  float StopSeconds() const { return stopSeconds_; }

  bool IsLocomotionLocked() const { return locomotionLocked_; }
  void SetLocomotionLocked(const bool locked) { locomotionLocked_ = locked; }

private:
  float velocityX_ = 0.0f;
  float velocityZ_ = 0.0f;
  float flightSeconds_ = 0.0f;
  float stopSeconds_ = 0.0f;
  bool locomotionLocked_ = false;
};

} // namespace Atrum
