#include "WallRenderer.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace spectrum {
namespace {
SDL_Vertex snowVertex(float x,float y,
                      float r,float g,float b,float a) {
    SDL_Vertex v{};
    v.position={x,y};
    v.color={r,g,b,a};
    v.tex_coord={0,0};
    return v;
}
void snowTriangle(std::vector<SDL_Vertex>& mesh,
                  SDL_Vertex a,SDL_Vertex b,SDL_Vertex c) {
    mesh.push_back(a);
    mesh.push_back(b);
    mesh.push_back(c);
}
void snowQuad(std::vector<SDL_Vertex>& mesh,
              SDL_Vertex a,SDL_Vertex b,SDL_Vertex c,SDL_Vertex d) {
    snowTriangle(mesh,a,b,c);
    snowTriangle(mesh,a,c,d);
}
}

void WallRenderer::drawSnowScreen(ScreenWindow& screen,
                                  const VisualState& state,
                                  float w,float h,float dt) {
    SDL_Renderer* renderer=screen.renderer;
    SnowField& snow=screen.snow;
    snow.resize(static_cast<int>(w),static_cast<int>(h));
    if(!screen.snowInitialized) {
        // Unique deterministic swirls per monitor rather than three copies
        // of the identical snowfall graphic.
        snow.seed^=(static_cast<std::uint32_t>(screen.role)+1u)*
                   0x9e3779b9u;
        screen.snowInitialized=true;
    }
    const bool center=screen.role==ScreenRole::Center;
    const float vu=center?
        0.5f*(state.vuLeft+state.vuRight):
        screen.role==ScreenRole::Left?state.vuLeft:state.vuRight;
    const float common=0.5f*(state.vuLeft+state.vuRight);
    // All screens get a common snowstorm; each side still follows its
    // individual music energy for flake density and fall speed.
    snow.advance(std::clamp(0.70f*vu+0.30f*common,0.0f,1.0f),
                 snowDensity_,dt,state.bassPulse);

    // Snow takes over the FULL viewport, not merely the old spectrum pane.
    SDL_SetRenderDrawColor(renderer,3,11,29,255);
    SDL_RenderClear(renderer);
    SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
    // Sparse layers of twilight cold sky give the snowflakes depth.
    for(int band=0;band<9;++band) {
        const float upper=h*band/9.0f;
        const float lower=h*(band+1)/9.0f;
        const Uint8 v=static_cast<Uint8>(band*2);
        SDL_SetRenderDrawColor(renderer,
            static_cast<Uint8>(5+v/2),static_cast<Uint8>(16+v),
            static_cast<Uint8>(38+v*2),110);
        const SDL_FRect zone{0,upper,w,lower-upper+1.0f};
        SDL_RenderFillRect(renderer,&zone);
    }
    // Broad drifting wind streaks, especially visible with loud audio.
    for(int line=0;line<12;++line) {
        const float t=static_cast<float>(line);
        const float y=h*(0.08f+t*0.076f)+
                      std::sin(snow.elapsed*0.68f+t*1.57f)*h*0.017f;
        const float from=w*std::fmod((snow.elapsed*0.036f+t*0.263f),1.0f);
        const float extent=w*(0.07f+0.07f*state.bassPulse);
        SDL_SetRenderDrawColor(renderer,105,172,218,
                               static_cast<Uint8>(9+27*snow.displayedVU));
        SDL_RenderLine(renderer,from,y,std::min(w,from+extent),y-5.0f);
    }

    // Triangulated flake sprite batch, with bright centers and translucent
    // crystalline points. Unlike Fire, snowfall is intended to occupy
    // the full monitor rather than a confined spectral plot.
    static thread_local std::vector<SDL_Vertex> flakesMesh;
    flakesMesh.clear();
    flakesMesh.reserve(SnowField::kMaxFlakes*12);
    for(const SnowFlake& f:snow.flakes) {
        const float x=f.x*w,y=f.y*h;
        if(x< -15||x>w+15||y< -15||y>h+15)continue;
        const float radius=std::clamp(f.radius,1.0f,10.0f);
        const float bright=0.78f+0.22f*f.layer;
        const float alpha=std::clamp(f.opacity,0.0f,1.0f);
        const float twinkle=0.92f+0.08f*
                 std::sin(snow.elapsed*4.0f+f.phase);
        const auto core=snowVertex(x,y,1.0f,1.0f,0.98f,
                                   alpha*twinkle);
        const auto left=snowVertex(x-radius,y,0.65f,0.84f,1.0f,
                                   alpha*0.10f);
        const auto top=snowVertex(x,y-radius*1.30f,0.65f,0.84f,1.0f,
                                  alpha*0.10f);
        const auto right=snowVertex(x+radius,y,0.65f,0.84f,1.0f,
                                    alpha*0.10f);
        const auto bottom=snowVertex(x,y+radius*1.30f,
                         0.65f,0.84f,1.0f,alpha*0.10f);
        snowTriangle(flakesMesh,core,left,top);
        snowTriangle(flakesMesh,core,top,right);
        snowTriangle(flakesMesh,core,right,bottom);
        snowTriangle(flakesMesh,core,bottom,left);
    }
    if(!flakesMesh.empty())
        SDL_RenderGeometry(renderer,nullptr,flakesMesh.data(),
                           static_cast<int>(flakesMesh.size()),nullptr,0);

    // Sample the true one-pixel snow surface rather than a coarse,
    // time-filled 192-column polygon. The physics keeps every pixel;
    // the geometry batches adjacent 1-2px strips for 60-FPS rendering.
    static thread_local std::vector<SDL_Vertex> pileMesh;
    pileMesh.clear();
    const int strip=std::max(1,(snow.viewWidth+1799)/1800);
    const int n=(snow.viewWidth+strip-1)/strip;
    pileMesh.reserve(static_cast<std::size_t>(n)*12);
    for(int i=0;i<n;++i) {
        const int px0=i*strip;
        const int px1=std::min(snow.viewWidth,(i+1)*strip);
        const float x0=static_cast<float>(px0);
        const float x1=static_cast<float>(px1);
        const float y0=h-static_cast<float>(snow.columnHeight(px0));
        const float y1=h-static_cast<float>(snow.columnHeight(px1-1));
        const float layer=std::max(2.0f,std::min(15.0f,h*0.015f));
        const auto top0=snowVertex(x0,y0,0.96f,0.99f,1.0f,0.99f);
        const auto top1=snowVertex(x1,y1,0.96f,0.99f,1.0f,0.99f);
        const auto shade0=snowVertex(x0,std::min(h,y0+layer),
                                   0.75f,0.88f,0.99f,0.99f);
        const auto shade1=snowVertex(x1,std::min(h,y1+layer),
                                   0.75f,0.88f,0.99f,0.99f);
        snowQuad(pileMesh,top0,top1,shade1,shade0);
        snowQuad(pileMesh,shade0,shade1,
                 snowVertex(x1,h,0.43f,0.67f,0.84f,0.99f),
                 snowVertex(x0,h,0.43f,0.67f,0.84f,0.99f));
    }
    if(!pileMesh.empty())
        SDL_RenderGeometry(renderer,nullptr,pileMesh.data(),
                            static_cast<int>(pileMesh.size()),nullptr,0);

    if(snow.sweeping) {
        // A luminous angled snowplow gust moves left-to-right across
        // the whole display, taking snow cover with it.
        const float front=w*snow.sweepFraction();
        const float gradientWidth=std::max(40.0f,w*0.050f);
        static thread_local std::vector<SDL_Vertex> gust;
        gust.clear();
        const float edge0=front-gradientWidth;
        const float edge1=front+gradientWidth;
        snowQuad(gust,
            snowVertex(edge0,0,0.68f,0.86f,1.0f,0.0f),
            snowVertex(edge1,0,0.91f,0.99f,1.0f,0.24f),
            snowVertex(edge1+35,h,0.91f,0.99f,1.0f,0.24f),
            snowVertex(edge0+35,h,0.68f,0.86f,1.0f,0.0f));
        SDL_RenderGeometry(renderer,nullptr,gust.data(),
                           static_cast<int>(gust.size()),nullptr,0);
        SDL_SetRenderDrawColor(renderer,212,244,255,140);
        SDL_RenderLine(renderer,front,0,front+35,h);
        for(int j=0;j<12;++j) {
            const float y=h*(j+0.5f)/12.0f;
            const float t=std::sin(snow.elapsed*7.0f+j*0.9f);
            SDL_RenderLine(renderer,front-12.0f,y,
                  std::min(w,front+40.0f+30.0f*t),y-6.0f);
        }
    }
    // Snow is a dedicated full-screen mode; its lower standard meters
    // remain readable if engineering is enabled, regardless of depth.
    if(engineeringEnabled_) {
        const SDL_FRect footer{0,h*0.82f,w,h*0.18f};
        SDL_SetRenderDrawColor(renderer,4,17,37,165);
        SDL_RenderFillRect(renderer,&footer);
        if(center) {
            const float pad=std::max(20.0f,w*0.026f);
            const float width=w-2*pad;
            drawWave(renderer,{pad,h*0.65f,width,h*0.115f},
                     state.waveLeft,{71,202,244,255});
            drawWave(renderer,{pad,h*0.77f,width,h*0.115f},
                     state.waveRight,{205,167,251,255});
            drawLevel(renderer,{pad,h*0.927f,width*0.485f,h*0.025f},
                      state.vuLeft,state.peakLeft,0,centerMirror_);
            drawLevel(renderer,{pad+width*0.515f,h*0.927f,
                                width*0.485f,h*0.025f},
                      state.vuRight,state.peakRight,0);
        }else{
            const float pad=std::max(12.0f,w*0.027f);
            const bool left=screen.role==ScreenRole::Left;
            drawWave(renderer,{pad,h*0.84f,w-2*pad,h*0.07f},
                     left?state.waveLeft:state.waveRight,
                     left?SDL_Color{71,202,244,255}:
                          SDL_Color{205,167,251,255});
            drawLevel(renderer,{pad,h*0.94f,w-2*pad,h*0.015f},
                      left?state.vuLeft:state.vuRight,
                      left?state.peakLeft:state.peakRight,0);
        }
    }
}
} // namespace spectrum
