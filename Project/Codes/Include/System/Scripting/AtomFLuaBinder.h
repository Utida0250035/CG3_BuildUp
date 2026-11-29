#pragma once

#include "System/Scripting/ILuaBinder.h"

namespace Atrum::Script {

/// atomF のロジックをスクリプトで書くための API を Lua へ公開する（型定義は Assets/Scripts/_api/atomF.d.lua）。
/// ロジックは Lua 側に置き、C++ は状態・パラメータの読み書きと生成・描画・演出の窓口のみ。
///   撃ち出された雑魚 … getEnemyLaunch / setEnemyLocomotionLocked / isEnemyInterrupted
///   パラメータ       … getEnemyVariant / getEnemyVariantByName / getEnemyParams（読み取り専用）
///   状態・参照       … getPlayer / getEnemyStatus
///   描画の指示       … setDrawOffset / clearTelegraph / addTelegraphLine / addTelegraphRing
///   生成             … spawnProjectile / spawnEnemy
///   演出             … playEffect / playSe
class AtomFLuaBinder final : public ILuaBinder {
public:
  void Register(sol::state &lua) override;
};

} // namespace Atrum::Script
