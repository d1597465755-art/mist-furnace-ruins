#pragma once
#include "CocosPainter.hpp"
#include <chrono>
namespace epilogue { class Film; }
class EmberScene final : public cocos2d::Scene {
    ember::Session session_;
    CocosPainter painter_;
    cocos2d::Node* surface_=nullptr;
    cocos2d::Node* effects_=nullptr;
    epilogue::Film *film_=nullptr;
    float filmTime_=0,filmRate_=1;
    int scoreId_=-1;
    void startFinale();
    void endFinale();
    void captureFinale();
    float finishHold_=0, fallenTime_=0;
    int fallenSlot_=-1;
    std::vector<int> audioIds_;
    std::string smokeDir_;
    bool capturing_=false;
    int previewFrame_=0;
    void previewStep();
    int smokeStep_=0,smokeChecks_=0;
    float smokeElapsed_=0;
    std::vector<double> paintTimes_;
    void pumpSounds();
    void redraw();
    void paintSurface();
    void composeFinisher(int target);
    void openLan();
    void smokeStep();
    void check(bool value,const char* message);
    void shot(const std::string& name);
public:
    CREATE_FUNC(EmberScene);
    static cocos2d::Scene* createScene(){return EmberScene::create();}
    bool needsNetwork() const {return session_.view.room.online();}
    bool init() override;
    void update(float dt) override;
    void onExit() override;
};
