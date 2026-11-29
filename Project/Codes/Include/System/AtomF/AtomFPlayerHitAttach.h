#pragma once

namespace Atrum {
class Entity;
}

namespace Atrum::AtomF {

/// 自機に半径b（parameters の hitRadiusMeters）の球当たりを付与する。未付なら CmpHitSphere を追加する。
/// この当たりは自機本体の被弾判定。エイム表示や予測カプセルなど、本体以外の球は足さない
/// （敵との接触・敵弾・爆発がそのまま HP の減少になる）。
void AttachPlayerHitSphere(Entity &entity);

} // namespace Atrum::AtomF