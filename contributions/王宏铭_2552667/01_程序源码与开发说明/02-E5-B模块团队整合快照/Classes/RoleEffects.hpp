#pragma once
#include "CombatEffects.hpp"
#include <cmath>
#include <algorithm>

// World-space card animation. The timeline is visual only; the battle core is authoritative.
namespace rolefx {
using V=cocos2d::Vec2;
using D=cocos2d::DrawNode;
using C=cocos2d::Color4F;
using M=ember::CardMotion;
constexpr float pi=3.14159265f;
inline float sat(float n){return std::clamp(n,0.f,1.f);}
inline float smooth(float n){n=sat(n);return n*n*(3-2*n);}
inline float fade(float t,float start,float end){return 1-smooth((t-start)/(end-start));}
inline V dir(float a){return {std::cos(a),std::sin(a)};}
inline V mix(V a,V b,float u){return a+(b-a)*u;}
inline C tint(unsigned rgb,float alpha=1){
    return {((rgb>>16)&255)/255.f,((rgb>>8)&255)/255.f,(rgb&255)/255.f,sat(alpha)};
}
inline void dot(D* d,V p,float r,unsigned color,float a=1){
    if(r>0 && a>0)d->drawSolidCircle(p,r,0,20,tint(color,a));
}
inline void glow(D* d,V p,float r,unsigned col,float a){
    for(int i=6;i>0;--i)dot(d,p,r*i/6,col,a*(7-i)*.038f);
}
inline void star(D* d,V p,float r,unsigned col,float alpha){
    if(r<=0 || alpha<=0)return;
    for(int i=0;i<4;++i){
        auto e=dir(i*pi/2);V n(-e.y,e.x);
        d->drawTriangle(p+n*(r*.19f),p-n*(r*.19f),p+e*(r*(i%2?1.24f:.83f)),tint(col,alpha));
    }
}
inline void arc(D* d,V c,float rx,float ry,float from,float to,float thick,unsigned color,float alpha,int segments=36){
    V last;
    for(int i=0;i<=segments;++i){
        float a=from+(to-from)*i/segments;
        V next=c+V(std::cos(a)*rx,std::sin(a)*ry);
        if(i)d->drawSegment(last,next,thick,tint(color,alpha));
        last=next;
    }
}
inline void quad(D* d,V a,V b,V c,V e,C color){
    d->drawTriangle(a,b,c,color);d->drawTriangle(a,c,e,color);
}
inline void band(D* d,V c,float r,float start,float sweep,float width,unsigned color,float a){
    V outer,inner;
    for(int i=0;i<=32;++i){
        float u=i/32.f;auto n=dir(start+sweep*u);
        V p=c+n*r,q=c+n*(r-width*std::sin(pi*u));
        if(i)quad(d,outer,p,q,inner,tint(color,a));
        outer=p;inner=q;
    }
}
inline void spray(D* d,V p,float t,bool liquid){
    if(t<0 || t>.48f)return;
    float u=t/.48f, a=fade(u,.28f,1.f);
    unsigned hue=liquid?0xA9FF43:0xFF922D;
    glow(d,p,88.f+60*u,hue,a);
    if(u<.38f)star(d,p,69*(1-u/.38f),0xFFFFDC,a);
    for(int i=0;i<24;++i){
        float angle=2*pi*i/24+.16f*std::sin(i*25.f);
        V e=dir(angle);
        float distance=(72.f+(i*47)%95)*(2*u-u*u);
        V at=p+e*distance+V(0,(liquid?36.f:13.f)*u-(liquid?104.f:49.f)*u*u);
        unsigned color=i%3?hue:0xFFF8BC;
        if(liquid){
            float r=(3.f+i%6)*a;
            dot(d,at,r+1,0x254732,a);dot(d,at,r,color,a);
            dot(d,at+V(-.3f*r,.4f*r),r*.3f,0xFFFFE6,a);
            if(i%3==0)d->drawSegment(at,at-e*(16*a),1.7f,tint(color,a));
        }else{
            V n(-e.y,e.x);float w=(1.3f+i%3)*a;
            d->drawTriangle(at+n*w,at-n*w,at+e*((11+i%5*6)*a),tint(color,a));
        }
    }
    if(liquid){
        for(int i=0;i<9;++i){
            auto z=p+V(std::sin(4.f*i+u)*54*(.3f+u),i%3*17+76*u-26);
            dot(d,z,11+u*30,i%2?0xB4F847:0x48CD73,.17f*a);
            arc(d,z,4+u*6,4+u*6,.3f,5.4f,1,0xECFFAA,.8f*a,12);
        }
    }
}
inline void sword(D* d,V src,V dst,float t){
    float wind=smooth(t/.105f),swing=smooth((t-.095f)/.18f);
    V h=src+V(43+35*swing,1+34*wind-48*swing);
    float angle=1.25f+.56f*wind-2.49f*swing;
    V e=dir(angle),n(-e.y,e.x);
    auto local=[&](float x,float y){return h+e*x+n*y;};
    float a=fade(t,.29f,.46f);
    if(t>.095f && a>0){
        band(d,h,132,angle,2.48f*swing,44,0xFF9128,.5f*a);
        band(d,h,130,angle,2.48f*swing,16,0xFFF4A6,.93f*a);
        band(d,h,134,angle,2.48f*swing,5,0xFFFFEF,a);
    }
    if(a>0){
        d->drawSegment(local(-27,0),local(22,0),6,tint(0x382021,a));
        dot(d,local(-28,0),7,0xF1A642,a);
        for(int i=-21;i<9;i+=6)d->drawSegment(local(float(i),-4),local(i+3.f,4),1.5f,tint(0xB7753C,a));
        auto face=[&](float w,unsigned dark,unsigned light){
            quad(d,local(13,w),local(98,w*.84f),local(133,0),local(13,0),tint(light,a));
            quad(d,local(13,-w),local(98,-w*.84f),local(133,0),local(13,0),tint(dark,a));
        };
        face(17,0x562D19,0x542A1B);face(14,0xBD6221,0xFFF6BA);
        d->drawSegment(local(23,0),local(114,0),2,tint(0xFFCB44,a));
        d->drawSegment(local(18,13),local(95,11),1.6f,tint(0xFFFFFC,a));
        for(int side:{-1,1}){
            d->drawSegment(local(13,0),local(8,26.f*side),5,tint(0x633620,a));
            d->drawSegment(local(13,0),local(8,26.f*side),3,tint(0xFFB62D,a));
        }
        dot(d,local(13,0),9,0x773D25,a);dot(d,local(13,0),6,0xFFCE57,a);
        star(d,local(118,3),12,0xFFFFDD,a);
    }
    if(t>.15f && t<.4f){
        float q=sat((t-.15f)/.145f),f=fade(t,.30f,.40f);
        V base=src+V(129,17),head=mix(base,dst,q)+V(0,23*std::sin(pi*q));
        V c=head-V(155,0);
        for(int i=0;i<7;++i){
            float dy=float(i-3)*8;
            V tail=mix(base,head,std::max(0.f,1.f-(.39f+i%3*.16f)));
            d->drawSegment(tail+V(0,dy+20),head+V(-12,dy),i%2?1.f:2.f,tint(i%2?0xFFFCA2:0xFFAF45,f*q*.8f));
        }
        band(d,c,156,-.9f,1.8f,42,0xFA6A1A,.52f*f);
        band(d,c,158,-.86f,1.72f,17,0xFFD533,f);
        band(d,c,161,-.78f,1.56f,7,0xFFFFD7,f);
    }
    if(t>=.295f){
        float u=sat((t-.295f)/.22f),f=1-u;
        V v(.70f,-.714f),w(.714f,.70f);
        for(int i=0;i<3;++i){
            float h2=(17-i*6.f)*f;
            quad(d,dst-v*127,dst+w*h2,dst+v*127,dst-w*h2,tint(i==2?0xFFFFFF:i?0xFFDA55:0xFF8811,f));
        }
        spray(d,dst,t-.295f,false);
    }
}
// Dark outline, glass rim and a liquid meniscus that stays level during flight.
inline void bottle(D* d,V p,float angle,float scale,unsigned liquid,float a){
    auto up=dir(angle+pi/2),side=dir(angle);
    auto local=[&](float x,float y){return p+(side*x+up*y)*scale;};
    auto neck=[&](float lo,float hi,float width,unsigned color){
        d->drawSegment(local(0,lo),local(0,hi),width*scale,tint(color,a));
    };
    neck(9,24,9,0x142E32);neck(9,24,6,0xBCF8DB);
    neck(25,31,6,0x653120);neck(26,30,4,0xE6A150);
    d->drawSegment(local(-9,23),local(9,23),3*scale,tint(0xF3FFDC,a));
    dot(d,p,19*scale,0x143036,a);dot(d,p,16.8f*scale,0xBEFFEF,a);dot(d,p,14.3f*scale,0x22564C,a);
    for(int i=0;i<16;++i){
        V a1=dir(pi+i*pi/16)*14*scale,a2=dir(pi+(i+1)*pi/16)*14*scale;
        d->drawTriangle(p,p+a1,p+a2,tint(liquid,a));
    }
    d->drawSolidCircle(p,14*scale,0,22,1,.24f,tint(0xF1FFAA,a));
    dot(d,local(-7,8),3.9f*scale,0xFFFFFF,a);
    dot(d,p+V(6,-6)*scale,2*scale,0xF5FFD0,a);
}
inline void flask(D* d,V src,V dst,float t){
    float u=sat(t/.36f);
    auto at=[&](float v){return mix(src+V(62,20),dst,v)+V(0,4*188*v*(1-v));};
    if(t<.36f){
        for(int i=1;i<=18;++i){
            float v=u-i*.015f;if(v<0)break;
            float a=(19-i)/19.f;
            d->drawSegment(at(v),at(v+.015f),7*a,tint(0x8AFF49,a*.55f));
            d->drawSegment(at(v),at(v+.015f),2*a,tint(0xFFFFCB,a));
            if(i%2==0)dot(d,at(v)+V(0,13*std::sin(i*19.f)-i),4*a,0xDBFA50,a);
        }
        glow(d,at(u),44,0xB6FA46,.92f);
        bottle(d,at(u),.33f-7.6f*u,1.08f,0xAAFD22,1);
    }else{
        spray(d,dst,t-.36f,true);
        const float q=sat((t-.36f)/.35f);
        for(int i=0;i<8;++i){
            V e=dir(.77f*i+.25f),n(-e.y,e.x);
            V p=dst+e*(115*q)+V(0,-82*q*q);
            d->drawTriangle(p+n*6,p-n*4,p+e*(22-12*q),tint(0xEAFFEA,1-q));
        }
    }
}
inline void defense(D* d,V src,float t,bool glass){
    float u=smooth(t/.20f),a=fade(t,.53f,.86f),pulse=std::sin(pi*sat(t/.32f));
    const unsigned color=glass?0x61FFD7:0xFFC050;
    V center=src+V(glass?0.f:54.f, -25*(1-u));
    if(u<=0 || a<=0)return;
    float r=(.32f+.68f*u+.09f*pulse);
    glow(d,center,125*r,color,.60f*a);
    if(glass){
        float radius=111*r;
        d->drawSolidCircle(center,radius,0,64,tint(0x49E6C9,.14f*a));
        arc(d,center,radius,radius,0,2*pi,3,color,.89f*a,70);
        arc(d,center,radius-6,radius-6,.25f,2.1f,1.7f,0xECFFF6,a);
        arc(d,center,radius-11,radius-11,1.95f,2.55f,4,0xE9FFFF,.86f*a);
        arc(d,center,radius-11,radius-11,4.82f,5.72f,2,0xD6FF95,a);
        for(int i=0;i<12;++i){
            float b=i*pi/6+t*2.3f;
            V point=center+dir(b)*(radius-4.f+7*std::sin(i*2.4f+t*8));
            dot(d,point,4+i%4,0x147872,a);
            dot(d,point,3+i%4,i%2?0xACFF80:0x9EFFFF,a);
            dot(d,point+V(-1,2),1.5f,0xFFFFFF,a);
        }
        for(int i=0;i<9;++i){
            auto p=center+V((i%2?-1.f:1.f)*(49+i*4),-78+std::fmod(149*t+i*45,147.f));
            arc(d,p,3+i%4,3+i%4,0,2*pi,1.2f,0xD0FFEF,a,14);
        }
    }else{
        auto p=[&](float x,float y){return center+V(x,y)*r;};
        auto plate=[&](float k,unsigned left,unsigned right){
            for(int sign:{-1,1}){
                float edge=sign*k;
                auto c=tint(sign<0?left:right,a);
                quad(d,p(0,83*k),p(70*edge,60*k),p(62*edge,-24*k),p(0,0),c);
                d->drawTriangle(p(0,0),p(62*edge,-24*k),p(0,-87*k),c);
            }
        };
        plate(1,0x432819,0x452617);plate(.95f,0xFFF3A4,0xE89126);
        plate(.83f,0x854123,0x783D26);plate(.77f,0x396067,0x213948);
        for(float k:{-1.f,1.f}){
            d->drawSegment(p(0,-62),p(44*k,-17),2*r,tint(0xF3AC3E,a));
            d->drawSegment(p(44*k,-17),p(48*k,40),2*r,tint(0xFFE698,a));
            for(float y:{-14.f,44.f})dot(d,p(k*(y<0?54.f:61.f),y),3*r,0xFFF7BC,a);
        }
        quad(d,p(0,50),p(24,6),p(0,-37),p(-24,6),tint(0xF7A939,a));
        quad(d,p(0,37),p(14,6),p(0,-19),p(-14,6),tint(0xFFF9CD,a));
        star(d,p(0,6),23*pulse,0xFFFFFF,a);
        for(int i=0;i<3;++i)
            arc(d,center,(87+12*i)*r,(102+8*i)*r,-.97f,.97f,2.3f-i*.4f,0xFFE494,a*(.95f-.23f*i));
    }
    for(int i=0;i<12;++i){
        V p=center+dir(i*2.4f+t*.6f)*((glass?117.f:84.f)+i%4*8)*r;
        star(d,p,3+5*std::abs(std::sin(t*7+i)),0xFFFFD4,a);
    }
}
inline void rest(D* d,V c,float t,bool brew){
    float a=smooth(t/.12f)*fade(t,.60f,.92f);
    if(a<=0)return;
    const unsigned color=brew?0x91FFB6:0xFFC24A;
    V base=c+V(0,-83);
    for(int j=0;j<2;++j){
        float r=87+18*std::sin(t*5+j*2.f);
        arc(d,base,r,16,0,2*pi,2,color,a*.7f,48);
        arc(d,base,r+3,17,t*8+j*pi,t*8+j*pi+1.3f,2,0xFFFECD,a,14);
    }
    if(brew){
        float pour=smooth(t/.23f)*fade(t,.37f,.55f);
        for(float side:{-1.f,1.f}){
            V bottlePos=c+V(side*(80-14*pour),31+20*pour);
            unsigned liquid=side<0?0x61EDD0:0xDB91FF;
            float angle=side*2.03f*pour;
            if(pour>.6f){
                V lip=bottlePos+dir(angle+pi*.5f)*24;
                V last=lip;
                for(int i=1;i<=14;++i){
                    float q=i/14.f;V v=mix(lip,c+V(0,-9),q)+V(0,12*q*(1-q));
                    d->drawSegment(last,v,2.7f,tint(liquid,a*pour));last=v;
                }
            }
            bottle(d,bottlePos,angle,.83f,liquid,a);
        }
        glow(d,c+V(0,-10),66,0x8CFFD2,pour);
    }else{
        for(int j=-2;j<=2;++j){
            float h=(48.f+16*std::sin(j+12*t))*a;
            V root=base+V(j*28.f,7);
            V tip=root+V(10*std::sin(15*t+j),h+13);
            d->drawTriangle(root-V(16,0),root+V(16,0),tip,tint(0xFF721D,a*.74f));
            d->drawTriangle(root-V(8,0),root+V(8,0),mix(root,tip,.7f),tint(0xFFE76C,a));
        }
        glow(d,base+V(0,28),92,0xFF9C2F,.95f*a);
    }
    for(int i=0;i<22;++i){
        float u=std::fmod(t*1.12f+i*.113f,1.f);
        float x=std::sin(i*35.f+t*3)*93;
        V at=base+V(x,168*u);float f=std::sin(pi*u)*a;
        if(brew)arc(d,at,3+i%5,3+i%5,0,2*pi,1.4f,color,f,12);
        else d->drawSegment(at,at+V(3,9)*f,1.8f,tint(color,f));
    }
    for(int j:{-1,1}){
        float start=brew?.38f:.17f;
        float u=smooth((t-start-(j+1)*.036f)/(brew?.38f:.53f));
        float f=a*smooth((t-start)/.15f);
        V p=c+V(j*(23+53*u),-22+97*u),x=dir(-j*.34f)*20,y=dir(pi*.5f-j*.34f)*29;
        auto card=[&](float k,unsigned col){
            quad(d,p-(x+y)*k,p+(x-y)*k,p+(x+y)*k,p+(y-x)*k,tint(col,f));
        };
        card(1.08f,0x302722);card(1,color);card(.86f,brew?0x214B4D:0x743924);
        card(.74f,color);card(.67f,brew?0x214B4D:0x743924);
        star(d,p,12,color,f);star(d,p+y+x,8,0xFFFFE1,f);
    }
}
}
#include "AdvancedEffects.hpp"
namespace rolefx {
inline void draw(D* d,const ember::Impact& hit,V src,V dst,float seconds){
    auto m=hit.motion;
    d->clear();
    switch(m){
    case M::Greatsword:sword(d,src,dst,seconds);break;
    case M::Flask:flask(d,src,dst,seconds);break;
    case M::Bulwark:case M::Bubble:defense(d,src,seconds,m==M::Bubble);break;
    case M::Forge:case M::Brew:rest(d,src,seconds,m==M::Brew);break;
    default:
        if(hit.advanced()){
            if(m>=M::Mist || m==M::FeintDart)alchemy(d,hit,src,dst,seconds);
            else steel(d,hit,src,dst,seconds);
        }
        break;
    }
}
inline void play(cocos2d::Node* layer,V src,V dst,const ember::Impact &hit,float speed,
                 std::function<void()> onContact){
    using namespace cocos2d;
    signature(layer,hit,speed);
    auto *root=Node::create();
    layer->addChild(root,1,hit.targetedMotion()?900+hit.target:1000+hit.caster);
    auto *brush=D::create();
    brush->setBlendFunc(BlendFunc::ALPHA_NON_PREMULTIPLIED);
    root->addChild(brush);
    auto motion=hit.motion;
    draw(brush,hit,src,dst,0);
    brush->runAction(ActionFloat::create(.93f*speed,0,.93f,[=](float t){draw(brush,hit,src,dst,t);}));
    if(hit.targetedMotion()){
        root->runAction(Sequence::create(DelayTime::create(contact(motion)*speed),
            CallFunc::create([=]{
                // Keep the projectile alive while the separate damage label rises.
                combatfx::show(root,dst,hit,speed);
                onContact();
            }),nullptr));
    }
    root->runAction(Sequence::create(DelayTime::create(.96f*speed),RemoveSelf::create(),nullptr));
}
} // namespace rolefx
