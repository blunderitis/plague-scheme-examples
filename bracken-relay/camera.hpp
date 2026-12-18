#pragma once
#include <algorithm>
#include <cmath>
#include <array>

struct Point { float x, z; }; // East and north on the island.
struct Pixel { float x, y; }; // Chart coordinates, measured from the top left.
inline constexpr int chartWidth=1000, chartHeight=640, fieldTop=62, fieldBottom=597;
inline constexpr float horizon=325, unit=46;
inline const float cy=std::cos(.24f), sy=std::sin(.24f), cp=std::cos(.72f), sp=std::sin(.72f);

struct Viewport {
    int x,y,w,h;
    Pixel chart(float mouseX,float mouseY) const {
        return {(mouseX-x)*chartWidth/w,(mouseY-y)*chartHeight/h};
    }
};
inline Viewport fitChart(int w,int h) {
    float scale=std::min(w/float(chartWidth),h/float(chartHeight));
    int vw=std::max(1,int(std::lround(chartWidth*scale))), vh=std::max(1,int(std::lround(chartHeight*scale)));
    return {(w-vw)/2,(h-vh)/2,vw,vh};
}
inline bool inField(Pixel p) {
    return p.x>=0 && p.x<chartWidth && p.y>=fieldTop && p.y<fieldBottom;
}
inline Pixel confineReticle(Pixel p) {
    // Keep the entire crosshair inside the playfield.
    return {std::clamp(p.x,17.f,chartWidth-18.f),std::clamp(p.y,fieldTop+12.f,fieldBottom-21.f)};
}
inline Point walkDirection(float right,float up) { return {cy*right-sy*up,sy*right+cy*up}; }
inline Pixel chartAt(Point p,float elevation,Point camera) {
    float x=p.x-camera.x, z=p.z-camera.z;
    return {chartWidth*.5f+(cy*x+sy*z)*unit,horizon-(sp*(-sy*x+cy*z)+cp*elevation)*unit};
}
inline Point aimAt(Pixel p,float elevation,Point camera) {
    Point offset=walkDirection((p.x-chartWidth*.5f)/unit,((horizon-p.y)/unit-cp*elevation)/sp);
    return {camera.x+offset.x,camera.z+offset.z};
}

struct Sight { int heading; Point ground; };
inline Sight pickSight(const std::array<Point,32>& directions,Point player,float height,
                       int facing,Pixel cursor,Point camera) {
    Point raw=aimAt(confineReticle(cursor),height,camera);
    float dx=raw.x-player.x, dz=raw.z-player.z, range=std::hypot(dx,dz);
    int heading=facing;
    if(range>.001f) {
        float best=-range-1;
        for(int i=0;i<32;++i) {
            float score=dx*directions[i].x+dz*directions[i].z;
            if(score>best) { best=score; heading=i; }
        }
    }
    Point dir=directions[heading];
    Pixel start=chartAt(player,height,camera);
    Pixel end=chartAt({player.x+range*dir.x,player.z+range*dir.z},height,camera);
    Pixel bound=confineReticle(end);
    // Shorten the ray at a HUD or window edge. Preserve its bearing.
    float fraction=1;
    if(end.x!=bound.x && end.x!=start.x) fraction=std::min(fraction,(bound.x-start.x)/(end.x-start.x));
    if(end.y!=bound.y && end.y!=start.y) fraction=std::min(fraction,(bound.y-start.y)/(end.y-start.y));
    Pixel reticle{start.x+fraction*(end.x-start.x),start.y+fraction*(end.y-start.y)};
    return {heading,aimAt(reticle,0,camera)};
}
