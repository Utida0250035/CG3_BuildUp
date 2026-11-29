---@meta
-- atomF 雑魚をスクリプトから制御する Lua API の型定義（VS Code + Lua Language Server 用。実行はされない）。
-- 実装: Project/Codes/Source/System/Scripting/AtomFLuaBinder.cpp

---@class AtomFEnemyLaunch
---@field vx number 飛行中の X 速度(m/s)
---@field vz number 飛行中の Z 速度(m/s)
---@field flightSeconds number 直進を続ける秒数
---@field stopSeconds number 直進後に停止する秒数

---@class AtomF
AtomF = {}
--- 撃ち出された雑魚の撃ち出し情報。撃ち出された雑魚でなければ nil
---@param self Entity
---@return AtomFEnemyLaunch|nil
function AtomF.getEnemyLaunch(self) end
--- 雑魚の歩行を止める(true)／通常挙動へ戻す(false)。撃ち出された雑魚のみ有効
---@param self Entity
---@param locked boolean
function AtomF.setEnemyLocomotionLocked(self, locked) end
--- 爆散中・吹き飛び中・焦り中なら true
---@param self Entity
---@return boolean
function AtomF.isEnemyInterrupted(self) end
