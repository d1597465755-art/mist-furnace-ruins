#pragma once
// Included from RoleEffects.hpp after the shared drawing primitives.
namespace rolefx {
inline float contact(M m){
    switch(m){
    case M::Riposte:case M::FeintBlade:case M::FeintDart:return .18f;
    case M::Bash:case M::Edge:case M::Lance:return .27f;
    case M::Turn:case M::Sweep:return .32f;
    case M::Shatter:case M::Pierce:case M::Detonate:case M::Dual:return .39f;
    case M::Mist:case M::Ward:case M::Spores:case M::Catalyst:case M::Flask:return .36f;
    default:return .295f;
    }
}
inline void glint(D* d,V p,V e,float length,float width,unsigned color,float alpha){
    V n(-e.y,e.x);
    for(int i=0;i<2;++i){
        float w=i?width*.29f:width;
        quad(d,p-e*length,p+n*w,p+e*length,p-n*w,tint(i?0xFFFFE8:color,alpha));
    }
}
inline void crest(D* d,V p,float size,float angle,unsigned col,float a){
    V x=dir(angle)*size,y=dir(angle+pi/2)*size;
    for(float k:{1.f,.84f,.64f}){
        unsigned tone=k==1?0x241D2B:k>.8f?col:0x243F55;
        for(float sign:{-1.f,1.f}){
            V side=x*(k*sign);
            quad(d,p+y*k,p+(side*.85f+y*(k*.68f)),p+side*.69f-y*(k*.37f),p-y*k,tint(tone,a));
        }
    }
    glint(d,p,y/size,.58f*size,.14f*size,col,a);
    glint(d,p,x/size,.39f*size,.09f*size,col,a);
}
inline void shock(D* d,V p,float u,unsigned color,float power){
    float a=fade(u,.1f,1),r=18+power*(2*u-u*u);
    glow(d,p,r*.91f,color,a*.82f);
    for(int i=0;i<7;++i){
        float start=i*pi*2/7+u*.47f;
        arc(d,p,r,r*.78f,start,start+.59f,1+3*a,color,a,10);
        arc(d,p,r*.88f,r*.69f,start,start+.3f,1.4f,0xFFF8D9,a*.9f,8);
    }
    star(d,p,75*fade(u,0,.4f),0xFFFCEC,a);
}
inline void steel(D* d,const ember::Impact& hit,V origin,V dst,float t){
    M m=hit.motion;
    float c=contact(m),u=sat(t/c),q=sat((t-c)/.48f),a=fade(q,.16f,1);
    V src=origin+V(53,2),v=dst-src;v.normalize();V n(-v.y,v.x);
    unsigned gold=0xFFBF48,ice=0x5DDCFF,red=0xFF5729;
    bool heavy=m==M::Shatter || m==M::Pierce;
    if(m==M::Bash || m==M::Edge || m==M::Shatter){
        bool split=m==M::Shatter;
        float launch=smooth((u-.27f)/.73f);
        V p=mix(src,dst,launch);
        unsigned col=split?0xFF8B32:ice;
        if(t<c){
            if(split){
                if(hit.strength>0)crest(d,src,60+8*std::sin(u*pi),0,col,fade(u,.23f,.48f));
                // The visible shards equal the shield spent. An uncharged strike has no shards.
                for(int i=0;i<hit.strength;++i){
                    float b=2*pi*i/hit.strength;
                    V z=p+dir(b+u*2)*(35+48*std::sin(u*pi))*(1-launch);
                    V side=dir(b+u*2+pi/2);
                    d->drawSegment(z-v*(12+80*launch),z,2,tint(gold,.55f));
                    quad(d,z-v*19,z+side*10,z+v*26,z-side*10,tint(0x993D28,1));
                    d->drawTriangle(z-v*18,z+side*9,z+v*24,tint(0xFFE788,1));
                }
                glow(d,p,45+5*hit.strength,red,1);
                glint(d,p,v,29+26*launch,9+hit.strength,gold,1);
            }else{
                for(int j=3;j>0;--j){
                    auto z=mix(src,dst,std::max(0.f,launch-j*.067f));
                    arc(d,z,35,65,-1.26f,1.26f,4,ice,.7f-j*.14f);
                }
                crest(d,p,48+(m==M::Bash?hit.strength*2.f:4.f),-.21f*launch,ice,1);
                if(m==M::Edge)glint(d,p+v*41,v,60,11,gold,1);
            }
        }else{
            shock(d,dst,q,col,split?75+hit.strength*13.f:85);
            if(split)for(int i=0;i<hit.strength;++i){
                V e=dir(i*2*pi/hit.strength+.37f);
                glint(d,dst+e*(42+q*103)-V(0,56*q*q),e,24*a,8*a,gold,a);
            }
            if(m==M::Edge)crest(d,src+V(-8,8+q*26),40,0,ice,a);
        }
    }else if(m==M::Pierce){
        V axis=dir(-.56f);
        float rush=smooth((u-.54f)/.46f);
        V h=mix(src+V(0,100*u),dst,rush);
        if(t<c){
            for(int j=0;j<3;++j){
                float r=105-65*u+j*9.f;
                band(d,dst,r,j*2.09f+u*3,1.6f,6,ice,.8f*u);
            }
            star(d,src+V(0,77),56*std::sin(pi*u),0xFFFFC1,1);
            V e=dir(.94f-1.5f*rush);
            glint(d,h,e,115,21,0xFFC14E,1);
            glint(d,h-e*69,dir(.94f-1.5f*rush+pi/2),32,9,ice,1);
        }else{
            // A single continuous beam crosses the guard without shattering it.
            float f=fade(q,.1f,.7f);
            glint(d,dst,axis,235,30*f,ice,f);
            glint(d,dst,axis,196,13*f,0xFFFF8A,f);
            for(int j:{-1,1})glint(d,dst+V(.53f,.85f)*(j*(20+q*64)),axis,137,4*f,ice,f);
            shock(d,dst,q,ice,114);
        }
    }else if(m==M::Sweep || m==M::Turn){
        bool turn=m==M::Turn;
        float launch=smooth((u-.28f)/.72f);
        if(t<c){
            float angle=2.15f-4.4f*u;
            V h=src+dir(angle)*59;
            glint(d,h,dir(angle),95,15,gold,1);
            band(d,src,117,angle,u*4.1f,29,gold,1);
            if(turn)band(d,origin,128,angle+pi,3.7f,12,ice,1);
        }
        V center=mix(src,dst,launch)-V(135,0)+V(63*q,0);
        float f=smooth((u-.27f)/.21f)*fade(q,.07f,.6f);
        for(int i=0;i<3;++i){
            float r=150-i*17.f;
            band(d,center,r,-1.15f+.04f*i,2.36f,36-i*7.f,i==0?red:i==1?gold:0xFFFDE0,f);
        }
        if(t>=c){
            glint(d,dst,dir(turn?.63f:-.27f),turn?115:164,15*a,gold,a);
            if(!turn)shock(d,dst,q,red,121);
            if(turn && hit.strength)star(d,origin+V(-48,67+q*32),26*a,ice,a);
        }
    }else{
        bool fake=m==M::FeintBlade;
        V p=mix(src,dst,u*u);
        if(t<c){
            if(fake)glint(d,mix(src,dst,sat(u*1.6f))+n*38,v,68,4,ice,1-u);
            glint(d,p,v,64,8,gold,1);
        }else glint(d,dst,dir(fake?-.7f:.31f),98,9*a,gold,a);
    }
    if(t>=c && (heavy || m==M::Sweep || m==M::Bash))spray(d,dst,t-c,false);
}
inline void alchemy(D* d,const ember::Impact& hit,V origin,V dst,float t){
    M m=hit.motion;
    V src=origin+V(58,15),e=dst-src;e.normalize();V n(-e.y,e.x);
    float c=contact(m),u=sat(t/c),q=sat((t-c)/.49f),a=fade(q,.13f,1);
    constexpr unsigned lime=0xC2FF38,teal=0x48FFE0,purple=0xC676FF;
    if(m==M::Detonate || m==M::Catalyst || m==M::Dual){
        bool twin=m==M::Dual,burst=m==M::Detonate;
        unsigned col=twin?teal:burst?0xFC57B2:lime;
        if(t<c){
            if(twin){
                for(int j:{-1,1}){
                    V p=mix(src,dst,u)+V(0,j*91*std::sin(u*pi*2));
                    for(int i=0;i<15;++i){
                        float w=u-i*.014f;if(w<=0)break;
                        V z=mix(src,dst,w)+V(0,j*91*std::sin(w*pi*2));
                        dot(d,z,7-i*.34f,j<0?purple:teal,1-i/16.f);
                    }
                    bottle(d,p,j*(.5f-u*5),.81f,j<0?purple:teal,1);
                }
            }else{
                V p=mix(src,dst,smooth(u));
                glint(d,p,e,43,9,col,1);
                for(int i=0;i<3;++i)
                    band(d,dst,119-72*u,i*2*pi/3+u*4,1.67f,9,col,u);
            }
            for(int i=0;i<hit.strength;++i){
                V z=dst+dir(i*2*pi/hit.strength+u*4)*(128-113*u);
                glow(d,z,22,lime,.87f);dot(d,z,9,0x315540);dot(d,z,6,lime);dot(d,z+V(-2,2),2,0xFFFFFF);
            }
        }else{
            shock(d,dst,q,col,burst?157:123);
            if(burst){
                for(int j=0;j<12;++j){
                    V v=dir(j*pi/6+.42f);
                    glint(d,dst+v*(45+107*q),v,(j%2?40:72)*a,11*a,j%2?lime:col,a);
                }
                spray(d,dst,t-c,true);
            }else if(twin){
                for(int j:{-1,1}){
                    float start=5*q+(j<0?pi:0);
                    band(d,dst,84+47*q,start,2.97f,25,j<0?purple:teal,a);
                    glint(d,dst,dir(j*.96f),133,13*a,j<0?purple:teal,a);
                }
            }else{
                for(int i=0;i<hit.strength;++i)for(int j:{-1,1}){
                    V p=dst+dir(i*2*pi/hit.strength+j*.22f*smooth(q*4)+q)*(45+q*90);
                    dot(d,p,10,0x274449,a);dot(d,p,7,j<0?teal:lime,a);
                    star(d,p,13,0xFFFFFF,a);
                }
            }
        }
    }else if(m==M::Spores){
        for(int i=0;i<9;++i){
            float w=sat((t-.012f*i)/(c-.012f*i+.011f*i));
            V top=dst+V((i-4)*22.f,187+(i%3)*17.f);
            V end=dst+V((i-4)*17.f,13*std::sin(i*4.f));
            V p=w<.45f?mix(src,top,w/.45f):mix(top,end,(w-.45f)/.55f);
            if(w<1){
                d->drawSegment(p,p+V(-8,33),2,tint(lime,.72f));
                dot(d,p,9,0x246254);dot(d,p,6,i%2?lime:teal);
                dot(d,p+V(-2,2),2,0xFFFFFF);
            }else{
                V z=end+V(0,q*47);dot(d,z,21+q*16,lime,.24f*a);
                arc(d,z,16+q*9,16+q*9,0,2*pi,1.3f,teal,a,18);
            }
        }
        if(t>=c)shock(d,dst,q,lime,93);
    }else if(m==M::Mist || m==M::Ward){
        if(m==M::Ward){
            arc(d,origin,102,102,-1.24f,1.24f,4,teal,a);
            band(d,origin,100,-1.21f,2.45f,23,teal,a*.56f);
        }
        for(int i=0;i<27;++i){
            float w=sat(u-i*.018f+q*1.4f);
            V p=mix(src,dst,w)+V((13+q*63)*std::sin(5*i+t*3.f),std::cos(i*3.7f+t*4)*(13+50*w)+q*50);
            float r=(12+i%5*4)*a;
            dot(d,p,r,i%3?0x6DDA65:teal,.18f*a);
            dot(d,p,r*.21f,lime,a);
        }
    }else{
        bool lance=m==M::Lance,sample=m==M::Sample,extract=m==M::Distill;
        if(t<c){
            V p=mix(src,dst,u*u);
            for(int j:{-1,1}){
                V v=p+n*(j*22*std::sin(u*pi));
                glint(d,v,e,43,4,teal,.77f);
            }
            if(extract){
                for(int j=0;j<hit.poisonSpent;++j)
                    dot(d,dst+dir(j*2*pi/hit.poisonSpent+t*10)*(97-88*u),8,lime);
            }
            glint(d,p,e,lance?98:50,lance?12:7,lance?purple:teal,1);
            d->drawSegment(p-e*34,p+e*11,3,tint(lime));
            glint(d,p-e*38,n,14,3,0xEFFFFF,1);
        }else{
            if(lance){
                glint(d,dst,e,132,9*a,purple,a);
                if(hit.poison>0)spray(d,dst,t-c,true);
            }else if(extract || (sample && hit.strength)){
                V p=mix(dst,src,smooth(q))+V(0,91*std::sin(q*pi));
                glow(d,p,44,lime,a);bottle(d,p,-.35f,.73f,lime,a);
                shock(d,dst,q,teal,58+hit.poisonSpent*17.f);
            }else glint(d,dst,dir(-.34f),95,7*a,teal,a);
        }
    }
}
inline void signature(cocos2d::Node* layer,const ember::Impact &hit,float speed){
    using namespace cocos2d;
    if(hit.title.empty())return;
    // One title at a time, even if a second card is played during the first hit.
    if(auto* old=layer->getChildByTag(1510))old->removeFromParent();
    auto* panel=Node::create();layer->addChild(panel,3,1510);panel->setPosition(640,680);
    bool arcane=hit.motion>=M::Mist;
    unsigned col=arcane?0x79FFCE:0xFFCB67;
    auto* d=D::create();panel->addChild(d);
    d->setBlendFunc(BlendFunc::ALPHA_NON_PREMULTIPLIED);
    quad(d,{-117,-23},{-93,23},{117,23},{93,-23},tint(0x101921,.91f));
    for(int j:{-1,1}){
        glint(d,{j*71.f,j*23.f},{1,0},78,1.8f,col,1);
        star(d,{j*119.f,0},8,col,1);
    }
    auto* title=createSharpLabel(hit.title,"Microsoft YaHei",24,Size(210,46),TextHAlignment::CENTER,TextVAlignment::CENTER);
    title->setColor(arcane?Color3B(181,255,217):Color3B(255,228,152));
    panel->addChild(title,1);panel->setCascadeOpacityEnabled(true);
    panel->setScale(.78f);
    panel->runAction(Sequence::create(EaseBackOut::create(ScaleTo::create(.16f*speed,1)),DelayTime::create(.44f*speed),
        FadeOut::create(.22f*speed),RemoveSelf::create(),nullptr));
}
} // namespace rolefx
