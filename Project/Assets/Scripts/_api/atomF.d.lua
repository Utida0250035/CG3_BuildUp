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

-- ---------------------------------------------------------------------------
-- パラメータ（parameters.json の読み取り専用ビュー。呼ぶたびに新しいテーブルを返す）
-- ---------------------------------------------------------------------------

---@class AtomFEnemyVariant
---@field name string
---@field moveSpeedMultiplier number enemy.moveSpeedMetersPerSecond への倍率
---@field chargeIntervalSeconds number 0 以下なら enemy.chargeIntervalSeconds を使う
---@field chargeEnabled boolean
---@field weaveAmplitudeMeters number 蛇行の振幅（0 で直進）
---@field weaveHz number
---@field colorR number
---@field colorG number
---@field colorB number
---@field orbitRadiusMeters number 0 より大きいと周回
---@field orbitShrinkPerSecond number
---@field orbitMinRadiusMeters number
---@field keepDistanceMeters number 0 より大きいとこの距離で立ち止まる
---@field retreatDistanceMeters number 0 より大きいとこの距離より近づかれたら後退
---@field shotIntervalSeconds number 0 より大きいと射手
---@field shotTelegraphSeconds number
---@field shotSpeedMetersPerSecond number
---@field shotRadiusMeters number

---@class AtomFEnemyParams
---@field hitRadiusMeters number
---@field moveSpeedMetersPerSecond number
---@field chargeIntervalSeconds number
---@field knockbackSpeedMetersPerSecond number
---@field periodicCharge {shakeDurationSeconds:number, chargeDurationSeconds:number, shakeAmplitudeMeters:number, shakeAngularSpeed:number}
---@field shotReplacement {variantName:string, flightSeconds:number, stopSeconds:number, scriptPath:string}

--- self の種類パラメータ。種類を持たなければ nil
---@param self Entity
---@return AtomFEnemyVariant|nil
function AtomF.getEnemyVariant(self) end
--- 種類名で探す。無ければ nil
---@param name string
---@return AtomFEnemyVariant|nil
function AtomF.getEnemyVariantByName(name) end
---@return AtomFEnemyParams
function AtomF.getEnemyParams() end

-- ---------------------------------------------------------------------------
-- 状態・参照
-- ---------------------------------------------------------------------------

--- player 役エンティティ。居ない／非アクティブなら nil
---@return Entity|nil
function AtomF.getPlayer() end

---@class AtomFEnemyStatus
---@field spawning boolean 出現演出中
---@field dying boolean 爆散中
---@field knockback boolean 吹き飛び中
---@field panicking boolean 予測判定に当たって焦り中
---@param self Entity
---@return AtomFEnemyStatus
function AtomF.getEnemyStatus(self) end

-- ---------------------------------------------------------------------------
-- 描画の指示（メッシュの震え・攻撃予告。持ち主が毎フレーム clear → add する）
-- ---------------------------------------------------------------------------

--- メッシュの描画オフセット（当たり判定は動かない）。Vec3(0,0,0) で戻す
---@param self Entity
---@param offset Vec3
function AtomF.setDrawOffset(self, offset) end
---@param self Entity
function AtomF.clearTelegraph(self) end
--- 床（XZ）上の線。from/to はワールド座標、色は 0〜1
---@param self Entity
---@param from Vec3
---@param to Vec3
---@param width number
---@param r number
---@param g number
---@param b number
---@param a number
function AtomF.addTelegraphLine(self, from, to, width, r, g, b, a) end
--- 床（XZ）上の輪。center はワールド座標
---@param self Entity
---@param center Vec3
---@param radius number
---@param width number
---@param r number
---@param g number
---@param b number
---@param a number
function AtomF.addTelegraphRing(self, center, radius, width, r, g, b, a) end

-- ---------------------------------------------------------------------------
-- 生成（更新中に呼んでよい。更新走査後にシーンへ採用される）
-- ---------------------------------------------------------------------------

--- 敵弾を 1 発。direction は XZ の向き（正規化不要）、位置はワールド座標
---@param position Vec3
---@param direction Vec3
---@param speed number
---@param radius number
---@param r number
---@param g number
---@param b number
function AtomF.spawnProjectile(position, direction, speed, radius, r, g, b) end

---@class AtomFLaunchSpec
---@field vx number
---@field vz number
---@field flightSeconds number
---@field stopSeconds number
---@field scriptPath string
--- 種類名で雑魚を 1 体生成する。launch を渡すと弾として撃ち出される雑魚になる。種類が無ければ false
---@param variantName string
---@param position Vec3
---@param launch? AtomFLaunchSpec
---@return boolean
function AtomF.spawnEnemy(variantName, position, launch) end

-- ---------------------------------------------------------------------------
-- 演出
-- ---------------------------------------------------------------------------

--- 1 回再生のパーティクル（例 "atomf_shot_muzzle.json"）
---@param fileName string
---@param position Vec3
function AtomF.playEffect(fileName, position) end
---@param name "enemyShot"|"bossBulletWarn"|"bossMeleeWarn"|"bossShot"|"bossHit"|"bossHpBarGlow"|"bossDeathBoom"
function AtomF.playSe(name) end
