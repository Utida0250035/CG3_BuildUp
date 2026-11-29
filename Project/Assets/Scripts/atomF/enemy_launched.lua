-- 射手に「弾」として撃ち出された雑魚の進行（CmpScriptUpd に指定して使う）。
-- 撃ち出し → flightSeconds だけ直進 → stopSeconds 停止 → 歩行ロックを解除し、
-- その雑魚種類本来の挙動へ引き継ぐ。
-- 撃ち出し情報（速度・時間）は C++ が AtomF.getEnemyLaunch で渡す。型定義は _api/atomF.d.lua
--
-- 単体のスクリプトとして使う（C++ 版の挙動と併用する場合）ほか、
-- enemy_behavior.lua から require して step を呼ぶ使い方もある（Lua 版の挙動）。
local M = {}

--- 撃ち出された雑魚の進行を 1 フレーム進める。state は呼び出し側が持つテーブル（インスタンスごと）。
--- 戻り値: 飛行中・停止中なら true。完了済み、または撃ち出された雑魚でなければ false。
---@param state table
---@param dt number
---@param self Entity
---@return boolean
function M.step(state, dt, self)
  if state.finished then
    return false
  end
  if state.launch == nil then
    state.launch = AtomF.getEnemyLaunch(self)
    if state.launch == nil then
      state.finished = true -- 撃ち出された雑魚ではない
      return false
    end
    state.elapsed = 0.0
  end

  -- 爆散中・吹き飛び中・焦り中は進行を止め、それぞれの挙動に任せる
  if AtomF.isEnemyInterrupted(self) then
    return true
  end

  local launch = state.launch
  state.elapsed = state.elapsed + dt
  if state.elapsed < launch.flightSeconds then
    self:translate(Vec3(launch.vx * dt, 0, launch.vz * dt))
  elseif state.elapsed >= launch.flightSeconds + launch.stopSeconds then
    AtomF.setEnemyLocomotionLocked(self, false)
    state.finished = true
    return false
  end
  return true
end

-- 単体スクリプトとして使う場合の状態（このチャンクはエンティティごとに実行される）
local state = {}

---@param dt number
---@param self Entity
function M.onUpdate(dt, self)
  M.step(state, dt, self)
end

return M
