#include "AppDelegate.hpp"
#include <windows.h>
int __stdcall wWinMain(HINSTANCE,HINSTANCE,LPWSTR,int){
    SetProcessDPIAware();
    AppDelegate app;return cocos2d::Application::getInstance()->run();
}
