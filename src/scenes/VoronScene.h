#pragma once
#include "AbstractScene.h"
#include "StandbyScene.h"

class VoronScene : public AbstractScene {
private:
  ResourceImage *ri_voron;

public:
  explicit VoronScene(SceneDeps deps) : AbstractScene(deps) { ri_voron = KnownResourceImages::get_Voron(); }
  ~VoronScene() override { delete ri_voron; }

  SwitchSceneRequest *NextScene() override {
    if (deps.klipperStreaming->isHeatingBed())
      return new SwitchSceneRequest(deps, SceneId::BedHeating);
    else if (deps.klipperStreaming->isHeatingExtruder())
      return new SwitchSceneRequest(deps, SceneId::ExtruderHeating);
    else if (deps.klipperStreaming->isPrinting())
      return new SwitchSceneRequest(deps, SceneId::BeforePrint);
    else if (!deps.klipperConfig->getSkipStandbyAlternate() && ri_voron->isPlayedToEnd())
      return new SwitchSceneRequest(deps, SceneId::Standby);
    else
      return nullptr;
  };

  void Tick() override { ri_voron->tick(deps.displayHAL); }
};
