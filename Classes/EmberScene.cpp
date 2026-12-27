#include "EmberScene.h"
#include "../tests/AdvancedPlay.hpp"
#include "AdventureBattle.hpp"
#include "RoleEffects.hpp"
#include "Finale.hpp"
#include "../tests/FinalePlay.hpp"
#include "LanScene.hpp"
#include "audio/include/AudioEngine.h"
#include <cstdlib>
#include <fstream>
#include <filesystem>
using namespace cocos2d;
using namespace ember;
#ifdef EMBER_COCOS_TEST
#include "../tests/CocosSmoke.hpp"
#endif
namespace {
using Audio=experimental::AudioEngine;
std::unique_ptr<coop::Battle> createLanArena(const coop::BattleSetup& setup){
    using E=adventure::Enemy;
    std::vector<adventure::EnemyConfig> enemies;
    switch(setup.enemy){
        case coop::EnemyKind::RidgeHound: enemies={{E::RidgeHound,18,4},{E::RidgeHound,18,4}};break;
        case coop::EnemyKind::MossWarden: enemies={{E::MossWarden,28,6},{E::RidgeHound,15,3}};break;
        case coop::EnemyKind::FurnaceHeart: enemies={{E::FurnaceHeart},{E::RidgeHound,12,3}};break;
    }
    const auto deck=[](coop::Hero hero){auto pool=adventure::rewardPool(
        hero==coop::Hero::Alchemist?adventure::Hero::Alchemist:adventure::Hero::Sentinel);
        pool.resize(10); // The standalone arena uses its original, fixed deck.
        return pool;};
    return coop::createAdventureEncounterBattle(setup,enemies,{deck(setup.heroes[0]),deck(setup.heroes[1])});
}
}
bool EmberScene::init(){
    if(!Scene::init())return false;
    const char* smoke=std::getenv("EMBER_COCOS_SMOKE_DIR");if(smoke)smokeDir_=smoke;
    std::filesystem::path folder=std::filesystem::u8path(smokeDir_.empty()?FileUtils::getInstance()->getWritablePath():smokeDir_);
    std::filesystem::create_directories(folder);
    session_.savePath=(folder/"ember-save.dat").u8string();session_.settingsPath=(folder/"settings.dat").u8string();session_.historyPath=(folder/"battle-history.dat").u8string();session_.recordPath=(folder/"adventure-records.dat").u8string();session_.loadLocal();
    session_.audioAvailable=Audio::lazyInit();
    if(session_.audioAvailable)for(int i=0;i<int(Cue::Count);++i)Audio::preload(std::string("assets/sfx/")+cueFile(static_cast<Cue>(i)));
    effects_=Node::create();addChild(effects_,5);
    auto touch=EventListenerTouchOneByOne::create();touch->setSwallowTouches(true);
    auto position=[this](Touch* t){auto p=convertToNodeSpace(t->getLocation());return Vec2(p.x,HEIGHT-p.y);};
    touch->onTouchBegan=[this,position](Touch* t,Event*){if(film_){
        auto at=position(t);
        if(at.x>1070 && at.y>735)endFinale();
        return false;
    }if(finishHold_>0)return false;auto p=position(t);session_.pointerDown(int(p.x),int(p.y));redraw();return true;};
    touch->onTouchMoved=[this,position](Touch* t,Event*){if(film_ || finishHold_>0)return;auto p=position(t);if(session_.pointerMove(int(p.x),int(p.y)))redraw();};
    touch->onTouchEnded=[this,position](Touch* t,Event*){if(film_ || finishHold_>0)return;auto p=position(t);session_.pointerUp(int(p.x),int(p.y));redraw();if(session_.takeLanRequest())openLan();};
    touch->onTouchCancelled=[this](Touch*,Event*){if(film_)return;session_.cancel();redraw();};
    _eventDispatcher->addEventListenerWithSceneGraphPriority(touch,this);
    auto mouse=EventListenerMouse::create();mouse->onMouseMove=[this](Event* event){if(film_ || finishHold_>0)return;auto m=static_cast<EventMouse*>(event);auto p=convertToNodeSpace(Vec2(m->getCursorX(),m->getCursorY()));if(session_.pointerMove(int(p.x),HEIGHT-int(p.y)))redraw();};
    _eventDispatcher->addEventListenerWithSceneGraphPriority(mouse,this);
    auto keyboard=EventListenerKeyboard::create();keyboard->onKeyPressed=[this](EventKeyboard::KeyCode key,Event*){using K=EventKeyboard::KeyCode;
        if(film_){
            if(key==K::KEY_ESCAPE || key==K::KEY_SPACE || key==K::KEY_ENTER)endFinale();
            return;
        }
        if(finishHold_>0||session_.animating())return;
        if(session_.view.room.screen==lan::Screen::Setup){
            if(key>=K::KEY_0 && key<=K::KEY_9)session_.inputAddress('0'+int(key)-int(K::KEY_0));
            else if(key==K::KEY_PERIOD||key==K::KEY_KP_DELETE)session_.inputAddress('.');
            else if(key==K::KEY_BACKSPACE||key==K::KEY_DELETE)session_.inputAddress(8);
            else if(key==K::KEY_ESCAPE)session_.inputAddress(27);
            else if(key==K::KEY_RETURN||key==K::KEY_ENTER||key==K::KEY_KP_ENTER)session_.inputAddress(13);
            redraw();return;
        }
        if(key==K::KEY_F5)session_.action(100);
        else if(key==K::KEY_F9){session_.cancel();session_.action(101);}
        else if(key==K::KEY_D)session_.action(102);
        else if(key==K::KEY_L)session_.action(103);
        else if(key==K::KEY_H)session_.action(104);
        else if(key==K::KEY_SPACE)session_.action(int(Command::EndTurn));
        else if(key==K::KEY_ESCAPE){session_.cancel();if(session_.overlay)session_.action(105);else{if(selectedChoice(session_.game.s)>=0)session_.game.s.notice="已取消选牌。";session_.game.s.selected=-1;session_.refresh();}}
        else if(key>=K::KEY_1&&key<=K::KEY_5)session_.action(int(Command::SelectCard),int(key)-int(K::KEY_1));
        redraw();
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(keyboard,this);
    // Opt-in playback check. The screenshot runner intentionally suppresses audio.
    if (std::getenv("EMBER_AUDIO_PROBE") && smokeDir_.empty()) {
        const auto report = folder / "audio-probe.txt";
        std::ofstream(report) << "device=" << session_.audioAvailable << '\n';
        auto verify = [report](std::string path) {
            Audio::preload(path, [report,path](bool ok) {
                std::ofstream(report, std::ios::app) << (ok ? "ok " : "failed ") << path << '\n';
            });
        };
        for (int i=0; i<int(Cue::Count); ++i)
            verify(std::string("assets/sfx/") + cueFile(static_cast<Cue>(i)));
        verify("assets/music/finale.wav");
        verify("assets/music/finale-fast.wav");
        scheduleOnce([this](float) { session_.action(123); redraw(); }, 2.f, "probe-open");
        scheduleOnce([this](float) { session_.action(105); redraw(); }, 3.f, "probe-close");
        scheduleOnce([this,report](float) {
            int id = Audio::play2d("assets/sfx/greatsword.wav", false, session_.soundVolume / 100.f);
            if (id != Audio::INVALID_AUDIO_ID)
                Audio::setFinishCallback(id, [report](int, const std::string&) {
                    std::ofstream(report, std::ios::app) << "playback finished\n";
                });
        }, 4.f, "probe-sword");
        scheduleOnce([](float) { Director::getInstance()->end(); }, 6.f, "probe-end");
    }
    redraw();scheduleUpdate();return true;
}
void EmberScene::openLan(){
    auto* director=Director::getInstance();
    if(auto* scene=coop::LanScene::create(createLanArena,[director]{director->popScene();})){
        director->pushScene(scene);
    }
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
void EmberScene::composeFinisher(int target){
    Game finalFrame=session_.game;
    finalFrame.s.phase=Phase::Battle;
    finalFrame.s.stage=std::max(0,finalFrame.s.stage-1);
    finalFrame.s.notice.clear();
    session_.view.hideHand=true;session_.view.locked=true;
    session_.view.compose(finalFrame,0,target);
}
void EmberScene::paintSurface(){
    auto next=painter_.paint(session_.view);if(surface_)surface_->removeFromParent();surface_=next;addChild(surface_);
}
void EmberScene::redraw(){
    auto begin=std::chrono::steady_clock::now();session_.refresh();pumpSounds();
    if(film_ || finishHold_>0)return;
    const auto hits=session_.takeImpacts();
    const auto& state=session_.game.s;
    const float speed=session_.quickAnimations?.65f:1.f;
    const bool finisher=!session_.animating() && !hits.empty() && hits.back().defeated &&
        (state.phase==Phase::Reward || state.phase==Phase::Victory);
    // Hold the last hit first. Poison victories arrive after the enemy timeline.
    if(!finisher && session_.takeFinale()){startFinale();return;}
    auto& airborne=session_.view.inFlight;
    if(session_.overlay || session_.animating() || (state.phase!=Phase::Battle && !finisher)){
        if(!airborne.empty()){airborne.clear();session_.refresh();}
    }else{
        bool changed=false;
        for(const auto& hit:hits){
            if(hit.targetedMotion()){airborne.push_back(hit);changed=true;}
            else if(hit.target>=0 && !airborne.empty()){
                // A regular hit on this enemy can replace an earlier readout.
                airborne.erase(std::remove_if(airborne.begin(),airborne.end(),
                    [&](const Impact& flying){return flying.target==hit.target;}),airborne.end());
                changed=true;
            }
        }
        if(changed && !finisher)session_.refresh();
    }
    if(finisher){
        composeFinisher(hits.back().target);
        finishHold_=(hits.back().targetedMotion()?rolefx::contact(hits.back().motion)+.54f:.49f)*speed;
    }
    if(finisher || state.phase!=Phase::Battle || session_.animating() || session_.overlay){
        fallenTime_=0;fallenSlot_=finisher?hits.back().target:-1;
    }else{
        for(const auto &hit:hits)if(hit.targetedMotion() && hit.defeated){
            fallenSlot_=hit.target;fallenTime_=(rolefx::contact(hit.motion)+.16f)*speed;
        }
        if(fallenTime_>0)session_.view.compose(session_.game,0,fallenSlot_);
    }
    bool battlefield=state.phase==Phase::Battle || (session_.animating() && session_.view.hideHand) || finisher;
    if(session_.overlay || !battlefield)effects_->removeAllChildren();
    paintSurface();
    if(battlefield && !session_.overlay)for(const auto& hit:hits){
        if(hit.motion!=CardMotion::None){
            const auto& room=session_.view.room.state;
            const bool own=!session_.online() || room.seat==hit.caster;
            const int role=own?state.role:room.mate.role;
            auto origin=session_.online()?View::partyBox(hit.caster,role):View::heroBox(role);
            Vec2 src(origin.x+origin.w*.5f,HEIGHT-origin.y-origin.h*.52f),dest=src;
            const int target=hit.target;
            if(hit.targetedMotion()){
                if(target<0 || target>=int(state.enemies.size()))continue;
                auto box=View::foeBox(target,int(state.enemies.size()),state.enemies[target].kind);
                dest=Vec2(box.x+box.w*.5f,HEIGHT-box.y-box.h*.46f);
                combatfx::recoil(painter_.actor(own?-1:-3),role?9.f:17.f,speed);
            }
            // Hover or network updates can rebuild the painter before contact.
            const float recoil=hit.signature()?23.f:hit.kind==ImpactKind::Venom?5.f:15.f;
            rolefx::play(effects_,src,dest,hit,speed,[this,target,speed,recoil,motion=hit.motion]{
                auto& pending=session_.view.inFlight;
                auto it=std::find_if(pending.begin(),pending.end(),
                                     [target,motion](const Impact& h){return h.target==target && h.motion==motion;});
                if(it!=pending.end()){
                    pending.erase(it);
                    if(finishHold_>0){composeFinisher(fallenSlot_);paintSurface();}
                    else redraw();
                }
                combatfx::recoil(painter_.actor(target),recoil,speed);
            });
            continue;
        }
        const bool hero=hit.target<0;
        if(!hero && hit.target>=int(state.enemies.size()))continue;
        auto box=hero?(session_.online()?View::partyBox(session_.view.room.state.seat,state.role):View::heroBox(state.role)):View::foeBox(hit.target,int(state.enemies.size()),state.enemies[hit.target].kind);
        combatfx::show(effects_,{box.x+box.w*.5f,HEIGHT-box.y-box.h*.46f},hit,speed);
        if(hit.kind!=ImpactKind::Venom){
            const float direction=hero?-1.f:1.f;
            combatfx::recoil(painter_.actor(hit.target),direction*(hit.forceful()?19.f:9.f),speed);
            if(!hero && !session_.animating() && (!session_.online() || session_.view.room.canPlay()))combatfx::recoil(painter_.actor(-1),hit.forceful()?20.f:11.f,speed);
        }
    }
    if(paintTimes_.size()<2048)paintTimes_.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count());
}
void EmberScene::startFinale(){
    effects_->removeAllChildren();session_.view.inFlight.clear();
    if(surface_)surface_->setVisible(false);
    const auto& room=session_.view.room.state;
    int first=session_.game.s.role,second=-1;
    if(session_.online()){
        second=room.mate.role;
        if(room.seat==1)std::swap(first,second);
    }
    filmTime_=0;filmRate_=session_.quickAnimations?1.6f:1.f;
    film_=epilogue::Film::make(first,second);addChild(film_,15);
    if(smokeDir_.empty() && session_.soundEnabled && session_.audioAvailable){
        scoreId_=Audio::play2d(session_.quickAnimations?"assets/music/finale-fast.wav":"assets/music/finale.wav",
                              false,session_.soundVolume/100.f);
    }
}
void EmberScene::endFinale(){
    if(!film_)return;
    if(scoreId_!=Audio::INVALID_AUDIO_ID)Audio::stop(scoreId_);
    scoreId_=Audio::INVALID_AUDIO_ID;
    film_->removeFromParent();film_=nullptr;
    session_.cancel();redraw();
}
void EmberScene::captureFinale(){
    if(capturing_)return;
    if(!film_){
        finishcheck::victory(session_,false,false);
        session_.takeImpacts();redraw();
        check(film_!=nullptr,"cinematic not triggered");
    }
    if(previewFrame_>=220){Director::getInstance()->end();return;}
    film_->frame(previewFrame_/25.f);capturing_=true;
    utils::captureScreen([this](bool ok,const std::string&){
        if(!ok)Director::getInstance()->end();
        ++previewFrame_;capturing_=false;
    },smokeDir_+"/take-"+std::to_string(previewFrame_)+".png");
}
void EmberScene::update(float dt){
    try{
        if(!smokeDir_.empty() && std::getenv("EMBER_FINALE_CAPTURE")){captureFinale();return;}
        if(film_){
            if(!smokeDir_.empty() && smokeStep_==75 && filmTime_>.6f){
                auto result=session_.game.encode();
                endFinale();redraw();
                check(!film_ && result==session_.game.encode(),"skip replay or state change");
                ++smokeStep_;return;
            }
            // Heartbeats and peer readiness must keep flowing during playback.
            if(session_.online())session_.tick(dt*1000,true);
            filmTime_+=dt*filmRate_;
            if(session_.game.s.phase!=Phase::Victory || filmTime_>=epilogue::Film::duration)endFinale();
            else film_->frame(filmTime_);
            return;
        }
        if(finishHold_>0){finishHold_-=dt;if(finishHold_>0)return;redraw();if(film_)return;}
        if(fallenTime_>0 && (fallenTime_-=dt)<=0){fallenSlot_=-1;redraw();}
        bool changed=session_.tick(dt*1000);pumpSounds();if(changed)redraw();
#ifdef EMBER_COCOS_TEST
        static CocosSmoke expedition;
        if(!expedition.seat.empty()){
            if(expedition.step(session_))redraw();
            return;
        }
#endif
        if(!smokeDir_.empty() && std::getenv("EMBER_FX_PREVIEW")){
            previewStep();return;
        }
        if(!smokeDir_.empty()){smokeElapsed_+=dt;if(smokeElapsed_>=.45f){smokeElapsed_=0;smokeStep();}}
    }catch(const std::exception& e){
        std::string location=smokeDir_.empty()?FileUtils::getInstance()->getWritablePath():smokeDir_;
        std::ofstream out(std::filesystem::u8path(location)/"cocos-error.txt");out<<e.what();Director::getInstance()->end();
    }
}
void EmberScene::onExit(){if(scoreId_!=Audio::INVALID_AUDIO_ID)Audio::stop(scoreId_);for(int id:audioIds_)Audio::stop(id);audioIds_.clear();Scene::onExit();}
void EmberScene::check(bool value,const char* message){++smokeChecks_;if(!value)throw std::runtime_error(message);}
void EmberScene::shot(const std::string& name){redraw();utils::captureScreen([this](bool ok,const std::string&){if(!ok){std::ofstream out(std::filesystem::u8path(smokeDir_)/"capture-error.txt");out<<"GPU screenshot capture failed";}},smokeDir_+"/"+name+".png");}
// Only run when both capture environment variables are set. Advance the live
// action manager at a fixed rate so disk latency cannot skip a projectile.
void EmberScene::previewStep(){
    if(capturing_)return;
    auto *director=Director::getInstance();
    bool advanced=std::getenv("EMBER_ADVANCED_PREVIEW")!=nullptr;
    if(previewFrame_>=(advanced?8:6)*24){director->end();return;}
    director->getScheduler()->setTimeScale(0);
    if(previewFrame_%24==0){
        smokeStep_=(advanced?36:20)+2*(previewFrame_/24);
        smokeStep();
    }else director->getActionManager()->update(1.f/24);
    capturing_=true;
    utils::captureScreen([this](bool ok,const std::string&){
        if(!ok)Director::getInstance()->end();
        ++previewFrame_;capturing_=false;
    },smokeDir_+"/frame-"+std::to_string(previewFrame_)+".png");
}
void EmberScene::smokeStep(){
    if(std::getenv("EMBER_ENDLESS_CHECK")){
        auto& ui=session_;auto& g=ui.game;
        switch(smokeStep_++){
        case 0:
            finishcheck::victory(ui,false,true);ui.takeFinale();ui.takeImpacts();ui.tick(500);
            check(ui.view.discovery,"final relic missing");shot("01-relic");break;
        case 1:check(ui.click(610,560),"relic receipt");shot("02-result");break;
        case 2:check(ui.click(735,528) && g.s.cycle==1 && g.s.stage==0,"endless entry");shot("03-map");break;
        case 3:check(ui.action(int(Command::Route),0),"second map entry");ui.tick(800);shot("04-fight");break;
        case 4:
            for(int i=0;i<8;++i){g.s.boss=true;g.rollDrop();}
            g.s.boss=false;g.s.drop=-1;ui.action(102);ui.pointerMove(190,563);shot("05-deck");break;
        case 5:ui.action(105);ui.action(106);ui.action(120);shot("06-records");break;
        case 6:ui.action(105);g.start(1);g.s.stage=2;g.s.path={0,2};g.route(6);ui.refresh();
            check(ui.action(142)&&ui.action(143,1),"remove selection");shot("07-shop");break;
        case 7:check(ui.action(144,1)&&g.s.gold==20 && g.s.deck.size()==7,"shop removal");
            std::ofstream(std::filesystem::u8path(smokeDir_)/"endless-ok.txt")<<"passed";
            Director::getInstance()->end();break;
        }
        return;
    }
    if(smokeStep_>=20 && smokeStep_<32){
        int index=(smokeStep_-20)/2,role=index%2;
        if(smokeStep_++%2==0){
            using C=adventure::Card;
            const C cards[]={C::Strike,C::Brace,C::TacticalPlan};
            auto& game=session_.game;game.start(role);
            int id=int(cards[index/2]);
            game.s.deck.resize(4);
            game.s.deck.insert(game.s.deck.end(),4,{id,0});
            game.battle(0);
            int slot=0;
            while(game.s.hand.at(slot).id!=id)++slot;
            session_.cancel();session_.quickAnimations=false;session_.takeImpacts();
            effects_->removeAllChildren();redraw();
            check(session_.action(int(Command::SelectCard),slot),"basic card play");
            if(index<2)check(session_.action(int(Command::Target),1),"second foe selection");
            redraw();check(effects_->getChildByTag(index<2?901:1000)!=nullptr,"role effect missing");
        }else {
            check(session_.view.inFlight.empty(),"projectile failed to land");
            shot("fx-"+std::to_string(index));
        }
        return;
    }
    if(smokeStep_==32 || smokeStep_==34){
        auto& game=session_.game;game.start(1);
        game.s.deck.assign(8,{int(adventure::Card::Strike),0});game.battle(0);
        int target=smokeStep_==32?0:1;
        // Use the authoritative combat core to reach a real lethal strike.
        for(int step=0;step<32;++step){
            if(game.s.energy==0 || game.s.hand.empty()){check(game.endTurn(),"fixture turn");continue;}
            int enemy=game.s.enemies[0].hp>0?0:1;
            Game next=game;check(next.play(0,enemy),"fixture strike");
            if(enemy==target && next.s.enemies[enemy].hp<=0)break;
            game=std::move(next);
        }
        session_.cancel();session_.takeImpacts();effects_->removeAllChildren();redraw();
        check(session_.action(int(Command::SelectCard),0) && session_.action(int(Command::Target),target),"lethal flask");
        redraw();check(smokeStep_==32?fallenSlot_==0:finishHold_>0,"lethal hold");
        ++smokeStep_;return;
    }
    if(smokeStep_==33 || smokeStep_==35){
        if(fallenTime_>0)return;
        check(smokeStep_==33?session_.game.s.phase==Phase::Battle:session_.game.s.phase==Phase::Reward,"lethal transition");
        ++smokeStep_;return;
    }
    if(smokeStep_>=36 && smokeStep_<36+2*int(std::size(fxcheck::examples))){
        int index=(smokeStep_-36)/2;
        if(smokeStep_++%2==0){
            effects_->removeAllChildren();session_.view.inFlight.clear();session_.quickAnimations=false;
            int slot=fxcheck::prepare(session_,fxcheck::examples[index]);redraw();
            check(session_.action(int(Command::SelectCard),slot) && session_.action(int(Command::Target),1),"advanced play");
            redraw();
            check(effects_->getChildByTag(901) && session_.view.inFlight.size()==1,"target or HUD mismatch");
        }else{
            check(session_.view.inFlight.empty(),"attack did not land");
            shot("advanced-"+std::to_string(index));
        }
        return;
    }
    if(smokeStep_==72){
        check(!film_,"early victory cinematic");
        session_.quickAnimations=true;
        finishcheck::victory(session_,false,false);redraw();
        check(finishHold_>0 && !film_,"direct final hit ordering");
        ++smokeStep_;return;
    }
    if(smokeStep_==73){
        check(!film_ && session_.game.s.phase==Phase::Victory && filmTime_>=epilogue::Film::duration,"finale completion");
        shot("victory-return");++smokeStep_;return;
    }
    if(smokeStep_==74){
        finishcheck::victory(session_,true,true);redraw();
        check((film_ || finishHold_>0) && session_.game.s.phase==Phase::Victory,"poison finale");
        ++smokeStep_;return;
    }
    if(smokeStep_==75)throw std::runtime_error("poison finale never started");
    switch(smokeStep_++){
    case 0:check(session_.game.s.phase==Phase::Menu,"initial menu");
        check(session_.click(640,475)&&session_.view.room.screen==lan::Screen::Setup,"LAN menu button");
        check(session_.action(lan::Back)&&!session_.online(),"return from expedition setup");shot("00-menu");break;
    case 1:check(session_.action(110)&&session_.choosingRole,"role page");shot("01-role");break;
    case 2:check(session_.action(111)&&session_.game.s.phase==Phase::Map,"start adventure");shot("02-map");break;
    case 3:check(session_.action(int(Command::Route),0),"battle entry");session_.tick(600);shot("03-battle");break;
    case 4:{int card=-1;for(int i=0;i<int(session_.game.s.hand.size());++i)if(database()[session_.game.s.hand[i].id].targeted){card=i;break;}check(card>=0,"attack card fixture");auto p=View::basePose(card,int(session_.game.s.hand.size()));session_.pointerDown(int(p.x),int(p.y));session_.pointerMove(830,470);check(session_.dragged==card,"drag follows pointer");shot("04-drag");break;}
    case 5:{int hp=session_.game.s.enemies[0].hp;check(session_.pointerUp(830,470)&&session_.game.s.enemies[0].hp<hp,"drag resolves against foe");redraw();check(effects_->getChildByTag(900)!=nullptr,"impact anchored to first foe");auto before=session_.game.encode();auto notice=session_.game.s.notice;session_.action(100);session_.game.s.hp=1;check(session_.action(101),"save load command");session_.game.s.notice=notice;check(session_.game.encode()==before,"save restore");shot("05-played");break;}
    case 6:check(session_.action(int(Command::EndTurn)),"end turn");session_.tick(370);check(session_.game.s.turn==2,"enemy phase committed");shot("06-enemy");break;
    case 7:session_.tick(1500);session_.action(123);check(session_.view.buttons.size()==5,"settings four controls");check(session_.action(124)&&!session_.soundEnabled,"mute switch");check(session_.action(125)&&session_.soundVolume==90,"volume switch");shot("07-settings");break;
    case 8:session_.action(105);session_.action(102);shot("08-deck");break;
    case 9:session_.action(105);session_.action(104);shot("09-rules");break;
    case 10:session_.action(105);session_.game.start(1);session_.game.s.stage=2;session_.game.s.path={0,2};shot("10-route-progress");break;
    case 11:{auto n=RouteMap::nodes()[5];check(session_.click(n.x,n.y)&&session_.game.s.phase==Phase::Event,"route branch enters event");check(session_.action(int(Command::EventChoice),1)&&session_.game.s.stage==3,"event advances");shot("11-event-complete");break;}
    case 12:session_.game.start(1);session_.game.s.deck.assign(8,{int(adventure::Card::TacticalPlan),0});session_.game.battle(0);session_.cancel();for(int i=0;i<3;++i)check(session_.action(int(Command::SelectCard),0),"draw card effect");check(session_.game.s.hand.size()==8,"expanded hand");shot("12-eight-cards");break;
    case 13:{session_.game.start(0);session_.game.s.deck.assign(8,{5,0});session_.game.battle(0);session_.cancel();int guard=0;while(session_.game.s.phase==Phase::Battle&&++guard<30){if(session_.game.s.energy>=2){check(session_.action(int(Command::SelectCard),0)&&session_.action(int(Command::Target),session_.game.s.enemies[0].hp>0?0:1),"scripted card play");}else{session_.action(int(Command::EndTurn));session_.tick(2000);}}check(session_.game.s.phase==Phase::Reward&&session_.history.size()==1,"win to reward and history");shot("13-reward");break;}
    case 14:session_.action(int(Command::Reward),0);session_.action(120);shot("14-history");break;
    case 15:{
        session_.action(105);session_.game.start(0);session_.game.s.stage=2;session_.game.s.path={0,1};session_.cancel();
        check(session_.click(217,231),"enter elite");session_.tick(800);shot("15-elite");break;}
    case 16:{
        auto& g=session_.game;g.start(0);g.s.path={0,1,3,8,10};g.s.stage=5;g.s.phase=Phase::Reward;
        g.s.rewards={{int(adventure::Card::ArmorPiercer),0},{int(adventure::Card::Steadfast),0}};
        g.s.notice="苔关统领已败，选择一张首领牌。";
        session_.cancel();shot("16-boss-reward");break;}
    case 17:{
        auto& g=session_.game;g.start(1);g.s.deck.assign(8,{int(adventure::Card::Scout),0});
        g.route(0);session_.cancel();check(session_.action(int(Command::SelectCard),0),"scout selection");
        shot("17-scout");break;}
    case 18:check(session_.click(640,341)&&session_.game.s.energy==2,"scout choice");shot("18-chosen");break;
    case 19:{
        auto& g=session_.game;g.start(1);g.s.path={0,1,3,8,10,13,15,18};g.s.stage=8;g.s.phase=Phase::Reward;
        g.s.rewards={{int(adventure::Card::Reserve),0},{int(adventure::Card::Detonate),0},{int(adventure::Card::ToxicLance),0}};
        g.s.notice="战斗胜利，选择一张精英牌。";session_.cancel();shot("19-elite-rewards");break;}
    default:{std::sort(paintTimes_.begin(),paintTimes_.end());std::ofstream out(std::filesystem::u8path(smokeDir_)/"cocos-verification.json");out<<"{\"engine\":\"Cocos2d-x 3.17.2\",\"checks\":"<<smokeChecks_<<",\"render_refreshes\":"<<paintTimes_.size()<<",\"refresh_median_ms\":"<<paintTimes_[paintTimes_.size()/2]<<",\"refresh_p95_ms\":"<<paintTimes_[paintTimes_.size()*95/100]<<",\"card_cache_faces\":"<<painter_.cardCacheSize()<<",\"audio_device_initialized\":"<<(session_.audioAvailable?"true":"false")<<",\"test_audio_suppressed\":true,\"menu_map_battle_drag_save_settings_reward_history\":true}";out.close();Director::getInstance()->end();break;}
    }
}
