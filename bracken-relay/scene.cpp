#include "scene.hpp"
#include "blast-shaders.hpp"
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include "../bitgui/src/gl.hpp"
#include <bitgui/canvas.hpp>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace {
constexpr float tau = 6.283185307f;
constexpr float depthSpan = 70.f;

struct V { float x, y, z; };
V operator+(V a,V b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
V operator-(V a,V b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
V operator*(V a,float k) { return {a.x*k,a.y*k,a.z*k}; }
V cross(V a,V b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
float dot(V a,V b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
V normal(V v) { float n=std::sqrt(dot(v,v)); return n>0 ? v*(1/n) : V{0,1,0}; }
V project(V p) {
    float depth=-sy*p.x+cy*p.z;
    Pixel at=chartAt({p.x,p.z},p.y,{});
    return {at.x,at.y,(depth*cp-p.y*sp)/depthSpan};
}
using Color=bitgui::Color;
const Color paper{1,1,1}, ink{0,0,0};
// A material is the minimum light angle that leaves a white cut in a black face.
constexpr float white=-2, black=2, wool=.71f, stone=.78f, skin=.45f;
struct Vertex { V position; Color color; };
struct Mesh {
    V origin{}; float sine=0, cosine=1;
    std::vector<Vertex> vertices;
    void pose(V p={},float angle=0) { origin=p; sine=std::sin(angle); cosine=std::cos(angle); }
    V world(V p) const { return origin+V{cosine*p.x+sine*p.z,p.y,-sine*p.x+cosine*p.z}; }
    void vertex(V p,Color color) {
        vertices.push_back({{2*p.x/chartWidth-1,1-2*p.y/chartHeight,p.z},color});
    }
    void edge(V a,V b,float width) {
        V u=project(world(a)), v=project(world(b));
        float dx=v.x-u.x,dy=v.y-u.y,len=std::hypot(dx,dy);
        if(len<.45f) return;
        V offset{-dy*width/len,dx*width/len,0};
        u.z-=.00025f; v.z-=.00025f;
        vertex(u-offset,paper); vertex(u+offset,paper); vertex(v+offset*.43f,paper);
        vertex(u-offset,paper); vertex(v+offset*.43f,paper); vertex(v-offset*.45f,paper);
    }
    void chippedEdge(V a,V b,float width) {
        V d=b-a;
        edge(a,a+d*.27f,width*.75f);
        edge(a+d*.32f,a+d*.84f,width);
        edge(a+d*.90f,b,width*.56f);
    }
    void tri(V a,V b,V c,float threshold) {
        a=world(a); b=world(b); c=world(c);
        float light=dot(normal(cross(b-a,c-a)),{-.74f,.60f,-.30f});
        Color fill=light>threshold?paper:ink;
        for(V v:{a,b,c}) {
            vertex(project(v),fill);
        }
    }
    void quad(V a,V b,V c,V d,float material) {
        tri(a,b,c,material); tri(a,c,d,material);
    }
    // A tapered polygon between two joints, also used for branches and splinters.
    void stroke(V a,V b,float root,float tip,float material,int sides=6,float flatten=1) {
        V axis=normal(b-a);
        V across=normal(cross(axis,std::abs(axis.y)>.9f?V{0,0,1}:V{0,1,0}));
        V deep=cross(across,axis)*flatten;
        V prev=across, nearEdge=across, farEdge=across;
        V u=project(world(a)), v=project(world(b));
        float nx=u.y-v.y, ny=v.x-u.x;
        if(nx+ny>0) { nx=-nx; ny=-ny; }
        float low=1e20f,high=-1e20f;
        for(int i=1;i<=sides;i++) {
            float angle=tau*i/sides;
            V next=across*std::cos(angle)+deep*std::sin(angle);
            quad(a+prev*root,b+prev*tip,b+next*tip,a+next*root,material);
            tri(b,b+next*tip,b+prev*tip,material);
            tri(a,a+prev*root,a+next*root,material);
            V corner=project(world(a+next));
            float support=(corner.x-u.x)*nx+(corner.y-u.y)*ny;
            if(support>high) { high=support; nearEdge=next; }
            if(support<low) { low=support; farEdge=next; }
            prev=next;
        }
        // Catch just one profile edge and a short return. The dark volume still occludes back edges.
        if(material!=white && material!=black) {
            V u1=a+nearEdge*root,v1=b+nearEdge*tip;
            V u2=a+farEdge*root,v2=b+farEdge*tip;
            float width=std::clamp(root*6.6f,.68f,1.42f);
            edge(u1+(v1-u1)*.025f,v1,width);
            if(root>.065f) edge(u2+(v2-u2)*.52f,v2,width*.85f);
        }
    }
    void box(V p,float w,float h,float d,float material) {
        V a=p+V{-w/2,0,-d/2}, b=p+V{w/2,0,-d/2}, c=p+V{w/2,0,d/2}, e=p+V{-w/2,0,d/2};
        V up{0,h,0};
        quad(a,a+up,b+up,b,material); quad(b,b+up,c+up,c,material);
        quad(c,c+up,e+up,e,material); quad(e,e+up,a+up,a,material);
        quad(a+up,e+up,c+up,b+up,material);
    }
    void mark(Point a,Point b,float width,float y) {
        float dx=b.x-a.x,dz=b.z-a.z,len=std::hypot(dx,dz);
        if(len==0) return;
        V off{-dz/len*width*.5f,0,dx/len*width*.5f}, u{a.x,y,a.z},v{b.x,y,b.z};
        quad(u-off,u+off,v+off*.45f,v-off*.65f,white);
    }
};
struct Random {
    uint32_t state=37857;
    float between(float a,float b) {
        state=1664525u*state+1013904223u;
        return a+(b-a)*((state>>8)/16777216.f);
    }
};

void tree(Mesh& m,float size,Random& rng) {
    // Uneven bends and forked, tapering limbs leave gaps of real sky between the marks.
    float lean=rng.between(-.50f,.72f);
    V base{}, knee{lean*.18f-.10f,.85f,.04f},fork{lean*.54f,1.88f,0},top{lean+.21f,2.95f,-.08f};
    top.y+=rng.between(-.35f,.48f);
    auto twig=[&](V a,V b,float start,float end) {
        m.stroke(a*size,b*size,start*size,end*size,.43f,5);
    };
    twig(base,knee,.18f,.12f); twig(knee,fork,.125f,.075f); twig(fork,top,.074f,.014f);
    twig(top,top+V{.28f,.25f,.06f},.023f,.002f);
    for(int i=0;i<6;i++) {
        float f=(i+rng.between(.10f,.85f))/6.f;
        V a=knee+(top-knee)*f;
        float side=i%2==0?1.f:-1.f;
        V elbow=a+V{side*rng.between(.33f,.92f),rng.between(.14f,.38f),rng.between(-.42f,.42f)};
        V tip=elbow+V{side*rng.between(.24f,.62f),rng.between(-.14f,.10f),.08f};
        twig(a,elbow,.045f,.031f); twig(elbow,tip,.031f,.005f);
        twig(elbow,elbow+V{side*.14f,.23f,-.1f},.025f,.003f);
    }
    for(int i=0;i<3;i++) {
        float a=rng.between(0,tau);
        twig({0,.19f,0},{.46f*std::cos(a),.02f,.46f*std::sin(a)},.072f,.009f);
    }
}
void boulder(Mesh& m,float size,Random& rng) {
    constexpr int sides=9;
    std::array<V,sides> foot,ridge;
    for(int i=0;i<sides;i++) {
        float a=tau*i/sides,r=size*rng.between(.86f,1.08f);
        foot[i]={r*std::cos(a),.02f,.77f*r*std::sin(a)};
        float inset=rng.between(.53f,.78f);
        ridge[i]=foot[i]*inset+V{-.12f*size,size*rng.between(.43f,.64f),.03f};
    }
    V peak{-.19f*size,.68f*size,0};
    for(int i=0;i<sides;i++) {
        int j=(i+1)%sides;
        m.quad(foot[i],ridge[i],ridge[j],foot[j],stone);
        m.tri(ridge[i],peak,ridge[j],.58f);
        if(i%3==0) m.chippedEdge(foot[i],foot[j],.88f);
        if(i%2==1) m.chippedEdge(ridge[i],ridge[j],1.15f);
    }
}
void island(Mesh& m,const Map& map) {
    Random rng;
    for(size_t i=0;i<map.shore.size();i++) {
        Point a=map.shore[i],b=map.shore[(i+1)%map.shore.size()];
        for(float t=0;t<1;) {
            float end=std::min(1.f,t+rng.between(.035f,.15f));
            Point u{a.x+(b.x-a.x)*t,a.z+(b.z-a.z)*t};
            Point v{a.x+(b.x-a.x)*end,a.z+(b.z-a.z)*end};
            v.x+=rng.between(-.08f,.08f); v.z+=rng.between(-.08f,.08f);
            m.mark(u,v,rng.between(.055f,.16f),0);
            float x=u.x*1.022f,z=u.z*1.022f;
            m.mark({x,z},{x+rng.between(.08f,.30f),z+.028f},.065f,-.06f);
            t=end+rng.between(.004f,.03f);
        }
    }
    auto path=[&](Point a,Point b) {
        float dx=b.x-a.x,dz=b.z-a.z,len=std::hypot(dx,dz);
        for(float d=.08f;d<len;d+=rng.between(.48f,1.12f)) {
            float sway=rng.between(-.24f,.24f);
            Point p{a.x+(dx*d-dz*sway)/len,a.z+(dz*d+dx*sway)/len};
            float mark=rng.between(.14f,.56f)/len;
            float width=rng.between(.07f,.19f);
            m.mark(p,{p.x+dx*mark,p.z+dz*mark},width,.01f);
            if(width>.12f) {
                Point scuff{p.x+.12f,p.z-.08f};
                m.mark(scuff,{scuff.x+dx*mark*.43f,scuff.z+dz*mark*.43f},.062f,.01f);
            }
        }
    };
    Point a{-12,0},b{-5,7},c{10,4},d{5,-3};
    path(map.route[0],a); path(a,map.route[1]); path(map.route[1],b); path(b,map.route[2]);
    path(map.route[2],c); path(c,map.route[3]); path(map.route[3],d); path(d,{-6,-1}); path({-6,-1},map.route[0]);
    for(auto o:map.objects) {
        m.pose({o.p.x,0,o.p.z},rng.between(-.68f,.65f));
        float r=o.size;
        if(o.kind==Kind::pine) tree(m,r,rng);
        else if(o.kind==Kind::rock) boulder(m,r,rng); else {
            m.box({},2.8f,1.36f,1.95f,black);
            m.quad({-1.54f,1.33f,-1.13f},{-1.47f,1.98f,0},{1.5f,2.03f,0},{1.58f,1.36f,-1.13f},white);
            m.quad({1.58f,1.33f,1.13f},{1.5f,2.03f,0},{-1.47f,1.98f,0},{-1.54f,1.33f,1.13f},black);
            for(float x:{-1.31f,-.84f,-.4f,.37f,1.12f})
                m.tri({x,1.345f,-1.13f},{x+.12f,1.347f,-1.13f},{x+.19f,1.62f,-.70f},black);
            m.chippedEdge({-1.37f,.03f,-.99f},{1.26f,.03f,-.99f},.72f);
            m.chippedEdge({1.39f,.08f,-.98f},{1.39f,1.34f,-.98f},.88f);
            m.edge({.70f,.43f,-.99f},{.70f,.95f,-.99f},.81f);
            m.edge({.70f,.95f,-.99f},{1.13f,.95f,-.99f},.90f);
            m.stroke({-1.39f,0,-.96f},{-1.39f,1.38f,-.96f},.035f,.049f,white);
            m.box({-.62f,.72f,-.99f},.43f,.10f,.04f,white);
            m.stroke({.84f,1.79f,.24f},{.88f,2.65f,.24f},.11f,.09f,.48f);
        }
        for(int i=0;i<7;i++) {
            float x=rng.between(-1,1)*r,z=rng.between(-.65f,.65f)*r;
            m.tri({x,.01f,z},{x+.065f,.01f,z},{x+rng.between(-.16f,.14f),rng.between(.08f,.25f),z},white);
        }
    }
    m.pose();
}
void landing(Mesh& m,Point pad) {
    m.pose({pad.x,0,pad.z});
    for(int i=0;i<8;i++) {
        float a=tau*(i+.5f)/8,b=a+tau/8;
        Point u{1.88f*std::cos(a),1.88f*std::sin(a)},v{1.88f*std::cos(b),1.88f*std::sin(b)};
        m.mark(u,{u.x*.24f+v.x*.76f,u.z*.24f+v.z*.76f},i%3?.07f:.12f,.025f);
    }
    m.mark({-.4f,0},{.4f,0},.10f,.03f); m.mark({0,-.4f},{0,.4f},.10f,.03f);
    m.mark({-.54f,-1.20f},{.55f,-1.2f},.13f,.03f); m.pose();
}
void mast(Mesh& m,Point p) {
    m.pose({p.x,0,p.z});
    m.stroke({}, {0,.24f,0},.88f,.76f,.58f,7);
    m.box({0,.24f,0},.80f,.76f,.65f,.70f);
    m.edge({.39f,.28f,-.33f},{.4f,.98f,-.33f},.84f);
    m.box({0,.82f,-.34f},.38f,.06f,.04f,white);
    m.chippedEdge({-.395f,.24f,-.326f},{-.395f,.98f,-.326f},.95f);
    m.stroke({0,1,0},{.046f,2.53f,0},.072f,.041f,.48f);
    m.stroke({-.54f,1.91f,0},{.45f,1.85f,0},.038f,.032f,white);
    m.stroke({-.26f,2.24f,0},{.42f,2.27f,0},.028f,.018f,white);
    m.pose();
}

void figure(Mesh& m,Point position,const Body& b,float stride,bool player,bool warden=false) {
    m.pose({position.x,.025f,position.z},std::atan2(b.direction.x,b.direction.z));
    float gait=std::sin(stride);
    V hip,shoulder,neck,chin,crown;
    if(b.prone) {
        hip={0,.25f,-.32f}; shoulder={0,.36f,.25f}; neck={0,.40f,.35f};
        chin={0,.39f,.53f}; crown={0,.63f,.50f};
    } else {
        hip={0,.82f,-.07f}; shoulder={0,1.43f,.06f}; neck={0,1.48f,.10f};
        chin={0,1.52f,.18f}; crown={0,1.82f,.12f};
    }
    // Broken highlights on tapered limbs give the hand-drawn silhouettes their joints.
    for(int side:{-1,1}) {
        float sign=float(side);
        V thigh=hip+V{sign*.125f,0,0},knee,ankle;
        if(b.prone) {
            knee={sign*.18f,.17f,-.72f+sign*.09f*gait};
            ankle={sign*.24f,.10f,-1.12f+sign*.08f*gait};
        } else {
            knee={sign*.15f,.46f,.08f+sign*.15f*gait};
            ankle={sign*.17f,.11f,-.065f+sign*(.095f+.23f*gait)};
        }
        m.stroke(thigh,knee,.15f,.09f,wool,7);
        m.stroke(knee,ankle,.11f,.072f,.62f,7);
        m.stroke(ankle+V{0,-.045f,-.07f},ankle+V{0,-.055f,.15f},.098f,.071f,.51f,6,.78f);
    }
    m.stroke(hip,shoulder,.245f,.295f,wool,8,.78f);
    m.stroke(shoulder,neck,.245f,.104f,.55f,7,.70f);
    if(warden) {
        if(b.prone) {
            m.stroke({-.20f,.42f,-.27f},{.18f,.57f,.24f},.069f,.08f,white);
        } else {
            for(float side:{-1.f,1.f})
                m.stroke({-.20f,.89f,side*.14f},{.20f,1.42f,side*.19f},.072f,.08f,white);
        }
    }
    // A clipped collar, jaw and brow remain legible as the body turns away from the light.
    m.stroke(neck,chin,.089f,.095f,.56f,7);
    m.stroke(chin,crown,.114f,.15f,skin,8,.93f);
    m.edge(chin+V{-.08f,.055f,.082f},chin+V{.037f,.024f,.102f},.81f);
    m.edge(crown+V{-.115f,-.10f,.075f},crown+V{.063f,-.09f,.127f},.79f);
    m.stroke(crown,crown+V{0,.064f,-.015f},.145f,.086f,.57f,8);
    m.stroke(chin+V{0,.13f,.06f},chin+V{0,.095f,.145f},.057f,.029f,skin,5);
    if(player) {
        V pack=b.prone?V{0,.53f,-.18f}:V{0,1.08f,-.21f};
        V packEnd=b.prone?pack+V{0,.036f,.27f}:pack+V{0,.32f,.048f};
        m.stroke(pack,packEnd,.178f,.19f,.52f,7,.78f);
        m.stroke(pack+V{-.15f,.13f,-.09f},pack+V{.10f,.13f,-.09f},.029f,.024f,white);
    }
    V grip{.025f,b.height-.04f,b.prone?.67f:.27f};
    for(int side:{-1,1}) {
        float sign=float(side);
        V sleeve=shoulder+V{sign*.235f,-.04f,0};
        V elbow=b.prone?V{sign*.29f,.095f,.48f}:V{sign*.29f,1.07f,.22f};
        V hand=grip+V{sign*.025f,0,side==-1?.22f:0.f};
        m.stroke(sleeve,elbow,.108f,.078f,.65f,7);
        if(!player) for(float u:{.38f,.59f})
            m.stroke(sleeve+(elbow-sleeve)*u,sleeve+(elbow-sleeve)*(u+.09f),.105f,.104f,white,7);
        m.stroke(elbow,hand,.085f,.052f,.62f,7);
        m.stroke(hand,hand+V{0,.063f,.027f},.058f,.044f,skin,6);
    }
    float start=b.prone?.33f:.025f;
    m.stroke({0,b.height-.045f,start},{0,b.height,grip.z+.19f},.077f,.052f,.50f,6);
    m.stroke({0,b.height,grip.z+.16f},{0,b.height,b.reach},.036f,.024f,white,6);
    m.edge({-.032f,b.height+.048f,grip.z+.08f},{-.02f,b.height+.039f,b.reach-.06f},.85f);
    if(b.flash>0) {
        V muzzle{0,b.height,b.reach};
        m.stroke(muzzle,muzzle+V{0,.008f,.19f},.055f,.002f,white,3);
    }
    m.pose();
}

void tracer(Mesh& m,const Bolt& b) {
    // One connected white chip, cut to the same pixel size at every bearing.
    V head=project({b.pos.x,b.height+.025f,b.pos.z});
    V back=project({b.pos.x-b.velocity.x,b.height+.025f,b.pos.z-b.velocity.z});
    V axis=back-head;
    float len=std::hypot(axis.x,axis.y);
    if(len==0) return;
    axis=axis*(1/len);
    V side{-axis.y,axis.x,0};
    auto shard=[&](V tip,float tail,float width,Color color) {
        V left=tip+axis*4+side*width, right=tip+axis*3-side*width, end=tip+axis*tail;
        m.vertex(tip,color); m.vertex(left,color); m.vertex(end,color);
        m.vertex(tip,color); m.vertex(end,color); m.vertex(right,color);
    };
    shard(head-axis,17,3.1f,ink);
    head.z-=.00004f;
    shard(head,14.5f,1.95f,paper);
}

void supplyMesh(Mesh& m,const Supply& cache) {
    m.pose({cache.pos.x,.03f,cache.pos.z},-.22f);
    m.box({},.64f,.24f,.43f,.50f);
    m.quad({-.31f,.245f,-.21f},{-.31f,.245f,.21f},{.31f,.245f,.21f},{.31f,.245f,-.21f},black);
    m.chippedEdge({-.32f,.25f,-.21f},{.32f,.25f,-.21f},1.f);
    if(cache.medical) {
        m.mark({-.16f,0},{.16f,0},.09f,.25f);
        m.mark({0,-.15f},{0,.15f},.09f,.25f);
    } else {
        for(float x:{-.21f,.18f}) {
            m.mark({x,-.21f},{x,.21f},.07f,.25f);
            m.edge({x,0,-.22f},{x,.23f,-.22f},1.f);
        }
    }
    m.pose();
}

void wolf(Mesh& m,const Wolf& w) {
    m.pose({w.pos.x,0,w.pos.z},std::atan2(w.direction.x,w.direction.z));
    float gait=std::sin(w.phase), rise=.045f*std::cos(w.phase*2);
    V rump{0,.56f+rise,-.46f}, chest{0,.68f+rise,.23f}, brow{0,.84f+rise,.50f};
    m.stroke(rump,chest,.19f,.24f,wool,7);
    m.stroke(chest,brow,.21f,.14f,stone,6);
    m.stroke(brow,brow+V{0,-.10f,.37f},.14f,.055f,.50f,5);
    for(float side:{-1.f,1.f}) {
        V ear=brow+V{side*.11f,.035f,-.04f};
        m.tri(ear+V{-.075f,0,.03f},ear+V{side*.045f,.22f,-.05f},ear+V{.075f,0,.03f},white);
        m.edge(brow+V{side*.12f,.005f,.06f},brow+V{side*.10f,.014f,.13f},.87f);
        for(int front:{0,1}) {
            float swing=(front?1:-1)*side*gait;
            V hip=(front?chest:rump)+V{side*.14f,-.035f,0};
            V knee=hip+V{0,-.30f,(front?-.07f:.18f)+.13f*swing};
            V paw{side*.15f,.05f,hip.z+.27f*swing-(front?0.f:.13f)};
            m.stroke(hip,knee,front?.08f:.11f,.055f,.59f,5);
            m.stroke(knee,paw,.056f,.032f,stone,5);
            m.edge(paw,paw+V{0,0,.11f},.85f);
        }
    }
    V tail=rump+V{.05f*gait,-.14f,-.32f};
    m.stroke(rump,tail,.087f,.11f,wool,5);
    m.stroke(tail,tail+V{.06f*gait,-.11f,-.31f},.11f,.008f,.53f,5);
    m.pose();
}

void combatMesh(Mesh& m,const Frame& f) {
    for(const Guard& g:f.guards) figure(m,g.pos,g.body,g.stride*5,false,g.warden);
    for(const Wolf& w:f.wolves) wolf(m,w);
    for(const Bolt& b:f.bolts) tracer(m,b);
    for(const Supply& cache:f.supplies) supplyMesh(m,cache);
    for(const Bomb& b:f.bombs) {
        float u=b.progress, y=(1-u)*b.startHeight+7*u*(1-u)+.12f;
        m.mark({b.pos.x-.11f,b.pos.z},{b.pos.x+.12f,b.pos.z},.05f,.06f);
        V base{b.pos.x,y,b.pos.z};
        m.stroke(base,base+V{0,.14f,0},.09f,.158f,white,6);
        m.stroke(base+V{0,.14f,0},base+V{0,.24f,0},.158f,.095f,.43f,6);
        m.stroke(base+V{0,.23f,0},base+V{.055f,.31f,0},.048f,.028f,white,5);
    }
}

class Program {
    const bitgui::Shaders& gl;
    GLuint id;
public:
    Program(const bitgui::Shaders& api,const char* vertex,const char* fragment):gl(api),id(0) {
        GLuint vert=gl.stage(GL_VERTEX_SHADER,vertex);
        GLuint frag;
        try { frag=gl.stage(GL_FRAGMENT_SHADER,fragment); }
        catch(...) { gl.deleteShader(vert); throw; }
        id=gl.createProgram(); gl.attach(id,vert); gl.attach(id,frag); gl.link(id);
        gl.deleteShader(vert); gl.deleteShader(frag);
        GLint ok=0;
        gl.programStatus(id,GL_LINK_STATUS,&ok);
        if(!ok) {
            GLint length=0;
            gl.programStatus(id,GL_INFO_LOG_LENGTH,&length);
            std::string log(std::max(1,length),'\0');
            gl.programLog(id,length,nullptr,log.data());
            gl.deleteProgram(id);
            throw std::runtime_error("Unable to link field shader: "+log);
        }
    }
    Program(const Program&)=delete;
    Program& operator=(const Program&)=delete;
    ~Program() { gl.deleteProgram(id); }
    void use() const { gl.use(id); }
    GLint uniform(const char* name) const { return gl.uniform(id,name); }
};
struct Pipeline {
    bitgui::Shaders gl;
    PFNGLGENVERTEXARRAYSPROC genArray=bitgui::glProc<PFNGLGENVERTEXARRAYSPROC>("glGenVertexArrays");
    PFNGLBINDVERTEXARRAYPROC bindArray=bitgui::glProc<PFNGLBINDVERTEXARRAYPROC>("glBindVertexArray");
    PFNGLDELETEVERTEXARRAYSPROC deleteArray=bitgui::glProc<PFNGLDELETEVERTEXARRAYSPROC>("glDeleteVertexArrays");
    PFNGLUNIFORM4FPROC setVec4=bitgui::glProc<PFNGLUNIFORM4FPROC>("glUniform4f");
    PFNGLDRAWARRAYSINSTANCEDPROC drawInstances=bitgui::glProc<PFNGLDRAWARRAYSINSTANCEDPROC>("glDrawArraysInstanced");
    Program field{gl,R"glsl(#version 330 core
        layout(location=0) in vec3 p;
        layout(location=1) in vec4 color;
        uniform vec2 camera;
        uniform vec2 outlineWidth;
        out vec4 col;
        void main() {
            gl_Position=vec4(p.xy-camera,p.z,1);
            col=color;
            if(outlineWidth.x>0.0) {
                const float d=0.707107;
                const vec2 rim[8]=vec2[](vec2(1,0),vec2(d,d),vec2(0,1),vec2(-d,d),
                                         vec2(-1,0),vec2(-d,-d),vec2(0,-1),vec2(d,-d));
                gl_Position.xy+=rim[gl_InstanceID]*outlineWidth;
                col=vec4(1);
            }
        }
        )glsl",
        "#version 330 core\nin vec4 col;out vec4 result;void main(){result=col;}"};
    Program explosion{gl,blast::vertex,blast::fragment};
    GLint cameraLocation=field.uniform("camera"), outlineWidth=field.uniform("outlineWidth");
    GLint impactLocation=explosion.uniform("impact");
    GLint scaleLocation=explosion.uniform("scale"), seedLocation=explosion.uniform("seed");
    GLuint meshArray=0,blastArray=0,buffers[2]{};
    Pipeline() {
        genArray(1,&meshArray); genArray(1,&blastArray); gl.genBuffers(2,buffers);
    }
    ~Pipeline() { gl.deleteBuffers(2,buffers); deleteArray(1,&meshArray); deleteArray(1,&blastArray); }
    void setCamera(Point camera) {
        auto focus=chartAt(camera,0,{});
        field.use();
        gl.setVec2(cameraLocation,2*(focus.x-chartWidth*.5f)/chartWidth,2*(horizon-focus.y)/chartHeight);
    }
    void upload(int slot,const Mesh& m) {
        gl.bindBuffer(GL_ARRAY_BUFFER,buffers[slot]);
        gl.bufferData(GL_ARRAY_BUFFER,m.vertices.size()*sizeof(Vertex),m.vertices.data(),
                      slot==0?GL_STATIC_DRAW:GL_STREAM_DRAW);
    }
    void bindMesh(int slot) {
        field.use(); bindArray(meshArray); gl.bindBuffer(GL_ARRAY_BUFFER,buffers[slot]);
        gl.attribute(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);
        gl.attribute(1,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,color)));
        gl.enableAttribute(0); gl.enableAttribute(1);
    }
    void draw(int slot,GLsizei count) {
        bindMesh(slot); glDrawArrays(GL_TRIANGLES,0,count);
        bindArray(0);
    }
    void drawWoundedPlayer(GLint first,GLsizei count) {
        bindMesh(1);
        // Expand the posed silhouette by 2.5 chart pixels against the scene depth.
        // Leave depth untouched so the original mesh covers the interior exactly.
        glDepthMask(GL_FALSE);
        gl.setVec2(outlineWidth,5.f/chartWidth,5.f/chartHeight);
        drawInstances(GL_TRIANGLES,first,count,8);
        gl.setVec2(outlineWidth,0,0);
        glDepthMask(GL_TRUE);
        glDrawArrays(GL_TRIANGLES,first,count);
        bindArray(0);
    }
    void drawBursts(const std::vector<Burst>& bursts,Point camera) {
        if(bursts.empty()) return;
        explosion.use(); bindArray(blastArray);
        for(const Burst& b:bursts) {
            constexpr float baseHeight=.09f;
            Pixel at=chartAt(b.pos,baseHeight,camera);
            float depth=project({b.pos.x,baseHeight,b.pos.z}).z;
            float radiusPx=b.radius*unit;
            setVec4(impactLocation,2*at.x/chartWidth-1,1-2*at.y/chartHeight,depth,b.progress);
            // Match the depth slope of a vertical plume in the island projection.
            setVec4(scaleLocation,2*radiusPx/chartWidth,2*radiusPx/chartHeight,
                    -b.radius*sp/(cp*depthSpan),radiusPx/3.f);
            gl.setVec2(seedLocation,b.pos.x,b.pos.z);
            glDrawArrays(GL_TRIANGLE_STRIP,0,4);
        }
        bindArray(0);
    }
};
struct Overlay {
    bitgui::Canvas canvas;
    explicit Overlay(const std::filesystem::path& font):canvas(bitgui::BdfFont::load(font)) {}
    void rect(int x,int y,int w,int h,Color c) { canvas.rect(x,chartHeight-y-h,w,h,c); }
    void line(float x,float y,float a,float b,float w,Color c) {
        canvas.line(x,chartHeight-y,a,chartHeight-b,w,c);
    }
    void text(std::string_view s,int x,int baseline,Color c,int scale=1) {
        for(unsigned char letter:s) {
            const auto& g=canvas.font().glyphs.at(letter);
            canvas.glyph(g,x,chartHeight-baseline,c,scale); x+=scale*g.advance;
        }
    }
    void objectiveMap(const Frame& f,const Map& map) {
        rect(0,0,chartWidth,chartHeight,ink);
        text("FIELD MAP",28,48,paper,2);
        text("LEVEL OBJECTIVES",575,48,paper,2);
        line(548,70,548,556,1,paper);
        Point lo=map.shore.front(),hi=lo;
        for(Point p:map.shore) {
            lo.x=std::min(lo.x,p.x); lo.z=std::min(lo.z,p.z);
            hi.x=std::max(hi.x,p.x); hi.z=std::max(hi.z,p.z);
        }
        float scale=std::min(460.f/(hi.x-lo.x),390.f/(hi.z-lo.z));
        auto plot=[&](Point p)->Pixel {
            return {274+(p.x-(lo.x+hi.x)*.5f)*scale,310-(p.z-(lo.z+hi.z)*.5f)*scale};
        };
        Pixel from=plot(map.shore.back());
        for(Point p:map.shore) {
            Pixel to=plot(p);
            line(from.x,from.y,to.x,to.y,2,paper); from=to;
        }
        for(size_t i=0;i<map.goals.size();++i) {
            const auto& goal=map.goals[i];
            int y=201+int(i)*117;
            text(f.done[i]?"[X]":"[ ]",575,y,paper,2);
            text(goal.title,629,y,paper,2);
            text(goal.description,575,y+27,paper);
            if(!f.done[i]) {
                Pixel mark=plot(i==0?map.route[1]:f.warden);
                for(int sx:{-1,1}) for(int sy:{-1,1})
                    line(mark.x+sx*7,mark.y,mark.x,mark.y+sy*7,2,paper);
                text(i==0?"JAMMER":"WARDEN",int(mark.x)+12,int(mark.y)+4,paper);
            }
        }
        Pixel here=plot(f.player);
        rect(int(here.x)-2,int(here.y)-2,5,5,paper);
        text("YOU",int(here.x)+7,int(here.y)+14,paper);
        text("Q  CLOSE MAP",28,611,paper,2);
    }
    void draw(const Frame& f,const Map& map) {
        if(f.mapOpen) { objectiveMap(f,map); return; }
        if(f.intro>=0) {
            rect(0,0,chartWidth,66,ink); rect(0,510,chartWidth,130,ink);
            text("BRACKEN RELAY",26,43,paper,2);
            text("WEST CAIRN / NORTH SPIT",792,39,paper);
            const char* caption=f.intro<.36f?"The West Cairn jammer is on the air.":
                                f.intro<.70f?"Its warden patrols North Spit. Look for the white sash.":
                                "You land on the south shore. Both targets are yours.";
            text(caption,26,561,paper,2);
            text("ENTER  SKIP     Q  OBJECTIVES",26,610,paper);
            return;
        }
        std::string_view goal=f.complete()?std::string_view("OBJECTIVES COMPLETE"):map.goals[f.done[0]?1:0].title;
        rect(0,0,chartWidth,fieldTop,ink);
        text("BRACKEN RELAY",20,36,paper,2);
        text("HEALTH",268,36,paper,2); text("BOMBS",503,36,paper,2);
        for(int i=0;i<3;i++) {
            if(i<f.hp) rect(367+17*i,22,12,14,paper);
            if(i<f.stock) rect(591+17*i,22,12,14,paper);
        }
        text(goal,chartWidth-22-int(goal.size())*7,33,paper);
        if(!f.complete() && f.hp>0) {
            if(f.packWarning || !f.wolves.empty()) {
                std::string_view warning=f.wolves.empty()?"Wolves nearby. Keep moving.":"Wolf pack closing in";
                rect(18,fieldTop+10,int(warning.size())*7+16,23,ink);
                text(warning,26,fieldTop+26,paper);
            }
            auto aim=chartAt(f.aim,0,f.camera);
            for(int sign:{-1,1}) {
                line(aim.x+4*sign,aim.y,aim.x+11*sign,aim.y,4,ink);
                line(aim.x,aim.y+4*sign,aim.x,aim.y+11*sign,4,ink);
                line(aim.x+4*sign,aim.y,aim.x+10*sign,aim.y,2,paper);
                line(aim.x,aim.y+4*sign,aim.x,aim.y+10*sign,2,paper);
            }
        } else if(f.hurt<=0) {
            rect(319,253,362,99,ink); rect(319,253,362,3,paper);
            if(f.hp==0) {
                text("SIGNAL LOST",423,295,paper,2);
                text("Operator down.  Press R to retry.",384,326,paper);
            } else {
                text("MISSION COMPLETE",390,295,paper,2);
                text("Both objectives complete.  R to replay.",360,326,paper);
            }
        }
        rect(0,fieldBottom,chartWidth,chartHeight-fieldBottom,ink);
        text("WASD MOVE  LMB FIRE  SPACE BOMB  E STANCE  Q MAP",20,626,paper,2);
        std::string_view status=f.hp==0?"SIGNAL LOST":f.complete()?"COMPLETE":
            f.pickup==1?"HEALTH +1":f.pickup==2?"BOMBS +1":
            f.body.prone?"PRONE":"STANDING";
        text(status,975-int(status.size())*7,624,paper);
    }
};
} // namespace

struct Scene::Impl {
    Map map;
    Pipeline pipeline;
    Overlay overlay;
    GLsizei terrainCount=0;
    Mesh moving;
    Impl(Map m,const std::filesystem::path& font):map(std::move(m)),overlay(font) {
        Mesh terrain;
        island(terrain,map); landing(terrain,map.route[0]);
        for(size_t i=2;i<map.route.size();i++) mast(terrain,map.route[i]);
        pipeline.upload(0,terrain); terrainCount=static_cast<GLsizei>(terrain.vertices.size());
    }
};
Scene::Scene(Map m,const std::filesystem::path& path):impl(std::make_unique<Impl>(std::move(m),path)) {}
Scene::~Scene()=default;
void Scene::draw(const Frame& f,float t,int w,int h) {
    auto& s=*impl;
    auto view=fitChart(w,h);
    glViewport(view.x,h-view.y-view.h,view.w,view.h);
    Point camera=f.camera;
    if(f.intro>=0) {
        auto pan=[](Point a,Point b,float u) {
            u=std::clamp(u,0.f,1.f); u=u*u*(3-2*u);
            return Point{a.x+(b.x-a.x)*u,a.z+(b.z-a.z)*u};
        };
        Point jammer=s.map.route[1];
        if(f.intro<.32f) camera=pan({jammer.x-12,jammer.z+5},jammer,f.intro/.32f);
        else if(f.intro<.65f) camera=pan(jammer,f.warden,(f.intro-.32f)/.33f);
        else camera=pan(f.warden,f.player,(f.intro-.65f)/.33f);
    }
    s.pipeline.setCamera(camera);
    glDisable(GL_MULTISAMPLE); glClearColor(0,0,0,1); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDisable(GL_BLEND);
    if(!f.mapOpen) {
        s.pipeline.draw(0,s.terrainCount);
        auto& m=s.moving; m.vertices.clear();
        Point p=s.map.route[1];
        if(!f.done[0]) {
            mast(m,p);
            m.pose({p.x,2.38f,p.z},t*1.6f);
            m.stroke({-.64f,.02f,0},{.64f,.02f,0},.046f,.046f,white,5);
            for(float x:{-.48f,-.18f,.18f,.48f})
                m.stroke({x,0,-.21f},{x,.06f,.23f},.029f,.022f,white,5);
            if(std::fmod(t,1.1f)<.78f) m.box({0,.20f,0},.15f,.17f,.15f,white);
        } else {
            m.pose({p.x,0,p.z});
            m.box({},.82f,.34f,.65f,stone);
            m.stroke({0,.32f,0},{.59f,.17f,.43f},.09f,.055f,stone);
            m.stroke({.59f,.17f,.43f},{1.35f,.04f,.47f},.055f,.024f,white);
            m.stroke({.94f,.10f,.18f},{.86f,.12f,.84f},.034f,.028f,stone);
        }
        m.pose();
        combatMesh(m,f);
        GLint playerStart=static_cast<GLint>(m.vertices.size());
        bool wounded=f.hurt>0;
        if(f.hp>0 || wounded) figure(m,f.player,f.body,f.stride*4,true);
        GLsizei total=static_cast<GLsizei>(m.vertices.size());
        s.pipeline.upload(1,m);
        s.pipeline.draw(1,wounded?playerStart:total);
        s.pipeline.drawBursts(f.bursts,camera);
        if(wounded) s.pipeline.drawWoundedPlayer(playerStart,total-playerStart);
    }
    glDisable(GL_DEPTH_TEST); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    s.overlay.draw(f,s.map); s.overlay.canvas.flush(chartWidth,chartHeight);
}
