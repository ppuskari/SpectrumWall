#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>

namespace spectrum {

// Full-viewport, audio-driven snowfall. All positions/depths are normalized,
// so live monitor resizing and portrait/landscape layouts remain safe.
struct SnowFlake {
    float x=0, y=0;           // viewport fraction, screen top = 0
    float vx=0, vy=0;         // fraction per second
    float radius=2, phase=0; // size in px, eddy phase
    float opacity=0.8f, layer=0.5f;
};

struct SnowField {
    static constexpr int kColumns=192;
    static constexpr std::size_t kMaxFlakes=720;
    static constexpr float kSweepThreshold=2.0f/3.0f;
    std::vector<SnowFlake> flakes{};
    std::vector<float> depth=std::vector<float>(kColumns,0.0f);
    std::vector<float> smoothed=std::vector<float>(kColumns,0.0f);
    std::uint32_t seed=0x614a2b11u;
    float elapsed=0, spawnBudget=0, sweepTime=0;
    bool sweeping=false;
    std::uint64_t completedSweeps=0;
    float displayedVU=0;
    int viewWidth=1, viewHeight=1;

    static const char* densityName(int d) {
        switch(d) {
            case 0:return "LIGHT";
            case 1:return "NORMAL";
            case 2:return "BLIZZARD";
        }
        return "NORMAL";
    }
    float random() {
        seed=1664525u*seed+1013904223u;
        return static_cast<float>(seed>>8)*(1.0f/16777216.0f);
    }
    void resize(int w,int h) {
        // Normalized flake positions/piles survive a window resize.
        viewWidth=std::max(1,w);
        viewHeight=std::max(1,h);
    }
    float averageDepth() const {
        return std::accumulate(depth.begin(),depth.end(),0.0f)/
               static_cast<float>(kColumns);
    }
    float depthAt(float fraction) const {
        const float pos=std::clamp(fraction,0.0f,1.0f)*(kColumns-1);
        const auto lo=static_cast<int>(pos);
        const int hi=std::min(lo+1,kColumns-1);
        const float t=pos-lo;
        return std::clamp(smoothed[lo]*(1.0f-t)+smoothed[hi]*t,0.0f,1.0f);
    }
    void startSweep() {
        if(!sweeping) {
            sweeping=true;
            sweepTime=0.0f;
        }
    }
    float sweepFraction() const {
        return sweeping?std::clamp(sweepTime/3.2f,0.0f,1.0f):0.0f;
    }
    void advance(float vu,int density,float dt,float bassPulse=0.0f) {
        const float delta=std::clamp(dt,0.0f,0.10f);
        density=std::clamp(density,0,2);
        vu=std::clamp(vu,0.0f,1.0f);
        bassPulse=std::clamp(bassPulse,0.0f,1.0f);
        displayedVU=vu;
        elapsed+=delta;
        const float densityScale=density==0?0.48f:density==2?1.70f:1.0f;
        // Snow intensity, flake size and falling speed are responsive to
        // measured VU, with an ambient trickle during quiet passages.
        const float fallRate=(15.0f+150.0f*vu+40.0f*bassPulse)*densityScale;
        const float gust=0.023f*std::sin(elapsed*0.65f)+
                         0.012f*std::sin(elapsed*1.76f)+
                         0.016f*bassPulse;
        spawnBudget=std::min(24.0f,spawnBudget+fallRate*delta);
        int emitted=0;
        while(spawnBudget>=1.0f && emitted<24 &&
              flakes.size()<kMaxFlakes) {
            spawnBudget-=1.0f;
            ++emitted;
            SnowFlake f;
            f.x=random();
            f.y=-0.02f-random()*0.09f;
            f.layer=0.12f+random()*0.88f;
            f.phase=random()*6.2831853f;
            f.vx=(random()-0.5f)*0.065f;
            f.vy=(0.060f+0.15f*f.layer+
                  0.075f*vu+0.035f*bassPulse)*densityScale;
            f.radius=(1.2f+3.6f*f.layer+2.0f*vu)*
                      (0.75f+0.4f*random());
            f.opacity=0.38f+0.58f*f.layer;
            flakes.push_back(f);
        }
        if(flakes.size()==kMaxFlakes)
            spawnBudget=std::min(spawnBudget,1.0f);

        for(std::size_t i=0;i<flakes.size();) {
            auto& f=flakes[i];
            const float swirl=0.020f*std::sin(elapsed*3.2f+f.phase+
                                              f.y*7.0f);
            f.x+=delta*(f.vx+gust+swirl);
            f.y+=delta*(f.vy+0.006f*std::sin(elapsed*5.7f+f.phase));
            if(sweeping) {
                // A sideways snowplow gust pushes loose flakes away as the
                // clearing front crosses the viewport.
                const float front=sweepFraction();
                if(f.x<front+0.08f)
                    f.x+=delta*(0.23f+0.18f*front);
            }
            if(f.x>=1.05f)f.x-=1.10f;
            if(f.x< -0.05f)f.x+=1.10f;
            const float snowLine=1.0f-depthAt(f.x);
            const bool landed=f.y>=snowLine || f.y>1.05f;
            if(landed) {
                if(!sweeping) {
                    const int x=std::clamp(
                        static_cast<int>(f.x*kColumns),0,kColumns-1);
                    const float amount=(0.0011f+0.0016f*f.layer)*
                                       densityScale;
                    for(int d=-2;d<=2;++d) {
                        const int col=std::clamp(x+d,0,kColumns-1);
                        depth[col]=std::min(0.68f,depth[col]+
                                          amount/(2.0f+std::abs(d)));
                    }
                }
                flakes[i]=flakes.back();
                flakes.pop_back();
            }else ++i;
        }

        if(sweeping) {
            sweepTime+=delta;
            const float front=sweepFraction();
            // The actual pile clears left-to-right, with a bright snow
            // spray at the moving edge, rather than instantly disappearing.
            for(int col=0;col<kColumns;++col){
                const float x=(static_cast<float>(col)+0.5f)/kColumns;
                if(x<front)
                    depth[col]=std::max(0.0f,depth[col]-delta*1.5f);
            }
            if(sweepTime>=3.2f) {
                sweeping=false;
                sweepTime=0;
                std::fill(depth.begin(),depth.end(),0.0f);
                ++completedSweeps;
            }
        }else{
            // Even coverage eventually reaches the threshold; flake landings
            // make local mounds while this settling layer smooths the floor.
            const float settling=(0.00165f+0.0068f*vu)*
                                  densityScale*delta;
            for(int col=0;col<kColumns;++col) {
                const float drift=0.80f+0.20f*
                    std::sin(col*0.28f+elapsed*0.065f);
                depth[col]=std::min(0.68f,depth[col]+settling*drift);
            }
            if(averageDepth()>=kSweepThreshold-0.015f)
                startSweep();
        }
        // Diffuse the deposited layer, preventing one anomalous landing
        // from making a sharp rectangular spike.
        for(int col=0;col<kColumns;++col) {
            const float a=depth[std::max(0,col-1)];
            const float b=depth[col];
            const float c=depth[std::min(kColumns-1,col+1)];
            smoothed[col]=0.22f*a+0.56f*b+0.22f*c;
        }
    }
};

} // namespace spectrum
