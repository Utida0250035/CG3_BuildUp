# Scripts（Lua）

ゲームロジック用の LuaJIT スクリプトを置くフォルダです。編集は VS Code などの外部テキストエディタで行います。
型定義（`_api/*.d.lua`）を Lua Language Server に読ませると補完が効きます。

## 実行のしかた

- エンティティに `CmpScriptUpd` を付け、`scriptPath` に `Assets/Scripts/` 基準のパス（例 `atomF/game_flow.lua`）を指定します。
- スクリプトは **テーブルを返すモジュール** にします。次のフックを実行します。
  - `onResolve(self)` … 依存解決時に 1 回
  - `onUpdate(dt, self)` … 毎フレーム（`self` は `Entity`）
- モジュールは **エンティティごとに別々に実行** されるため、ファイル先頭の `local` 変数はそのエンティティ専用の状態になります。
- 読込・実行でエラーが出たスクリプトは、そのエンティティだけ無効化されます（ログに出力）。
- 他のスクリプトは `require("atomF.scene_paths")` のように読み込めます（`Assets/Scripts/` が検索パス）。
- 実行中の再読込（ホットリロード）は未対応です。

## 使える API

| 名前 | 内容 | 型定義 |
|------|------|--------|
| `Vec3` / `Quat` / `Entity` / `Entities` | 値型・エンティティ操作（検索・生成 `Entities.spawn`・破棄・位置・タグ・体力など） | `_api/entity.d.lua` |
| `Input` / `SceneFlow` / `Ui` | 入力判定・シーン遷移・スプライト描画 | `EngineLuaBinder.cpp` |
| `AtomF` | atomF 用: パラメータ読み取り・自機取得・雑魚の状態・予告線とメッシュ震えの指示・弾と雑魚の生成・パーティクル／SE | `_api/atomF.d.lua` |

## フォルダ

- `atomF/` … ゲーム「atomF」のスクリプト（タイトル・ゲーム進行・リザルト、雑魚の挙動 `enemy_behavior.lua`、撃ち出された雑魚の進行 `enemy_launched.lua`）
- `Samples/` … 動作確認用のサンプル
- `_api/` … 型定義（実行されない）
- `Components/Draw/`・`Components/Upd/`・`Behaviors/` … エディタの「スクリプト」パネルから生成した雛形の出力先。
  **更新コンポーネント相当は `CmpScriptUpd` から実行できますが、Draw と Behaviors の雛形をエンジンが自動で読み込む仕組みはまだありません。**

## 方針

ゲームロジック（挙動・ルール・進行）は Lua に書き、C++ は基盤（バインド・データ保持・基本機能）に限ります
（`.claude/rules/game-logic-via-script.md`）。
