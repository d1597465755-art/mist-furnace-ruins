#pragma once
#include "cocos2d.h"
#include "SharpLabel.hpp"
#include "../src/Impact.hpp"

namespace combatfx {
inline void recoil(cocos2d::Node* actor, float dx, float speed) {
    using namespace cocos2d;
    if (!actor) return;
    actor->stopAllActions();
    actor->setPosition(Vec2::ZERO);
    actor->runAction(Sequence::create(MoveTo::create(.035f*speed, {dx,2}),
        DelayTime::create(.035f*speed), EaseSineOut::create(MoveTo::create(.14f*speed, Vec2::ZERO)), nullptr));
}

inline void show(cocos2d::Node* layer, const cocos2d::Vec2& at, const ember::Impact& hit,
                 float speed=1.f, float size=1.f, const std::string& prefix={}) {
    using namespace cocos2d;
    using K=ember::ImpactKind;
    auto* root=Node::create();
    // A new strike on the same target replaces its old readout.
    const int tag=900+hit.target;
    if(auto* prior=layer->getChildByTag(tag)) prior->removeFromParent();
    layer->addChild(root,0,tag);
    root->setPosition(at);
    root->setScale(size);
    const bool shield=hit.kind==K::Guard || hit.kind==K::Break;
    const bool venom=hit.kind==K::Venom;
    Color4F tint=shield?Color4F(.43f,.88f,1,1):venom?Color4F(.63f,.93f,.38f,1):Color4F(1,.58f,.22f,1);
    const Color4F white(1,.96f,.82f,1);
    const bool strong=hit.forceful();
    if(!shield && !venom && !hit.targetedMotion()) {
        auto* slash=DrawNode::create();
        float w=strong?85.f:53.f;
        slash->drawTriangle({-w,-w*.51f},{-10,10},{w,w*.56f},tint);
        slash->drawTriangle({-w*.78f,-w*.38f},{-6,4},{w,w*.56f},white);
        root->addChild(slash);
        slash->runAction(Sequence::create(DelayTime::create(.06f*speed),FadeOut::create(.11f*speed),nullptr));
    }
    int count=hit.targetedMotion() && !shield ? 0 : (strong?10:6);
    for(int i=0;i<count;++i){
        float angle=(i+.27f)*6.2831853f/count;
        Vec2 dir(std::cos(angle),std::sin(angle));
        Vec2 normal(-dir.y,dir.x);
        auto* spark=DrawNode::create();
        float radius=shield?25.f:venom?12.f:6.f;
        spark->setPosition(dir*radius);
        if(venom) spark->drawSolidCircle(Vec2::ZERO,3.f+i%3,0,12,tint);
        else if(shield) {
            spark->drawSegment(normal*(-8),normal*8,2.f,tint);
            if(hit.kind==K::Break)spark->drawTriangle(normal*(-8),normal*8,dir*(-8),white);
        } else spark->drawTriangle(normal*(-2.4f),normal*2.4f,dir*(strong?23.f:13.f),i%2?tint:white);
        root->addChild(spark);
        Vec2 travel=venom?Vec2(dir.x*18,22+dir.y*12):dir*(strong?48.f:24.f);
        spark->runAction(Spawn::create(EaseSineOut::create(MoveBy::create(.24f*speed,travel)),
            Sequence::create(DelayTime::create(.07f*speed),FadeOut::create(.17f*speed),nullptr),nullptr));
    }
    auto caption=prefix+hit.caption();
    if(hit.advanced()){
        // Keep the numbers legible over bright slashes and explosions.
        float width=22;
        for(unsigned char c:caption)if((c&0xc0)!=0x80)
            width+=(c>=128?1.f:c==' '?.29f:.6f)*(strong?36.f:28.f);
        auto* backing=DrawNode::create();
        backing->setBlendFunc(BlendFunc::ALPHA_NON_PREMULTIPLIED);
        width=std::min(358.f,width);
        float height=strong?22.f:18.f;
        backing->drawSolidRect({-width/2,-height},{width/2,height},Color4F(.05f,.09f,.13f,.83f));
        backing->setPosition(0,32);root->addChild(backing,1);
        backing->runAction(Spawn::create(EaseSineOut::create(MoveBy::create(.52f*speed,{0,34})),
            Sequence::create(DelayTime::create(.31f*speed),FadeOut::create(.21f*speed),nullptr),nullptr));
    }
    auto addText=[&](Vec2 offset,const Color3B& color){
        auto* label=createSharpLabel(caption,"Microsoft YaHei",strong?36.f:28.f,Size(360,54),
            TextHAlignment::CENTER,TextVAlignment::CENTER);
        label->setColor(color);
        label->setPosition(offset+Vec2(0,32));
        root->addChild(label,2);
        label->runAction(Spawn::create(EaseSineOut::create(MoveBy::create(.52f*speed,{0,34})),
            Sequence::create(DelayTime::create(.31f*speed),FadeOut::create(.21f*speed),nullptr),nullptr));
    };
    addText({1,-2},Color3B(30,26,22));
    addText(Vec2::ZERO,shield?Color3B(172,240,255):venom?Color3B(201,255,150):Color3B(255,229,170));
    root->runAction(Sequence::create(DelayTime::create(.54f*speed),RemoveSelf::create(),nullptr));
}
}
