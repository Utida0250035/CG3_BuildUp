#pragma once

#include "Math/Vector3.h"
#include "System/Entity/ComponentUpd.h"

namespace Atrum {

/// atomF の敵・ボスの表示モデルを、狙っている方向へ向ける（見た目だけ）。
/// 通常は自機、射手の予備動作中は照準、撃ち出された直後は飛行方向、
/// ボスの突進・跳躍は進行方向。吹き飛び・爆散・焦り・硬直の間は直前の向きを保つ。
class CmpAtomFFacing final : public ComponentUpd {
public:
  constexpr UpdCmpGroup UpdGroup() const override {
    return UpdCmpGroup::PRE_RENDER;
  }

  void ResolveDependence() override;
  void Update() override;

private:
  /// 向けたい方向を求める。向きを保つ場面では false。
  bool TryResolveDirectionXZ(Math::Vector3 &outDirection);

  class FrameDeltaTime *frameDeltaTime_ = nullptr;
  float yawRadians_ = 0.0f;
  /// 最初の 1 回は旋回させず、直接その向きにする。
  bool hasYaw_ = false;
};

} // namespace Atrum
