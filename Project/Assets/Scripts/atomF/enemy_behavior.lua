-- atomF 雑魚の挙動（歩行・突進・射撃）。CmpScriptUpd に指定して使う。
-- C++ の CmpAtomFEnemyWalkToPlayer / CmpAtomFEnemyPeriodicCharge / CmpAtomFEnemyShooter と同じ挙動を
-- Lua で行う（parameters.json の enemy.behavior.mode が "lua" のとき、これらの C++ は付かない）。
-- 吹き飛び・焦り・出現演出・連鎖爆発は C++ のままで、状態は AtomF.getEnemyStatus で読み取る。
-- 数値はすべて parameters.json（AtomF.getEnemyVariant / getEnemyParams）から取る。型定義は _api/atomF.d.lua
local Launched = require("atomF.enemy_launched")

local M = {}

local TWO_PI = 6.28318530718
-- 発射直前の照準固定（この秒数だけ狙いを更新しない）
local AIM_LOCK_SECONDS = 0.2
local MUZZLE_OFFSET = 0.35
local AIM_LINE_LENGTH = 7.0

-- ここから下の状態はエンティティごと（このチャンクはエンティティごとに実行される）
local variant = nil
local base = nil
local launchState = {}
local weaveTime = 0.0
local orbitElapsed = 0.0
local charge = { phase = "waiting", wait = 0.0, elapsed = 0.0, anchor = nil }
local shot = { phase = "waiting", timer = 0.0, dirx = 0.0, dirz = 1.0 }

local function clamp(v, lo, hi)
  if v < lo then return lo end
  if v > hi then return hi end
  return v
end

--- 自機への XZ 方向。戻り値: 単位ベクトル x, z と距離。自機が居ない・重なっているときは nil
local function directionToPlayer(self)
  local player = AtomF.getPlayer()
  if player == nil then
    return nil
  end
  local p = player:getWorldPosition()
  local s = self:getWorldPosition()
  local dx, dz = p.x - s.x, p.z - s.z
  local dist = math.sqrt(dx * dx + dz * dz)
  if dist <= 1e-3 then
    return nil
  end
  return dx / dist, dz / dist, dist
end

-- ---------------------------------------------------------------------------
-- 射撃
-- ---------------------------------------------------------------------------

local function resetShooter(self)
  shot.phase = "waiting"
  shot.timer = 0.0
  AtomF.clearTelegraph(self)
  AtomF.setDrawOffset(self, Vec3(0, 0, 0))
end

local function fire(self)
  local origin = self:getWorldPosition()
  local dir = Vec3(shot.dirx, 0, shot.dirz)
  local muzzle = Vec3(origin.x + shot.dirx * MUZZLE_OFFSET, origin.y,
                      origin.z + shot.dirz * MUZZLE_OFFSET)
  local speed = variant.shotSpeedMetersPerSecond

  -- 弾を別種の雑魚そのものに置き換える設定があれば、その雑魚を撃ち出す
  local replacement = base.shotReplacement
  if replacement.variantName ~= "" and AtomF.spawnEnemy(replacement.variantName, muzzle, {
        vx = shot.dirx * speed,
        vz = shot.dirz * speed,
        flightSeconds = replacement.flightSeconds,
        stopSeconds = replacement.stopSeconds,
        scriptPath = replacement.scriptPath,
      }) then
    -- 生成できた
  else
    AtomF.spawnProjectile(muzzle, dir, speed, variant.shotRadiusMeters,
                          variant.colorR, variant.colorG, variant.colorB)
  end
  AtomF.playEffect("atomf_shot_muzzle.json", muzzle)
  AtomF.playSe("enemyShot")
end

local function updateShooter(dt, self, status)
  if variant.shotIntervalSeconds <= 0.0 then
    return
  end

  -- 出現中・爆散中・吹き飛び中・焦り中は撃たない（予備動作も中断する）
  if status.spawning or status.dying or status.knockback or status.panicking then
    if shot.phase ~= "waiting" then
      resetShooter(self)
    end
    return
  end

  local player = AtomF.getPlayer()
  if player == nil then
    return
  end

  shot.timer = shot.timer + dt

  if shot.phase == "waiting" then
    if shot.timer >= variant.shotIntervalSeconds then
      shot.phase = "telegraph"
      shot.timer = 0.0
      AtomF.playSe("bossBulletWarn")
    end
    return
  end

  -- 予備動作: 震え＋照準線。発射の直前に狙いを固定する。
  local telegraphSeconds = variant.shotTelegraphSeconds
  local origin = self:getWorldPosition()
  if shot.timer < telegraphSeconds - AIM_LOCK_SECONDS then
    local dx, dz = directionToPlayer(self)
    if dx ~= nil then
      shot.dirx, shot.dirz = dx, dz
    end
  end

  local progress = math.min(1.0, shot.timer / telegraphSeconds)
  local amp = 0.03 + 0.07 * progress
  AtomF.setDrawOffset(self, Vec3(math.sin(shot.timer * 90.0) * amp, 0,
                                 math.cos(shot.timer * 77.0) * amp * 0.7))

  AtomF.clearTelegraph(self)
  local locked = shot.timer >= telegraphSeconds - AIM_LOCK_SECONDS
  local r, g, b = variant.colorR, variant.colorG, variant.colorB
  local a, width
  if locked then
    a, width = 0.8, variant.shotRadiusMeters * 2.0
  else
    r, g, b = r * 0.7, g * 0.7, b * 0.7
    a, width = 0.3 + 0.3 * progress, variant.shotRadiusMeters * 1.2
  end
  AtomF.addTelegraphLine(self, origin,
                         Vec3(origin.x + shot.dirx * AIM_LINE_LENGTH, origin.y,
                              origin.z + shot.dirz * AIM_LINE_LENGTH),
                         width, r, g, b, a)

  if shot.timer >= telegraphSeconds then
    fire(self)
    resetShooter(self)
  end
end

-- ---------------------------------------------------------------------------
-- 突進（一定間隔で震えてから自機へ突進）
-- ---------------------------------------------------------------------------

local function updateCharge(dt, self, status)
  -- 射手の予備動作中は待機のまま
  if shot.phase == "telegraph" and charge.phase == "waiting" then
    return
  end
  if status.dying then
    return
  end
  if status.knockback then
    if charge.phase ~= "waiting" then
      charge.phase = "waiting"
      charge.wait = 0.0
    end
    return
  end
  if status.panicking or status.spawning then
    return
  end

  local timing = base.periodicCharge

  if charge.phase == "waiting" then
    if not variant.chargeEnabled then
      return
    end
    local interval = variant.chargeIntervalSeconds
    if interval <= 0.0 then
      interval = base.chargeIntervalSeconds
    end
    charge.wait = charge.wait + dt
    if charge.wait >= interval then
      charge.wait = 0.0
      charge.phase = "shaking"
      charge.elapsed = 0.0
      charge.anchor = self:getPosition()
    end
    return
  end

  charge.elapsed = charge.elapsed + dt

  if charge.phase == "shaking" then
    local w = timing.shakeAngularSpeed
    local amp = timing.shakeAmplitudeMeters
    local a = charge.anchor
    self:setPosition(Vec3(a.x + math.sin(charge.elapsed * w) * amp, a.y,
                          a.z + math.cos(charge.elapsed * w * 1.3) * amp * 0.7))
    if charge.elapsed >= timing.shakeDurationSeconds then
      charge.phase = "charging"
      charge.elapsed = 0.0
      charge.anchor = self:getPosition()
    end
    return
  end

  -- charging
  local dx, dz = directionToPlayer(self)
  if dx ~= nil then
    local speed = base.knockbackSpeedMetersPerSecond
    self:translate(Vec3(dx * speed * dt, 0, dz * speed * dt))
  end
  if charge.elapsed >= timing.chargeDurationSeconds then
    charge.phase = "waiting"
    charge.elapsed = 0.0
  end
end

-- ---------------------------------------------------------------------------
-- 歩行（自機へ向かう。後退・間合い保持・周回・蛇行は種類パラメータ）
-- ---------------------------------------------------------------------------

local function updateWalk(dt, self, status)
  if status.dying or status.knockback or status.panicking or status.spawning then
    return
  end
  if charge.phase == "shaking" or charge.phase == "charging" then
    return
  end
  if shot.phase == "telegraph" then
    return
  end

  local tx, tz, dist = directionToPlayer(self)
  if tx == nil then
    return
  end

  local speed = base.moveSpeedMetersPerSecond * variant.moveSpeedMultiplier
  local mx, mz = tx * speed, tz * speed

  if variant.retreatDistanceMeters > 0.0 and dist < variant.retreatDistanceMeters then
    -- 撃ち下がり: 近づかれたら自機から離れる向きへ後ずさる（横の蛇行は下で加算）
    mx, mz = -tx * speed, -tz * speed
  elseif variant.keepDistanceMeters > 0.0 and dist <= variant.keepDistanceMeters then
    -- 射手: 射程に入ったら立ち止まって狙う
    return
  end

  -- 進行方向に垂直な向き
  local sx, sz = -tz, tx

  if variant.orbitRadiusMeters > 0.0 then
    -- 周回: 目標半径（時間で縮む）へ寄せつつ、自機の周りを回る
    orbitElapsed = orbitElapsed + dt
    local targetRadius = math.max(variant.orbitMinRadiusMeters,
        variant.orbitRadiusMeters - variant.orbitShrinkPerSecond * orbitElapsed)
    local radialSpeed = clamp((dist - targetRadius) * 2.0, -speed, speed)
    local tangentSpeed = math.sqrt(math.max(0.0, speed * speed - radialSpeed * radialSpeed))
    mx = tx * radialSpeed + sx * tangentSpeed
    mz = tz * radialSpeed + sz * tangentSpeed
  end

  if variant.weaveAmplitudeMeters > 0.0 and variant.weaveHz > 0.0 then
    -- 蛇行: 進行方向に垂直な横速度を正弦波で足す（振幅 = 横方向の最大変位）
    weaveTime = weaveTime + dt
    local omega = TWO_PI * variant.weaveHz
    local lateral = variant.weaveAmplitudeMeters * omega * math.cos(weaveTime * omega)
    mx = mx + sx * lateral
    mz = mz + sz * lateral
  end

  self:translate(Vec3(mx * dt, 0, mz * dt))
end

-- ---------------------------------------------------------------------------

---@param dt number
---@param self Entity
function M.onUpdate(dt, self)
  if variant == nil then
    variant = AtomF.getEnemyVariant(self)
    base = AtomF.getEnemyParams()
    if variant == nil then
      return
    end
  end

  local status = AtomF.getEnemyStatus(self)

  -- 弾として撃ち出された直後（飛行中・停止中）は歩かない。突進・射撃のタイマーは進める。
  local launching = Launched.step(launchState, dt, self)

  updateCharge(dt, self, status)
  updateShooter(dt, self, status)
  if not launching then
    updateWalk(dt, self, status)
  end
end

return M
