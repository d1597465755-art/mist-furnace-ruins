#include "EmberScene.h"
#include "audio/include/AudioEngine.h"
#include <cstdlib>
#include <fstream>
#include <filesystem>
using namespace cocos2d;
using namespace ember;
namespace {using Audio=experimental::AudioEngine;}
bool EmberScene::init(){
    if(!Scene::init())return false;
    const char* smoke=std::getenv("EMBER_COCOS_SMOKE_DIR");if(smoke)smokeDir_=smoke;
    std::filesystem::path folder=std::filesystem::u8path(smokeDir_.empty()?FileUtils::getInstance()->getWritablePath():smokeDir_);
    std::filesystem::create_directories(folder);
    session_.savePath=(folder/"ember-save.dat").u8string();session_.settingsPath=(folder/"settings.dat").u8string();session_.historyPath=(folder/"battle-history.dat").u8string();session_.loadLocal();
    session_.audioAvailable=Audio::lazyInit();
    if(session_.audioAvailable)for(int i=0;i<int(Cue::Count);++i)Audio::preload(std::string("assets/sfx/")+cueFile(static_cast<Cue>(i)));
    auto touch=EventListenerTouchOneByOne::create();touch->setSwallowTouches(true);
    auto position=[this](Touch* t){auto p=convertToNodeSpace(t->getLocation());return Vec2(p.x,HEIGHT-p.y);};
    touch->onTouchBegan=[this,position](Touch* t,Event*){auto p=position(t);session_.pointerDown(int(p.x),int(p.y));redraw();return true;};
    touch->onTouchMoved=[this,position](Touch* t,Event*){auto p=position(t);if(session_.pointerMove(int(p.x),int(p.y)))redraw();};
    touch->onTouchEnded=[this,position](Touch* t,Event*){auto p=position(t);session_.pointerUp(int(p.x),int(p.y));redraw();};
    touch->onTouchCancelled=[this](Touch*,Event*){session_.cancel();redraw();};
    _eventDispatcher->addEventListenerWithSceneGraphPriority(touch,this);
    auto mouse=EventListenerMouse::create();mouse->onMouseMove=[this](Event* event){auto m=static_cast<EventMouse*>(event);auto p=convertToNodeSpace(Vec2(m->getCursorX(),m->getCursorY()));if(session_.pointerMove(int(p.x),HEIGHT-int(p.y)))redraw();};
    _eventDispatcher->addEventListenerWithSceneGraphPriority(mouse,this);
    auto keyboard=EventListenerKeyboard::create();keyboard->onKeyPressed=[this](EventKeyboard::KeyCode key,Event*){if(session_.animating())return;using K=EventKeyboard::KeyCode;
        if(key==K::KEY_F5)session_.action(100);
        else if(key==K::KEY_F9){session_.cancel();session_.action(101);}
        else if(key==K::KEY_D)session_.action(102);
        else if(key==K::KEY_L)session_.action(103);
        else if(key==K::KEY_H)session_.action(104);
        else if(key==K::KEY_SPACE)session_.action(int(Command::EndTurn));
        else if(key==K::KEY_ESCAPE){session_.cancel();if(session_.overlay)session_.action(105);else{session_.game.s.selected=-1;session_.refresh();}}
        else if(key>=K::KEY_1&&key<=K::KEY_5)session_.action(int(Command::SelectCard),int(key)-int(K::KEY_1));
        redraw();
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(keyboard,this);
    redraw();scheduleUpdate();return true;
}
void EmberScene::pumpSounds(){
    audioIds_.erase(std::remove_if(audioIds_.begin(),audioIds_.end(),[](int id){return Audio::getState(id)==Audio::AudioState::ERROR;}),audioIds_.end());
    Audio::setEnabled(session_.soundEnabled);
    for(int id:audioIds_)Audio::setVolume(id,session_.soundVolume/100.f);
    for(auto cue:session_.takeSounds())if(smokeDir_.empty()&&session_.soundEnabled&&session_.audioAvailable){
        if(audioIds_.size()>=12){Audio::stop(audioIds_.front());audioIds_.erase(audioIds_.begin());}
        int id=Audio::play2d(std::string("assets/sfx/")+cueFile(cue),false,session_.soundVolume/100.f);if(id!=Audio::INVALID_AUDIO_ID)audioIds_.push_back(id);
    }
}
void EmberScene::redraw(){
    auto begin=std::chrono::steady_clock::now();session_.refresh();pumpSounds();
    auto next=painter_.paint(session_.view);if(surface_)surface_->removeFromParent();surface_=next;addChild(surface_);
    if(paintTimes_.size()<2048)paintTimes_.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count());
}
void EmberScene::update(float dt){
    try{bool changed=session_.tick(dt*1000);pumpSounds();if(changed)redraw();
        if(!smokeDir_.empty()){smokeElapsed_+=dt;if(smokeElapsed_>=.45f){smokeElapsed_=0;smokeStep();}}
    }catch(const std::exception& e){
        std::string location=smokeDir_.empty()?FileUtils::getInstance()->getWritablePath():smokeDir_;
        std::ofstream out(std::filesystem::u8path(location)/"cocos-error.txt");out<<e.what();Director::getInstance()->end();
    }
}
void EmberScene::onExit(){for(int id:audioIds_)Audio::stop(id);audioIds_.clear();Scene::onExit();}
void EmberScene::check(bool value,const char* message){++smokeChecks_;if(!value)throw std::runtime_error(message);}
void EmberScene::shot(const std::string& name){redraw();utils::captureScreen([this](bool ok,const std::string&){if(!ok){std::ofstream out(std::filesystem::u8path(smokeDir_)/"capture-error.txt");out<<"GPU screenshot capture failed";}},smokeDir_+"/"+name+".png");}
void EmberScene::smokeStep(){
    switch(smokeStep_++){
    case 0:check(session_.game.s.phase==Phase::Menu,"initial menu");shot("00-menu");break;
    case 1:check(session_.action(110)&&session_.choosingRole,"role page");shot("01-role");break;
    case 2:check(session_.action(111)&&session_.game.s.phase==Phase::Map,"start adventure");shot("02-map");break;
    case 3:check(session_.action(int(Command::Route),0),"battle entry");session_.tick(600);shot("03-battle");break;
    case 4:{int card=-1;for(int i=0;i<int(session_.game.s.hand.size());++i)if(database()[session_.game.s.hand[i].id].targeted){card=i;break;}check(card>=0,"attack card fixture");auto p=View::basePose(card,int(session_.game.s.hand.size()));session_.pointerDown(int(p.x),int(p.y));session_.pointerMove(830,470);check(session_.dragged==card,"drag follows pointer");shot("04-drag");break;}
    case 5:{int hp=session_.game.s.enemies[0].hp;check(session_.pointerUp(830,470)&&session_.game.s.enemies[0].hp<hp,"drag resolves against foe");auto before=session_.game.encode();auto notice=session_.game.s.notice;session_.action(100);session_.game.s.hp=1;check(session_.action(101),"save load command");session_.game.s.notice=notice;check(session_.game.encode()==before,"save restore");shot("05-played");break;}
    case 6:check(session_.action(int(Command::EndTurn)),"end turn");session_.tick(370);check(session_.game.s.turn==2,"enemy phase committed");shot("06-enemy");break;
    case 7:session_.tick(1500);session_.action(123);check(session_.view.buttons.size()==5,"settings four controls");check(session_.action(124)&&!session_.soundEnabled,"mute switch");check(session_.action(125)&&session_.soundVolume==90,"volume switch");shot("07-settings");break;
    case 8:session_.action(105);session_.action(102);shot("08-deck");break;
    case 9:session_.action(105);session_.action(104);shot("09-rules");break;
    case 10:session_.action(105);session_.game.start(1);session_.game.s.stage=2;session_.game.s.path={0,4};shot("10-route-progress");break;
    case 11:{auto n=RouteMap::nodes()[4];check(session_.click(n.x,n.y)&&session_.game.s.phase==Phase::Event,"route branch enters event");check(session_.action(int(Command::EventChoice),1)&&session_.game.s.stage==3,"event advances");shot("11-event-complete");break;}
    case 12:session_.game.start(1);session_.game.s.deck.assign(8,{17,0});session_.game.battle(0);session_.cancel();for(int i=0;i<3;++i)check(session_.action(int(Command::SelectCard),0),"draw card effect");check(session_.game.s.hand.size()==8,"expanded hand");shot("12-eight-cards");break;
    case 13:{session_.game.start(0);session_.game.s.deck.assign(8,{5,0});session_.game.battle(0);session_.cancel();int guard=0;while(session_.game.s.phase==Phase::Battle&&++guard<30){if(session_.game.s.energy>=2){check(session_.action(int(Command::SelectCard),0)&&session_.action(int(Command::Target),session_.game.s.enemies[0].hp>0?0:1),"scripted card play");}else{session_.action(int(Command::EndTurn));session_.tick(2000);}}check(session_.game.s.phase==Phase::Reward&&session_.history.size()==1,"win to reward and history");shot("13-reward");break;}
    case 14:session_.action(int(Command::Reward),0);session_.action(120);shot("14-history");break;
    default:{std::sort(paintTimes_.begin(),paintTimes_.end());std::ofstream out(std::filesystem::u8path(smokeDir_)/"cocos-verification.json");out<<"{\"engine\":\"Cocos2d-x 3.17.2\",\"checks\":"<<smokeChecks_<<",\"render_refreshes\":"<<paintTimes_.size()<<",\"refresh_median_ms\":"<<paintTimes_[paintTimes_.size()/2]<<",\"refresh_p95_ms\":"<<paintTimes_[paintTimes_.size()*95/100]<<",\"card_cache_faces\":"<<painter_.cardCacheSize()<<",\"audio_device_initialized\":"<<(session_.audioAvailable?"true":"false")<<",\"test_audio_suppressed\":true,\"menu_map_battle_drag_save_settings_reward_history\":true}";out.close();Director::getInstance()->end();break;}
    }
}
