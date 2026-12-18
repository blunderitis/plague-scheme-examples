#include "scene.hpp"
#include "sdl3.h"
#include "embed/compiled.h"
#include "runtime/prims.h"
#include <SDL3/SDL_opengl.h>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <string_view>

namespace {
constexpr int warmup=40, measured=320;
constexpr float introDuration=6;
struct Host {
    plague_sdl3 sdl{};
    std::unique_ptr<Scene> scene;
    Uint64 last=0,start=0;
    Point pad{}, camera{};
    Pixel cursor{};
    std::array<Point,32> directions{};
    float clock=0, introTime=0;
    bool benchmark=false, pacedBySwap=false;
    bool mapOpen=false, jammerDestroyed=false, introCorrect=true;
    int frames=0, stock=0, rifleShots=0;
    float previousFlash=0;
    bool mapCorrect=true;
    Point pausedAt{};
    int captureFrame=95;
    size_t initialGuards=0, afterShot=0, afterBomb=0;
    bool sawBomb=false, sawHostile=false, sawBlast=false, sawPickup=false, stancesCorrect=true;
    float cameraTravel=0;
    std::vector<double> samples;
    const char* capture=nullptr;
    ~Host() {
        scene.reset();
        if(sdl.window) SDL_ShowCursor();
        plague_sdl3_close(&sdl);
    }
};
float number(scm_val v) {
    if(scm_is_fixnum(v)) return float(scm_to_fixnum(v));
    if(scm_is_flonum(v)) return float(static_cast<scm_flonum_t*>(scm_to_ptr(v))->value);
    throw std::invalid_argument("Field expects a real coordinate");
}
const scm_vector_t& vectorOf(scm_val v,size_t n) {
    if(!scm_is_vector(v) || static_cast<scm_vector_t*>(scm_to_ptr(v))->length!=n)
        throw std::invalid_argument("Invalid field vector");
    return *static_cast<scm_vector_t*>(scm_to_ptr(v));
}
scm_val take(scm_val& list) {
    if(!scm_is_pair(list)) throw std::invalid_argument("Invalid field map list");
    auto* p=static_cast<scm_pair_t*>(scm_to_ptr(list));
    list=p->cdr;
    return p->car;
}
scm_val open(Host& h,const scm_val* a) {
    if(!h.sdl.window || h.scene) throw std::logic_error("Open one SDL window before opening the field");
    Map map;
    for(scm_val list=a[0];!scm_is_nil(list);) {
        auto p=take(list);
        map.shore.push_back({number(take(p)),number(take(p))});
    }
    for(scm_val list=a[1];!scm_is_nil(list);) {
        auto o=take(list), symbol=take(o);
        if(!scm_is_symbol(symbol)) throw std::invalid_argument("Invalid scenery kind");
        const auto* name=static_cast<scm_symbol_t*>(scm_to_ptr(symbol));
        std::string_view kind(name->name,name->length);
        if(kind!="pine" && kind!="rock" && kind!="hut") throw std::invalid_argument("Unknown scenery kind");
        map.objects.push_back({kind=="pine"?Kind::pine:kind=="rock"?Kind::rock:Kind::hut,
                               {number(take(o)),number(take(o))},number(take(o))});
    }
    auto& route=vectorOf(a[2],map.route.size());
    for(size_t i=0;i<map.route.size();i++) {
        auto& p=vectorOf(route.elements[i],2);
        map.route[i]={number(p.elements[0]),number(p.elements[1])};
    }
    auto& table=vectorOf(a[3],h.directions.size());
    for(size_t i=0;i<h.directions.size();++i) {
        auto* dir=vectorOf(table.elements[i],2).elements;
        h.directions[i]={number(dir[0]),number(dir[1])};
    }
    auto stringValue=[](scm_val v) -> std::string {
        if(!scm_is_string(v)) throw std::invalid_argument("Invalid field goal text");
        auto* str=static_cast<const scm_string_t*>(scm_to_ptr(v));
        return {str->data,str->length};
    };
    auto& goals=vectorOf(a[4],map.goals.size());
    for(size_t i=0;i<map.goals.size();++i) {
        auto* g=vectorOf(goals.elements[i],2).elements;
        map.goals[i]={stringValue(g[0]),stringValue(g[1])};
    }
    h.pad=map.route[0];
    int depth=0;
    if(!SDL_GL_GetAttribute(SDL_GL_DEPTH_SIZE,&depth) || depth==0) throw std::runtime_error("A depth buffer is required");
    auto* base=SDL_GetBasePath();
    if(!base) throw std::runtime_error(SDL_GetError());
    h.scene=std::make_unique<Scene>(std::move(map),std::filesystem::u8path(base)/"7x13B.bdf");
    h.pacedBySwap=SDL_GL_SetSwapInterval(h.benchmark?0:1);
    SDL_HideCursor();
    h.last=SDL_GetTicksNS();
    Point lift=walkDirection(0,cp/sp);
    auto v=scm_make_vector(2,SCM_FALSE);
    auto* p=static_cast<scm_vector_t*>(scm_to_ptr(v))->elements;
    p[0]=scm_make_flonum(lift.x); p[1]=scm_make_flonum(lift.z);
    return v;
}
scm_val controls(Host& h,const scm_val* a) {
    bool reset=false, bomb=false, trigger=false, stance=false;
    bool wasMap=h.mapOpen, wasIntro=h.introTime<introDuration;
    Pixel press{};
    if(h.benchmark) {
        SDL_Scancode code=SDL_SCANCODE_UNKNOWN;
        switch(h.frames) {
            case 4: code=SDL_SCANCODE_RETURN; break;
            case 15: case 20: case 22: case 29: case 30: code=SDL_SCANCODE_Q; break;
            case 116: case 140: case 141: case 214: case 216: code=SDL_SCANCODE_E; break;
            case 158: case 175: case 205: code=SDL_SCANCODE_SPACE; break;
        }
        if(code!=SDL_SCANCODE_UNKNOWN) {
            SDL_Event key{};
            key.type=(h.frames==22 || h.frames==30 || h.frames==141 || h.frames==205 || h.frames==216)?SDL_EVENT_KEY_UP:SDL_EVENT_KEY_DOWN;
            key.key.scancode=code;
            key.key.down=key.type==SDL_EVENT_KEY_DOWN;
            key.key.repeat=(h.frames==20 || h.frames==140 || h.frames==175);
            if(!SDL_PushEvent(&key)) throw std::runtime_error(SDL_GetError());
        }
        if(h.frames==94 || h.frames==132) {
            SDL_Event mouse{};
            mouse.type=h.frames==94?SDL_EVENT_MOUSE_BUTTON_DOWN:SDL_EVENT_MOUSE_BUTTON_UP;
            mouse.button.button=SDL_BUTTON_LEFT;
            if(!SDL_PushEvent(&mouse)) throw std::runtime_error(SDL_GetError());
        }
    }
    SDL_Event e;
    while(SDL_PollEvent(&e)) {
        if(e.type==SDL_EVENT_QUIT || e.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED) return SCM_FALSE;
        if(e.type==SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button==SDL_BUTTON_LEFT) {
            trigger=true; press={e.button.x,e.button.y};
        }
        if(e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat) {
            if(e.key.scancode==SDL_SCANCODE_ESCAPE) return SCM_FALSE;
            if(e.key.scancode==SDL_SCANCODE_R) reset=true;
            if(e.key.scancode==SDL_SCANCODE_RETURN && !h.mapOpen) h.introTime=introDuration;
            if(e.key.scancode==SDL_SCANCODE_Q) h.mapOpen=!h.mapOpen;
            if(e.key.scancode==SDL_SCANCODE_E) stance=true;
            if(e.key.scancode==SDL_SCANCODE_SPACE) bomb=true;
        }
    }
    if(h.benchmark && h.frames>=warmup+measured) return SCM_FALSE;
    Uint64 now=SDL_GetTicksNS();
    constexpr Uint64 interval=1000000000/60;
    if(!h.benchmark && !h.pacedBySwap && now-h.last<interval) SDL_DelayNS(interval-(now-h.last));
    h.start=SDL_GetTicksNS();
    float dt=h.benchmark?1.f/60:float((h.start-h.last)*1e-9);
    h.last=h.start;
    if(reset) { h.mapOpen=false; h.introTime=0; }
    bool readMap=h.mapOpen || wasMap;
    h.camera=reset?h.pad:Point{number(a[0]),number(a[1])};
    Point walk{};
    Pixel& cursor=h.cursor;
    bool fire=false, hasFocus=true;
    if(h.benchmark) {
        if(h.frames<117) walk={.287348f,.957826f};
        if(h.frames>=215) walk={1,0};
        fire=trigger;
        cursor=(h.frames>=45 && h.frames<=110)?chartAt({-16.15f,2.40f},1.24f,h.camera):
               chartAt(bomb?Point{-8.6f,4.7f}:Point{-10,4},0,h.camera);
    } else {
        const bool* k=SDL_GetKeyboardState(nullptr);
        hasFocus=SDL_GetKeyboardFocus()==h.sdl.window;
        if(hasFocus) walk=walkDirection((k[SDL_SCANCODE_D]||k[SDL_SCANCODE_RIGHT])-(k[SDL_SCANCODE_A]||k[SDL_SCANCODE_LEFT]),
                                         (k[SDL_SCANCODE_W]||k[SDL_SCANCODE_UP])-(k[SDL_SCANCODE_S]||k[SDL_SCANCODE_DOWN]));
        int w=0,height=0;
        if(!SDL_GetWindowSize(h.sdl.window,&w,&height) || w<=0 || height<=0) throw std::runtime_error("Invalid window size");
        float x,y;
        SDL_GetMouseState(&x,&y);
        auto viewport=fitChart(w,height);
        cursor=viewport.chart(x,y);
        bool active=hasFocus && SDL_GetMouseFocus()==h.sdl.window && inField(cursor);
        if(!hasFocus) { dt=0; stance=false; }
        fire=active && trigger && inField(viewport.chart(press.x,press.y));
        bomb=hasFocus && bomb;
    }
    if(readMap || !hasFocus) dt=0;
    h.introTime=std::min(introDuration,h.introTime+std::min(dt,.05f));
    bool paused=readMap || wasIntro || reset || !hasFocus;
    h.clock+=std::min(dt,.05f);
    auto v=scm_make_vector(8,SCM_FALSE);
    auto* p=static_cast<scm_vector_t*>(scm_to_ptr(v))->elements;
    p[0]=reset?SCM_TRUE:SCM_FALSE; p[1]=scm_make_flonum(dt);
    p[2]=scm_make_flonum(walk.x); p[3]=scm_make_flonum(walk.z);
    p[4]=fire?SCM_TRUE:SCM_FALSE; p[5]=bomb?SCM_TRUE:SCM_FALSE;
    p[6]=stance?SCM_TRUE:SCM_FALSE; p[7]=paused?SCM_TRUE:SCM_FALSE;
    return v;
}
scm_val pick(Host& h,const scm_val* a) {
    int facing=int(number(a[3]));
    if(facing<0 || facing>=32) throw std::invalid_argument("Invalid heading");
    auto sight=pickSight(h.directions,{number(a[0]),number(a[1])},number(a[2]),facing,h.cursor,h.camera);
    auto v=scm_make_vector(3,SCM_FALSE);
    auto* p=static_cast<scm_vector_t*>(scm_to_ptr(v))->elements;
    p[0]=scm_from_fixnum(sight.heading);
    p[1]=scm_make_flonum(sight.ground.x); p[2]=scm_make_flonum(sight.ground.z);
    return v;
}
void saveFrame(const char* path,int width,int height) {
    std::vector<unsigned char> data(size_t(width)*height*3);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(0,0,width,height,GL_RGB,GL_UNSIGNED_BYTE,data.data());
    std::ofstream out(path,std::ios::binary);
    out<<"P6\n"<<width<<" "<<height<<"\n255\n";
    for(int y=height-1;y>=0;y--) out.write(reinterpret_cast<const char*>(data.data()+size_t(y)*width*3),width*3);
    if(!out) throw std::runtime_error("Could not save framebuffer");
}
template<class F> void eachVector(scm_val list,size_t length,F append) {
    while(!scm_is_nil(list)) append(vectorOf(take(list),length).elements);
}
Body readBody(scm_val value) {
    auto* b=vectorOf(value,5).elements;
    auto* dir=vectorOf(b[0],2).elements;
    return {{number(dir[0]),number(dir[1])},b[1]==SCM_TRUE,number(b[2]),number(b[3]),number(b[4])};
}
scm_val draw(Host& h,const scm_val* a) {
    int w=0,height=0;
    if(!h.scene || !SDL_GetWindowSizeInPixels(h.sdl.window,&w,&height)) throw std::runtime_error("Field viewport unavailable");
    auto* objectives=vectorOf(a[5],3).elements;
    auto* warden=vectorOf(objectives[2],2).elements;
    auto* c=vectorOf(a[6],10).elements;
    auto* supplies=vectorOf(a[7],2).elements;
    Frame f{};
    f.player={number(a[0]),number(a[1])}; f.aim={number(a[2]),number(a[3])};
    f.camera=h.camera; f.stride=number(a[4]);
    f.done={objectives[0]==SCM_TRUE,objectives[1]==SCM_TRUE};
    f.warden={number(warden[0]),number(warden[1])};
    f.intro=h.introTime<introDuration?h.introTime/introDuration:-1.f;
    f.hp=int(number(c[0])); f.stock=int(number(c[1])); f.hurt=number(c[2]); f.body=readBody(c[7]);
    f.pickup=int(number(supplies[0])); f.mapOpen=h.mapOpen; f.packWarning=c[9]==SCM_TRUE;
    eachVector(supplies[1],4,[&](auto v){ f.supplies.push_back({{number(v[0]),number(v[1])},v[2]==SCM_TRUE}); });
    eachVector(c[3],5,[&](auto d){ f.guards.push_back({{number(d[0]),number(d[1])},readBody(d[2]),number(d[3]),d[4]==SCM_TRUE}); });
    eachVector(c[8],4,[&](auto d){
        auto* dir=vectorOf(d[2],2).elements;
        f.wolves.push_back({{number(d[0]),number(d[1])},{number(dir[0]),number(dir[1])},number(d[3])});
    });
    eachVector(c[4],8,[&](auto b){ f.bolts.push_back({{number(b[0]),number(b[1])},{number(b[2]),number(b[3])},b[5]==SCM_TRUE,number(b[6])}); });
    eachVector(c[5],4,[&](auto b){ f.bombs.push_back({{number(b[0]),number(b[1])},number(b[2]),number(b[3])}); });
    eachVector(c[6],4,[&](auto p){ f.bursts.push_back({{number(p[0]),number(p[1])},number(p[2]),number(p[3])}); });
    h.scene->draw(f,h.clock,w,height);
    if(h.benchmark) {
        glFinish();
        if(h.frames>=warmup) h.samples.push_back(double(SDL_GetTicksNS()-h.start)*1e-6);
        if(h.capture && h.frames==h.captureFrame) saveFrame(h.capture,w,height);
        h.mapCorrect &= f.mapOpen==(h.frames>=15 && h.frames<29);
        if(h.frames==14) h.pausedAt=f.player;
        if(f.mapOpen) h.mapCorrect &= f.player.x==h.pausedAt.x && f.player.z==h.pausedAt.z;
        if(f.body.flash>h.previousFlash) ++h.rifleShots;
        h.previousFlash=f.body.flash;
        h.introCorrect &= (f.intro>=0)==(h.frames<4);
        if(h.frames<=4) h.introCorrect &= f.player.x==h.pad.x && f.player.z==h.pad.z;
        h.jammerDestroyed=f.done[0]; h.stock=f.stock;
        if(h.frames==0) h.initialGuards=f.guards.size();
        if(h.frames==150) h.afterShot=f.guards.size();
        if(h.frames==215) h.afterBomb=f.guards.size();
        h.sawBlast |= std::any_of(f.bursts.begin(),f.bursts.end(),[](const Burst& b){return b.radius>2;});
        h.stancesCorrect &= f.body.prone==(h.frames>=116 && h.frames<214);
        h.sawBomb |= !f.bombs.empty();
        h.sawPickup |= f.pickup!=0;
        h.sawHostile |= std::any_of(f.bolts.begin(),f.bolts.end(),[](const Bolt& b){return b.hostile;});
        h.cameraTravel=std::max(h.cameraTravel,std::hypot(h.camera.x-h.pad.x,h.camera.z-h.pad.z));
        ++h.frames;
    }
    return SCM_VOID;
}

template<scm_val (*fn)(Host&,const scm_val*)>
scm_val call(void* ctx,size_t,const scm_val* a) {
    char message[384];
    try { return fn(*static_cast<Host*>(ctx),a); }
    catch(const std::exception& e) { std::snprintf(message,sizeof(message),"%s",e.what()); }
    pscm_fail(message);
    return SCM_VOID;
}
int install(pscm_vm* vm,void* context,pscm_error* error) {
    auto& h=*static_cast<Host*>(context);
    return plague_sdl3_register(vm,&h.sdl,error)
        && pscm_register(vm,"field-open!",5,5,call<open>,context,error)
        && pscm_register(vm,"field-input",2,2,call<controls>,context,error)
        && pscm_register(vm,"field-aim",4,4,call<pick>,context,error)
        && pscm_register(vm,"field-draw!",8,8,call<draw>,context,error);
}
}
int main(int argc,char** argv) {
    Host host;
    if(argc>1) {
        if(std::string_view(argv[1])!="--benchmark" || argc>4) {
            std::fprintf(stderr,"Usage: bracken_relay [--benchmark [frame.ppm [frame-index]]]\n"); return 2;
        }
        host.benchmark=true; host.capture=argc>=3?argv[2]:nullptr;
        if(argc==4) {
            std::string_view value=argv[3];
            auto parsed=std::from_chars(value.data(),value.data()+value.size(),host.captureFrame);
            if(parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size() ||
               host.captureFrame<0 || host.captureFrame>=warmup+measured) {
                std::fprintf(stderr,"Capture frame must be between 0 and %d\n",warmup+measured-1); return 2;
            }
        }
    }
    int status=pscm_compiled_main(argv,install,&host);
    if(!status && host.benchmark) {
        if(host.samples.size()!=measured || !host.mapCorrect || host.rifleShots!=1 || (!host.jammerDestroyed || !host.introCorrect) || !host.sawBlast || !host.sawPickup || !host.stancesCorrect || host.stock!=2 || !host.sawBomb || !host.sawHostile ||
           host.afterShot+1!=host.initialGuards || host.afterBomb+1!=host.afterShot || host.cameraTravel<8) {
            std::fprintf(stderr,"Replay mismatch: jammer %d, intro %d, guards %zu/%zu/%zu, shots %d, stock %d, "
                                "bomb %d, blast %d, incoming %d, pickup %d, map %d, stance %d, travel %.2f\n",
                         int(host.jammerDestroyed),int(host.introCorrect),host.initialGuards,host.afterShot,host.afterBomb,host.rifleShots,host.stock,
                         int(host.sawBomb),int(host.sawBlast),int(host.sawHostile),int(host.sawPickup),
                         int(host.mapCorrect),int(host.stancesCorrect),host.cameraTravel);
            return 1;
        }
        std::sort(host.samples.begin(),host.samples.end());
        std::printf("%s | %d frames | update + render median %.2f ms, p95 %.2f ms\n",
                    reinterpret_cast<const char*>(glGetString(GL_RENDERER)),measured,
                    (host.samples[measured/2-1]+host.samples[measured/2])*.5,host.samples[(95*measured+99)/100-1]);
    }
    return status;
}
