#pragma once

#include "Math/Vector3.h"
#include "System/AtomF/AtomFParametersRuntime.h"

#include <memory>
#include <string>

namespace Atrum {
class Entity;
}

namespace Atrum::AtomF {

/// parameters の enemy.variants から名前で探す。無ければ nullptr。
const EnemyVariantParameters *FindEnemyVariantByName(const std::string &name);

/// 射手に「弾」として撃ち出される雑魚の撃ち出し情報。
/// 飛行・停止・通常挙動への切り替えは scriptPath の Lua が行う（C++ はデータのみ保持）。
struct EnemyLaunchSpec {
  Math::Vector3 velocityXZ{};
  float flightSeconds = 1.0f;
  float stopSeconds = 0.3f;
  /// Assets/Scripts 基準の Lua スクリプト（CmpScriptUpd に設定する）。
  std::string scriptPath;
};

/// 雑魚敵 1 体を組み立てる（ResolveDependencies / Initialize 済み）。
/// groundPosition は XZ のみ使い、高さは本体半径に合わせる。全種 Hp1・耐久系能力なし。
/// launch が非 null なら弾として撃ち出す雑魚として組み立てる（出現演出なし・歩行を一時停止・
/// Lua スクリプトを付与）。
std::unique_ptr<Entity> CreateEnemyEntity(const EnemyVariantParameters &variant,
                                          const Math::Vector3 &groundPosition,
                                          int serialNumber,
                                          const EnemyLaunchSpec *launch = nullptr);

} // namespace Atrum::AtomF
