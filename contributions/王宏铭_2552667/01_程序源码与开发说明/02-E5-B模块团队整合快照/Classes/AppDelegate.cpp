#include "AppDelegate.hpp"
#include "EmberScene.h"
#include "audio/include/AudioEngine.h"
#include <filesystem>
using namespace cocos2d;
AppDelegate::~AppDelegate(){experimental::AudioEngine::end();}
void AppDelegate::initGLContextAttrs(){GLContextAttrs attrs={8,8,8,8,24,8,0};GLView::setGLContextAttrs(attrs);}
bool AppDelegate::applicationDidFinishLaunching(){
    auto director=Director::getInstance();
    auto view=GLViewImpl::createWithRect("Ember Path V10 HD - Cocos2d-x",Rect(0,0,1280,800),1.f,true);
    if(!view)return false;
    director->setOpenGLView(view);view->setDesignResolutionSize(1280,800,ResolutionPolicy::SHOW_ALL);
    director->setDisplayStats(false);director->setAnimationInterval(1.f/60);
    wchar_t module[32768]{};GetModuleFileNameW(nullptr,module,32768);
    auto folder=std::filesystem::path(module).parent_path();
    FileUtils::getInstance()->addSearchPath((folder/"Resources").u8string(),true);
    std::filesystem::create_directories(folder/"UserData");
    FileUtils::getInstance()->setWritablePath((folder/"UserData").u8string()+"/");
    auto scene=EmberScene::createScene();if(!scene)return false;
    director->runWithScene(scene);return true;
}
void AppDelegate::applicationDidEnterBackground(){
    // A minimized host still needs to accept the guest and exchange heartbeats.
    auto director=Director::getInstance();
    auto scene=dynamic_cast<EmberScene*>(director->getRunningScene());
    if(!scene || !scene->needsNetwork())director->stopAnimation();
    experimental::AudioEngine::pauseAll();
}
void AppDelegate::applicationWillEnterForeground(){Director::getInstance()->startAnimation();experimental::AudioEngine::resumeAll();}
