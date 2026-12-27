#pragma once
#include "cocos2d.h"
class AppDelegate final : private cocos2d::Application {
public:
    ~AppDelegate() override;
    void initGLContextAttrs() override;
    bool applicationDidFinishLaunching() override;
    void applicationDidEnterBackground() override;
    void applicationWillEnterForeground() override;
};
