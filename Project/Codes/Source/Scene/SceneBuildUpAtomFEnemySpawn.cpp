#include "Scene/SceneBuildUpAtomFEnemySpawn.h"

#include "System/AtomF/AtomFMeshModelAttach.h"
#include "System/AtomF/AtomFParametersRuntime.h"
#include "System/AtomF/AtomFScenePath.h"
#include "System/AtomF/CmpAtomFStageDirector.h"
#include "System/Entity/Entity.h"

namespace Atrum {

namespace {

/// 出現した瞬間の読み込みで止まらないよう、敵とボスのモデルをシーン入場時に読む。
void PreloadEnemyModels() {
  const AtomF::ParametersRuntime &parameters =
      AtomF::ParametersRuntime::Instance();
  AtomF::LoadMeshModel(parameters.Enemy().modelName);
  for (const AtomF::EnemyVariantParameters &variant :
       parameters.Enemy().variants) {
    AtomF::LoadMeshModel(variant.modelName);
  }
  AtomF::LoadMeshModel(parameters.Boss().modelName);
}

} // namespace

void AppendAtomFEnemyIfScene(
    const std::string &sceneJsonPath,
    std::vector<std::unique_ptr<Entity>> &entities) {
  if (!AtomF::PathEndsWithAtomFJson(sceneJsonPath)) {
    return;
  }

  PreloadEnemyModels();

  // 敵・ボスの出現は進行役（parameters.json の stage.waves / boss）が行う。
  std::unique_ptr<Entity> director =
      std::make_unique<Entity>("AtomFStageDirector");
  director->AddUpdCmp<CmpAtomFStageDirector>();
  director->ResolveDependencies();
  director->Initialize();
  entities.push_back(std::move(director));
}

} // namespace Atrum
