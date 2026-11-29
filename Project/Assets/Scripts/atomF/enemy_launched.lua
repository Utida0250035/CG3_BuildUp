-- 射手に「弾」として撃ち出された雑魚の進行（CmpScriptUpd に指定して使う）。
-- 撃ち出し → flightSeconds だけ直進 → stopSeconds 停止 → 歩行ロックを解除し、
-- その雑魚種類本来の挙動（C++ の CmpAtomFEnemyWalkToPlayer）へ引き継ぐ。
-- 撃ち出し情報（速度・時間）は C++ が AtomF.getEnemyLaunch で渡す。型定義は _api/atomF.d.lua
local M = {}

-- 状態はインスタンスごと（このチャンクはエンティティごとに実行される）
local launch = nil
local elapsed = 0.0
local released = false

---@param dt number
---@param self Entity
function M.onUpdate(dt, self)
  if released then
    return
  end
  if launch == nil then
    launch = AtomF.getEnemyLaunch(self)
    if launch == nil then
      return
    end
  end

  -- 爆散中・吹き飛び中・焦り中は進行を止め、それぞれの挙動に任せる
  if AtomF.isEnemyInterrupted(self) then
    return
  end

  elapsed = elapsed + dt
  if elapsed < launch.flightSeconds then
    self:translate(Vec3(launch.vx * dt, 0, launch.vz * dt))
  elseif elapsed >= launch.flightSeconds + launch.stopSeconds then
    AtomF.setEnemyLocomotionLocked(self, false)
    released = true
  end
end

return M
