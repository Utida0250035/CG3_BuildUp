#pragma once

#include "System/Scripting/ILuaBinder.h"

namespace Atrum::Script {

/// atomF の雑魚をスクリプトから制御するための最小限の API を Lua へ公開する
/// （型定義は Assets/Scripts/_api/atomF.d.lua）。ロジックは Lua 側に置き、C++ は状態の読み書きのみ。
///   AtomF.getEnemyLaunch(self)              … 撃ち出し情報 {vx, vz, flightSeconds, stopSeconds}。無ければ nil
///   AtomF.setEnemyLocomotionLocked(self, b) … 雑魚の歩行を止める／戻す
///   AtomF.isEnemyInterrupted(self)          … 爆散中・吹き飛び中・焦り中なら true
class AtomFLuaBinder final : public ILuaBinder {
public:
  void Register(sol::state &lua) override;
};

} // namespace Atrum::Script
