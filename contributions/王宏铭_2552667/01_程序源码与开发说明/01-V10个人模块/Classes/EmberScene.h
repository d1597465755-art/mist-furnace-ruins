#pragma once
#include "CocosPainter.hpp"
#include <chrono>
class EmberScene final : public cocos2d::Scene {
    ember::Session session_;
    CocosPainter painter_;
    cocos2d::Node* surface_=nullptr;
    std::vector<int> audioIds_;
    std::string smokeDir_;
    int smokeStep_=0,smokeChecks_=0;
    float smokeElapsed_=0;
    std::vector<double> paintTimes_;
    void pumpSounds();
    void redraw();
    void smokeStep();
    void check(bool value,const char* message);
    void shot(const std::string& name);
public:
    CREATE_FUNC(EmberScene);
    static cocos2d::Scene* createScene(){return EmberScene::create();}
    bool init() override;
    void update(float dt) override;
    void onExit() override;
};
