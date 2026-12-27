#pragma once
#include "cocos2d.h"
#include "SharpLabel.hpp"
#include "../src/View.hpp"
#include <unordered_map>
#include <sstream>

// The game produces renderer-independent marks. Only this class knows Cocos nodes.
// Reuse the stationary nodes, but keep them at native window resolution.
// Only card faces need to be flattened into textures for rotation and dragging.
class CocosPainter {
    static constexpr int kCacheScale = 2;
    std::unordered_map<std::string,cocos2d::RenderTexture*> cards_;
    cocos2d::Node* backdrop_=nullptr;
    std::string backdropKey_;
    static std::string key(const ember::View& v,size_t first,size_t last){
        std::ostringstream out;
        for(size_t i=first;i<last;++i){const auto& m=v.marks[i];out<<int(m.shape)<<','<<m.box.x<<','<<m.box.y<<','<<m.box.w<<','<<m.box.h<<','<<m.color<<','<<m.size<<','<<m.cover<<','<<m.opacity<<','<<m.actor<<':'<<m.text.size()<<':'<<m.text;
            for(auto p:m.points)out<<','<<p[0]<<','<<p[1];for(auto c:m.crop)out<<','<<c;out<<';';}
        return out.str();
    }
    static float cross(cocos2d::Vec2 a,cocos2d::Vec2 b,cocos2d::Vec2 c){return (b-a).cross(c-a);}
    static void polygon(cocos2d::DrawNode* draw,std::vector<cocos2d::Vec2> points,cocos2d::Color4F color){
        if(points.size()<3)return;float area=0;
        for(size_t i=0;i<points.size();++i)area+=points[i].cross(points[(i+1)%points.size()]);float sign=area>=0?1.f:-1.f;
        while(points.size()>3){bool cut=false;
            for(size_t i=0;i<points.size();++i){size_t previous=(i+points.size()-1)%points.size(),next=(i+1)%points.size();auto a=points[previous],b=points[i],c=points[next];if(cross(a,b,c)*sign<=0.01f)continue;
                bool inside=false;for(size_t j=0;j<points.size();++j)if(j!=i&&j!=previous&&j!=next&&cross(a,b,points[j])*sign>=0&&cross(b,c,points[j])*sign>=0&&cross(c,a,points[j])*sign>=0){inside=true;break;}
                if(inside)continue;draw->drawTriangle(a,b,c,color);points.erase(points.begin()+i);cut=true;break;
            }
            if(!cut){draw->drawSolidPoly(points.data(),int(points.size()),color);return;}
        }
        draw->drawTriangle(points[0],points[1],points[2],color);
    }
    static cocos2d::Node* layer(const ember::View& v,size_t first,size_t last,float height){
        using namespace cocos2d;auto root=Node::create();std::vector<Node*> stack{root};DrawNode* batch=nullptr;
        for(size_t i=first;i<last;++i){const auto& m=v.marks[i];auto b=m.box;auto parent=stack.back();auto point=[&](float x,float y){return Vec2(x,stack.size()==1?height-y:-y);};
            if(m.shape==ember::Shape::Push){batch=nullptr;auto n=Node::create();n->setPosition(point(float(b.x),float(b.y)));n->setRotation(b.h/1000.f);n->setScale(b.w/1000.f);n->setCascadeOpacityEnabled(true);n->setOpacity(static_cast<GLubyte>(m.opacity));parent->addChild(n);stack.push_back(n);continue;}
            if(m.shape==ember::Shape::Pop){batch=nullptr;if(stack.size()>1)stack.pop_back();continue;}
            Color4F color(((m.color>>16)&255)/255.f,((m.color>>8)&255)/255.f,(m.color&255)/255.f,m.opacity/255.f);
            if(m.shape==ember::Shape::Image){batch=nullptr;auto texture=Director::getInstance()->getTextureCache()->addImage("assets/"+m.text);if(!texture)throw std::runtime_error("Missing image: "+m.text);auto size=texture->getContentSize();float sx=size.width*m.crop[0]/10000.f,sy=size.height*m.crop[1]/10000.f,sw=size.width*m.crop[2]/10000.f,sh=size.height*m.crop[3]/10000.f;
                if((m.text=="scenes.png"||m.text=="menu-background.png"||m.text=="map-background.png")&&m.cover){float ratio=float(b.w)/b.h;if(sw/sh>ratio){float w=sh*ratio;sx+=(sw-w)/2;sw=w;}else{float h=sw/ratio;sy+=(sh-h)/2;sh=h;}}
                auto sprite=Sprite::createWithTexture(texture,Rect(sx,sy,sw,sh));sprite->setOpacity(static_cast<GLubyte>(m.opacity));sprite->setAnchorPoint(Vec2(0,1));sprite->setPosition(point(float(b.x),float(b.y)));sprite->setScaleX(b.w/sw);sprite->setScaleY(b.h/sh);if(m.actor!=-2){
                    auto* pivot=Node::create();pivot->setName("actor"+std::to_string(m.actor));
                    pivot->addChild(sprite);parent->addChild(pivot);
                }else parent->addChild(sprite);
                continue;
            }
            if(m.shape==ember::Shape::Text){batch=nullptr;auto label=createSharpLabel(m.text,"Microsoft YaHei",float(m.size),Size(float(b.w),float(b.h)),TextHAlignment::LEFT,TextVAlignment::TOP);label->setAnchorPoint(Vec2(0,1));label->setPosition(point(float(b.x),float(b.y)));label->setTextColor(Color4B(color));parent->addChild(label);continue;}
            if(!batch){batch=DrawNode::create();parent->addChild(batch);}
            if(m.shape==ember::Shape::Line)batch->drawSegment(point(float(b.x),float(b.y)),point(float(b.x+b.w),float(b.y+b.h)),1.f,color);
            else if(m.shape==ember::Shape::Rect)batch->drawSolidRect(point(float(b.x),float(b.y)),point(float(b.x+b.w),float(b.y+b.h)),color);
            else{std::vector<Vec2> points;if(m.shape==ember::Shape::Poly){for(auto p:m.points)points.push_back(point(float(p[0]),float(p[1])));}else{for(int j=0;j<48;++j){float a=j*6.2831853f/48;points.push_back(point(b.x+b.w*.5f+std::cos(a)*b.w*.5f,b.y+b.h*.5f+std::sin(a)*b.h*.5f));}}polygon(batch,std::move(points),color);}
        }
        return root;
    }
    static cocos2d::RenderTexture* capture(cocos2d::Node* layer,int w,int h){
        auto target=cocos2d::RenderTexture::create(w*kCacheScale,h*kCacheScale,cocos2d::Texture2D::PixelFormat::RGBA8888);
        if(!target)throw std::runtime_error("RenderTexture allocation failed");
        target->retain();
        auto* scaled=cocos2d::Node::create();
        scaled->setScale(float(kCacheScale));
        scaled->addChild(layer);
        target->beginWithClear(0,0,0,0);
        scaled->visit();
        target->end();
        return target;
    }
    static cocos2d::Sprite* sprite(cocos2d::RenderTexture* target){
        auto* s=cocos2d::Sprite::createWithTexture(target->getSprite()->getTexture(),target->getSprite()->getTextureRect());
        s->setFlippedY(true);
        s->setBlendFunc(cocos2d::BlendFunc::ALPHA_PREMULTIPLIED);
        s->setOpacityModifyRGB(true);
        return s;
    }
public:
    ~CocosPainter(){for(auto& item:cards_)item.second->release();if(backdrop_)backdrop_->release();}
    cocos2d::Node* actor(int slot)const{return backdrop_?backdrop_->getChildByName("actor"+std::to_string(slot)):nullptr;}
    size_t cardCacheSize()const{return cards_.size();}
    cocos2d::Node* paint(const ember::View& v){
        using namespace cocos2d;auto surface=Node::create();size_t first=0;while(first<v.marks.size()&&v.marks[first].shape!=ember::Shape::Push)++first;
        auto baseKey=key(v,0,first);
        if(!backdrop_||baseKey!=backdropKey_){
            if(backdrop_)backdrop_->release();
            backdrop_=layer(v,0,first,800);
            backdrop_->retain();
            backdropKey_=std::move(baseKey);
        } else {
            backdrop_->removeFromParentAndCleanup(false);
        }
        surface->addChild(backdrop_);
        size_t i=first;
        while(i<v.marks.size()){
            const auto& pose=v.marks[i];if(pose.shape!=ember::Shape::Push){surface->addChild(layer(v,i,v.marks.size(),800));break;}
            size_t last=i+1;int depth=1;for(;last<v.marks.size();++last){if(v.marks[last].shape==ember::Shape::Push)++depth;if(v.marks[last].shape==ember::Shape::Pop&&--depth==0)break;}
            if(last==v.marks.size())throw std::runtime_error("Unbalanced card marks");
            auto faceKey=key(v,i+1,last);auto found=cards_.find(faceKey);
            if(found==cards_.end()){auto face=layer(v,i+1,last,0);face->setPosition(Vec2(112,136));found=cards_.emplace(std::move(faceKey),capture(face,224,272)).first;}
            auto card=sprite(found->second);card->setPosition(Vec2(float(pose.box.x),800.f-pose.box.y));card->setRotation(pose.box.h/1000.f);card->setScale(pose.box.w/(1000.f*kCacheScale));card->setOpacity(static_cast<GLubyte>(pose.opacity));surface->addChild(card);i=last+1;
        }
        return surface;
    }
};
