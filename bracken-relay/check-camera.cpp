#include "camera.hpp"

int main() {
    // At every edge of wide, tall and native windows, test the actual reticle
    // and both picking planes while the follow camera crosses the island.
    for(auto view:{fitChart(1000,640),fitChart(1600,640),fitChart(450,900)}) {
        for(Point camera:{Point{-13,-6},Point{0,3},Point{14,-4}}) {
            for(Pixel mouse:{Pixel{-10,-10},Pixel{2000,1200},Pixel{22,117},Pixel{435,899}}) {
                auto p=confineReticle(view.chart(mouse.x,mouse.y));
                if(!inField({p.x-16,p.y-11}) || !inField({p.x+16,p.y+20})) return 1;
                for(float elevation:{0.f,.36f,1.24f}) {
                    auto world=aimAt(p,elevation,camera);
                    auto screen=chartAt(world,elevation,camera);
                    if(std::hypot(p.x-screen.x,p.y-screen.y)>.001f) return 1;
                }
            }
        }
    }
    std::array<Point,32> dirs;
    for(int i=0;i<32;++i) {
        float a=i*std::acos(-1.f)/16;
        dirs[i]={std::cos(a),std::sin(a)};
    }
    Point camera{-9,3}, player{-8.9f,3.1f};
    for(float height:{.36f,1.24f}) {
        for(int i=0;i<32;++i) {
            float a=(i+.38f)*std::acos(-1.f)/16;
            Pixel cursor=chartAt({player.x+5*std::cos(a),player.z+5*std::sin(a)},height,camera);
            if(pickSight(dirs,player,height,0,cursor,camera).heading!=i) return 1;
        }
        for(Pixel cursor:{Pixel{-10,-10},Pixel{380,-40},Pixel{1200,1200},Pixel{808,699},Pixel{553,211}}) {
            auto sight=pickSight(dirs,player,height,0,cursor,camera);
            Pixel reticle=chartAt(sight.ground,0,camera);
            if(!inField({reticle.x-16,reticle.y-11}) || !inField({reticle.x+16,reticle.y+20})) return 1;
            Point selected=aimAt(reticle,height,camera),dir=dirs[sight.heading];
            float dx=selected.x-player.x,dz=selected.z-player.z;
            if(std::abs(dx*dir.z-dz*dir.x)>.0001f || dx*dir.x+dz*dir.z<0) return 1;
        }
    }
    const Point pad{-13,-6},lastMast{14,-4};
    if(inField(chartAt(lastMast,0,pad)) || !inField(chartAt(lastMast,0,lastMast))) return 1;
    return 0;
}
