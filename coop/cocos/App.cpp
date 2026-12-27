#include "LanScene.hpp"
#include "AdventureBattle.hpp"
#include "base/CCDirector.h"
#include "platform/CCApplication.h"
#include "platform/desktop/CCGLViewImpl-desktop.h"

namespace {

class App final : public cocos2d::Application {
public:
    bool applicationDidFinishLaunching() override {
        using namespace cocos2d;
        auto* director = Director::getInstance();
        auto* view = GLViewImpl::createWithRect("雾炉遗迹 · 局域网合作", Rect(0, 0, 1000, 680));
        if (!view) {
            return false;
        }
        director->setOpenGLView(view);
        view->setDesignResolutionSize(1000, 680, ResolutionPolicy::SHOW_ALL);
        director->setDisplayStats(false);
        director->setAnimationInterval(1.0 / 60.0);
        auto* scene = coop::LanScene::create(coop::createAdventureBattle);
        if (!scene) {
            return false;
        }
        director->runWithScene(scene);
        return true;
    }

    void applicationDidEnterBackground() override {}
    void applicationWillEnterForeground() override {}
};

}  // namespace

int main() {
    App app;
    return app.run();
}
