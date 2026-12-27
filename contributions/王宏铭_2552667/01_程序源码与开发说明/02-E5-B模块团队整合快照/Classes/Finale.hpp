#pragma once
#include "RoleEffects.hpp"
#include "2d/CCAutoPolygon.h"

// All coordinates use the same 1280 x 800 design space as the combat scene.
// There is no video decoder: live sprites, atlas geometry and a fixed timeline
// allow either player to skip without changing the campaign or the other client.
namespace epilogue {
using namespace cocos2d;
using rolefx::V;
using rolefx::D;
using rolefx::glow;
using rolefx::star;
using rolefx::dot;
using rolefx::dir;
using rolefx::mix;
using rolefx::arc;
using rolefx::tint;
using rolefx::sat;
using rolefx::smooth;
using rolefx::pi;
inline float ramp(float t,float start,float end){return smooth((t-start)/(end-start));}
inline float rand01(unsigned x){
    x+=271828u;x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
    return (x&65535)/65535.f;
}
inline GLubyte opacity(float a){return GLubyte(255*sat(a)+.5f);}

class Film final:public Node {
    struct Plate { Sprite *sprite; V local,velocity;float spin,delay; };
    std::vector<Plate> plates;
    Node *forge=nullptr,*breach=nullptr,*vista=nullptr,*seal=nullptr;
    Sprite *furnace=nullptr,*mountains=nullptr,*boss=nullptr;
    D *air=nullptr,*light=nullptr,*matte=nullptr,*ornament=nullptr;
    Label *skip=nullptr;
    static constexpr float burst=2.12f;
    static constexpr unsigned amber=0xFFAF40,cream=0xFFF1AF;
    
    static Node *group(Node *parent,int order){
        auto *p=Node::create();parent->addChild(p,order);return p;
    }
    static D* ink(Node* parent,int order){
        auto *p=D::create();parent->addChild(p,order);
        p->setBlendFunc(BlendFunc::ALPHA_NON_PREMULTIPLIED);return p;
    }
    static Label *line(Node *parent,const std::string& words,const char *face,float size,V pos,Color3B color,int z=1){
        auto *label=createSharpLabel(words,face,size,Size(790,size*1.75f),TextHAlignment::CENTER,TextVAlignment::CENTER);
        label->setPosition(pos);label->setColor(color);parent->addChild(label,z);return label;
    }
    // Each cell is clipped against its neighbours' perpendicular bisectors.
    // Vertices sample the original furnace sprite, so the plates fit at release.
    void fracture(){
        std::vector<V> sites;
        for(int row=0;row<6;++row)for(int col=0;col<6;++col){
            int i=row*6+col;
            sites.push_back({(col+.12f+.76f*rand01(i))*76-228,(row+.12f+.76f*rand01(i+47))*77-231});
        }
        for(int i=0;i<int(sites.size());++i){
            V p=sites[i];
            std::vector<V> poly={{-227.5f,-230.5f},{227.5f,-230.5f},{227.5f,230.5f},{-227.5f,230.5f}};
            for(V other:sites){
                V normal=other-p,mid=(p+other)*.5f;
                if(normal.lengthSquared()<.01f)continue;
                std::vector<V> clipped;
                auto last=poly.back();float prev=(last-mid).dot(normal);
                for(V next:poly){
                    float side=(next-mid).dot(normal);
                    if((side>0)!=(prev>0))clipped.push_back(mix(last,next,prev/(prev-side)));
                    if(side<=0)clipped.push_back(next);
                    last=next;prev=side;
                }
                poly.swap(clipped);
            }
            std::vector<V3F_C4B_T2F> verts;
            std::vector<unsigned short> indices;
            for(V v:poly){
                V3F_C4B_T2F vertex{};
                vertex.vertices=Vec3(v.x-p.x,v.y-p.y,0);
                vertex.colors=Color4B::WHITE;
                vertex.texCoords=Tex2F((254.5f+v.x)/1024,(1267.5f-v.y)/1536);
                verts.push_back(vertex);
            }
            for(unsigned short k=2;k<verts.size();++k)indices.insert(indices.end(),{0,(unsigned short)(k-1),k});
            TrianglesCommand::Triangles triangles{};
            triangles.verts=verts.data();triangles.indices=indices.data();
            triangles.vertCount=int(verts.size());triangles.indexCount=int(indices.size());
            PolygonInfo info;info.setRect(Rect(0,0,455,461));info.setFilename("assets/characters.png");
            info.setTriangles(triangles);
            auto* piece=Sprite::create(info);piece->setAnchorPoint(V::ZERO);
            breach->addChild(piece);
            V direction=p.getNormalized();
            V velocity=direction*(160+260*rand01(i+110))+V(0,115+rand01(i+87)*120);
            plates.push_back({piece,p,velocity,rand01(i+130)*480-240,rand01(i+141)*.082f});
        }
    }
    void traveler(int role,float x,float y,float h){
        auto crop=ember::View::actorCrop(role);
        auto *sprite=Sprite::create("assets/characters.png",Rect(crop[0]*.1024f,crop[1]*.1536f,crop[2]*.1024f,crop[3]*.1536f));
        sprite->setAnchorPoint(V(.5f,0));sprite->setPosition(x,y);sprite->setScale(h/sprite->getContentSize().height);
        sprite->setFlippedX(true);sprite->setColor(Color3B(208,192,179));vista->addChild(sprite,4);
        auto *shadow=ink(vista,3);shadow->drawSolidCircle({x,y},h*.41f,0,28,1,.12f,tint(0x12182D,.63f));
    }
    void build(int first,int second){
        auto *base=LayerColor::create(Color4B(9,10,19,255),1280,800);addChild(base,-1);
        forge=group(this,0);
        furnace=Sprite::create("assets/scenes.png",Rect(891,592,880,291));
        forge->addChild(furnace);furnace->setPosition(640,400);
        // Keep the furnace door behind the core and outside the frame edges.
        breach=group(forge,2);
        boss=Sprite::create("assets/characters.png",Rect(27,1037,455,461));breach->addChild(boss,2);
        fracture();
        vista=group(this,1);vista->setCascadeOpacityEnabled(true);
        mountains=Sprite::create("assets/menu-background.png");
        mountains->setPosition(640,361);mountains->setScale(1280.f/mountains->getContentSize().width);vista->addChild(mountains);
        if(second>=0){traveler(first,1068,205,72);traveler(second,1151,156,85);}
        else traveler(first,1151,156,92);
        air=ink(this,3);light=ink(this,4);light->setBlendFunc(BlendFunc::ADDITIVE);
        seal=group(this,5);seal->setCascadeOpacityEnabled(true);
        ornament=ink(seal,0);
        for(float j:{-1.f,1.f}){
            rolefx::glint(ornament,{j*159,113},{1,0},75,1.3f,amber,1);
            star(ornament,{j*82,113},5,cream,1);
            rolefx::glint(ornament,{j*111,-67},{1,0},101,1.2f,amber,.84f);
        }
        star(ornament,{0,-67},10,cream,1);
        line(seal,"远 征 完 成","Microsoft YaHei",20,{0,114},{255,218,140});
        line(seal,"余烬重燃","KaiTi",112,{3,12},{15,21,39});
        line(seal,"余烬重燃","KaiTi",112,{0,16},{255,236,176},2);
        line(seal,"熔炉心熄灭，雾林重见天光。","Microsoft YaHei",24,{0,-115},{255,245,216});
        matte=ink(this,8);
        skip=line(this,"跳过    [ 空格 ]","Microsoft YaHei",16,{1182,29},{224,219,200},9);
    }
    static V flight(float t){
        float u=ramp(t,3.15f,5.55f);
        V a=mix({640,406},{1093,618},u);
        return a+V(-270*std::sin(2*pi*u),-198*std::sin(pi*u)+68*std::sin(3*pi*u));
    }
    void collapse(float t){
        float zoom=ramp(t,0,2.25f),crack=ramp(t,.52f,burst);
        float delta=std::max(0.f,t-burst),after=1-ramp(delta,.28f,1.37f);
        float pulse=.5f+.5f*std::cos(13*t+5*t*t);
        float shake=crack*(1.1f+3.5f*crack)*after;
        V heart=V(640,406)+V(std::sin(t*85),std::cos(t*102))*shake;
        furnace->setScale(2.96f+.32f*zoom);
        furnace->setPosition(350+40*zoom,383);
        float forgeLight=(1-.66f*zoom)*(1-ramp(delta,0,1.28f));
        furnace->setColor({opacity(.89f*forgeLight),opacity(.66f*forgeLight),opacity(.72f*forgeLight)});
        furnace->setOpacity(opacity(1-ramp(delta,.55f,1.4f)));
        breach->setPosition(heart);breach->setScale(.78f+.28f*zoom);
        boss->setVisible(t<burst);
        for(auto &p:plates){
            float f=std::max(0.f,delta-p.delay);
            p.sprite->setVisible(t>=burst && f<1.35f);
            if(t<burst)continue;
            p.sprite->setPosition(p.local+p.velocity*f-V(0,595*f*f));
            p.sprite->setRotation3D({f*p.spin*.69f,f*p.spin*.48f,f*p.spin});
            p.sprite->setOpacity(opacity(1-ramp(f,.61f,1.24f)));
            auto k=opacity(1-.86f*ramp(f,.06f,.96f));p.sprite->setColor({k,k,k});
        }
        if(t<burst){
            float swell=.42f+.5f*crack+.28f*pulse;
            glow(light,heart,82+61*swell,0xFF8D26,swell);
            for(int i=0;i<9;++i){
                V e=dir(i*2*pi/9+.26f),n(-e.y,e.x);
                V last=heart;
                float progress=ramp(t,.42f+.12f*i,1.7f+.04f*i);
                for(int j=1;j<=7;++j){
                    V r=e*((i%3==0?29.f:23.f)*j)+n*(rand01(i*13+j)*35-17.5f);
                    V at=heart+r*(.78f+.28f*zoom);
                    float part=sat(progress*7-j+1);
                    if(part>0){
                        V end=mix(last,at,part);
                        air->drawSegment(last,end,3.6f,tint(0xFF4915,.88f));
                        air->drawSegment(last,end,1.6f,tint(cream));
                        light->drawSegment(last,end,6,tint(0xFF7622,.26f));
                        if(j==4)air->drawSegment(at,at+(e*17+n*29)*part,1,tint(cream,part));
                    }
                    last=at;
                }
            }
            for(int i=0;i<15;++i){
                V e=dir(i*2*pi/15+rand01(i)*.16f),n(-e.y,e.x);
                float strength=ramp(t,1.36f+.031f*i,burst);
                light->drawTriangle(heart,heart+e*600+n*(66*strength),heart+e*600-n*(54*strength),tint(amber,.29f*strength));
            }
            star(light,heart,45+110*crack*crack,0xFFDA6D,swell*.58f);
        }else{
            float ring=1-ramp(delta,0,.66f);
            for(float i:{0.f,1.f}){
                float r=70+delta*(794-i*126);
                arc(light,heart,r,r*.83f,0,2*pi,2+5*ring,amber,ring,64);
            }
            for(int i=0;i<109;++i){
                V e=dir(i*2.399963f);
                V v=e*(170+rand01(215+i)*512)+V(0,180);
                V p=heart+v*delta-V(0,359*delta*delta);
                float w=1+4*rand01(550+i);
                air->drawSegment(p,p-(v-V(0,718*delta))*.027f,w*.51f,tint(i%2?amber:cream,after));
                if(i%4==0)glow(light,p,w*4,0xFF6514,after*.6f);
            }
            glow(light,heart,256-160*ramp(delta,0,1),0xFD6518,after);
        }
    }
    void ember(float t){
        float span=ramp(t,2.12f,2.64f)*(1-ramp(t,5.52f,6.1f));
        auto p=flight(t);
        for(int i=0;i<55;++i){
            float k=i/55.f;
            V trail=flight(t-k*.56f);
            float s=(1-k)*span;
            if(t>3.19f){
                light->drawSegment(trail,flight(t-k*.56f-.011f),1.5f+6*s,tint(0xFC791F,s*.6f));
                dot(air,trail+V(std::sin(i*7.f)*k*47,k*54*std::cos(3*t+i*3.f)),3*s,cream,s);
            }
        }
        float size=span*(.96f+.09f*std::cos(15*t));
        glow(light,p,119*size,0xFF7A1B,.95f*span);
        if(size>0){
            for(int j=0;j<3;++j){
                auto r=size*(24-7*j);
                unsigned col=j==0?0xF46116:j==1?amber:cream;
                dot(air,p,r,col,span);
                auto tip=p+V((12*std::sin(t*10)+5)*size,r*2.6f);
                air->drawTriangle(p-V(r,0),tip,p+V(r,0),tint(col,span));
            }
            star(light,p,44*size,cream,span);
        }
    }
    void dawn(float t){
        float reveal=ramp(t,3.43f,4.93f),sun=ramp(t,5.3f,6.42f);
        vista->setOpacity(opacity(reveal));
        float zoom=1+.084f*(1-ramp(t,3.37f,8.55f));
        vista->setScale(zoom);vista->setPosition(1093*(1-zoom),618*(1-zoom));
        mountains->setColor({opacity(.54f+.46f*sun),opacity(.59f+.39f*sun),opacity(.79f+.18f*sun)});
        V tower(1093,618);
        float flash=ramp(t,5.36f,5.56f)*(1-ramp(t,5.59f,6.55f));
        glow(light,tower,160+250*flash,0xFF962D,sun*.73f+flash);
        star(light,tower,32*sun+105*flash,cream,sun+flash);
        rolefx::glint(light,tower,{1,0},300,2+6*flash,amber,flash);
        for(int i=0;i<7;++i){
            V q=V(172+i*53.f,-790);
            light->drawTriangle(tower,tower+q-V(790,0),tower+q-V(690,0),tint(0xFFCB78,.081f*sun));
        }
        float title=ramp(t,5.63f,6.52f);
        seal->setOpacity(opacity(title));seal->setPosition(525,418-26*(1-title));
        seal->setScale(.94f+.06f*ramp(t,5.63f,8.3f));
    }
public:
    static constexpr float duration=8.8f;
    static Film *make(int first,int second){
        auto* f=new Film();f->init();f->autorelease();f->build(first,second);f->frame(0);return f;
    }
    void frame(float t){
        air->clear();light->clear();matte->clear();
        forge->setVisible(t<3.55f);vista->setVisible(t>=3.42f);seal->setVisible(t>5.6f);
        if(t<3.55f)collapse(t);
        if(t>=3.42f)dawn(t);
        if(t>=burst && t<6.13f)ember(t);
        for(int i=0;i<96;++i){
            float speed=24+rand01(i+75)*87;
            float y=std::fmod(850*rand01(i+210)+speed*t,850.f)-25;
            float x=rand01(357+i)*1280+26*std::sin(i*23.f+t*1.9f);
            float a=(.42f+.36f*std::sin(i+t*2))*(1-.62f*ramp(t,2,4));
            V p(x,y);float size=1+rand01(i+770)*2.7f;
            air->drawSegment(p,p+V(1,speed*.046f),size*.51f,tint(i%2?cream:amber,a));
            if(i%5==0)glow(light,p,size*5,amber,a*.49f);
        }
        float flash=ramp(t,2.015f,burst)*(1-ramp(t,burst,2.38f));
        if(flash>0)matte->drawSolidRect({0,0},{1280,800},tint(0xFFE7B3,.88f*flash));
        float fade=1-ramp(t,0,.45f)+ramp(t,8.13f,duration);
        matte->drawSolidRect({0,0},{1280,800},tint(0x090B14,fade));
        matte->drawSolidRect({0,0},{1280,57},tint(0x080910));
        matte->drawSolidRect({0,743},{1280,800},tint(0x080910));
        skip->setOpacity(opacity(.84f*ramp(t,.3f,.85f)*(1-ramp(t,6.77f,7.3f))));
    }
};
} // namespace epilogue
