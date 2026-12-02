#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <utility>
#include <vector>

namespace spectrum {

// Flying sprites use normalized positions; snow on the ground is stored in
// *physical display pixels* for one-pixel collision / one-pixel avalanches.
struct SnowFlake {
    float x=0, y=0;           // viewport fraction, screen top = 0
    float vx=0, vy=0;         // fraction per second
    float radius=2, phase=0; // visible radius in pixels
    float opacity=0.8f, layer=0.5f;
};

struct SnowField {
    static constexpr std::size_t kMaxFlakes=720;
    static constexpr float kSweepThreshold=2.0f/3.0f;
    static constexpr float kStickProbability=0.24f;
    std::vector<SnowFlake> flakes{};
    std::vector<std::uint16_t> snowPixels{}; // snow thickness per 1px column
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
        const int nextW=std::clamp(w,1,8192);
        const int nextH=std::clamp(h,1,8192);
        if(nextW==viewWidth && nextH==viewHeight &&
           static_cast<int>(snowPixels.size())==viewWidth)return;
        // Resample actual deposited pixels only on resize, preserving the
        // visible snowbank shape and approximate normalized cover depth.
        const int prevW=viewWidth,prevH=viewHeight;
        std::vector<std::uint16_t> next(static_cast<std::size_t>(nextW),0);
        if(!snowPixels.empty()) {
            for(int i=0;i<nextW;++i){
                const int source=std::clamp(
                    static_cast<int>((static_cast<float>(i)+0.5f)*prevW/nextW),
                    0,prevW-1);
                const int pixels=static_cast<int>(std::lround(
                    static_cast<float>(snowPixels[source])*nextH/prevH));
                next[i]=static_cast<std::uint16_t>(
                    std::clamp(pixels,0,maxHeightFor(nextH)));
            }
        }
        viewWidth=nextW;
        viewHeight=nextH;
        snowPixels.swap(next);
    }

    static int maxHeightFor(int height) {
        return std::max(1,static_cast<int>(std::ceil(
                   kSweepThreshold*static_cast<float>(height))));
    }

    // Open side boundaries. Only a very narrow off-screen runoff gutter
    // (about 0.5% of width, min 2px) is kept clear of accumulation.
    // Grains that enter it leave the display, rather than hitting a wall.
    int edgeRunoffPixels() const {
        return std::clamp(viewWidth/200,2,20);
    }
    bool canSettleAt(int px) const {
        const int gutter=edgeRunoffPixels();
        return px>=gutter && px<viewWidth-gutter;
    }
    int columnHeight(int px) const {
        if(snowPixels.empty())return 0;
        return snowPixels[static_cast<std::size_t>(
            std::clamp(px,0,viewWidth-1))];
    }

    std::uint64_t totalPixels() const {
        return std::accumulate(snowPixels.begin(),snowPixels.end(),
                               std::uint64_t{0});
    }

    // Actual settled pixels / total screen pixels, not a synthesized fill.
    float averageDepth() const {
        if(snowPixels.empty())return 0.0f;
        return static_cast<float>(totalPixels())/
               static_cast<float>(viewWidth*viewHeight);
    }

    float depthAt(float fraction) const {
        if(snowPixels.empty())return 0.0f;
        const float x=std::clamp(fraction,0.0f,1.0f)*(viewWidth-1);
        const int lo=static_cast<int>(x);
        const int hi=std::min(lo+1,viewWidth-1);
        const float mix=x-static_cast<float>(lo);
        return (snowPixels[static_cast<std::size_t>(lo)]*(1.0f-mix)+
                snowPixels[static_cast<std::size_t>(hi)]*mix)/
                static_cast<float>(viewHeight);
    }

    // One grain of snow occupies exactly one *screen pixel*. When a grain
    // hits a hilltop, it may stick, or roll one horizontal pixel at a time
    // down its lower neighbor until it reaches a shoulder or valley.
    // This conserves snow volume: there is no arbitrary settling fill.
    bool depositPixel(int pixelX) {
        if(snowPixels.empty()||sweeping||!canSettleAt(pixelX))
            return false;
        int x=pixelX;
        const int ceiling=maxHeightFor(viewHeight);
        constexpr int kMaxSlideSteps=512; // bounded work even on huge peaks
        for(int step=0;step<kMaxSlideSteps;++step) {
            if(!canSettleAt(x))return false;
            const int here=columnHeight(x);
            // The runoff gutter is an open drain, not a snow-supporting
            // boundary. Steep shoulders can shed grains off either side.
            const int left=canSettleAt(x-1)?columnHeight(x-1):0;
            const int right=canSettleAt(x+1)?columnHeight(x+1):0;
            const bool l=left<here;
            const bool r=right<here;
            if(!l&&!r)break;
            // Frost can adhere to an exposed crest; otherwise gravity rolls
            // it down a lower adjacent column. Bias toward a steeper drop,
            // but leave randomness for asymmetrical real-looking drifts.
            if(random()<kStickProbability)break;
            if(l&&r) {
                const float chooseLeft=left==right?0.5f:
                    (left<right?0.85f:0.15f);
                x+=random()<chooseLeft?-1:1;
            }else x+=l?-1:1;
        }
        if(!canSettleAt(x) ||
           snowPixels[static_cast<std::size_t>(x)]>=ceiling)
            return false;
        ++snowPixels[static_cast<std::size_t>(x)];
        return true;
    }

    // Land a visible flake as a disc of snow grains, proportional to the
    // *rendered flake's radius*. Each grain can settle or travel separately.
    // No broad artificial deposits over coarse columns.
    int depositFlake(float fraction,float radius) {
        if(snowPixels.empty()||sweeping)return 0;
        const float r=std::clamp(radius,0.6f,10.0f);
        const int grains=std::clamp(
            static_cast<int>(std::lround(3.14159265f*r*r*0.52f)),1,164);
        // Grains outside the viewport, or beyond an open snow edge, are
        // lost; they must never be clamped onto column zero / width-1.
        if(fraction<0.0f||fraction>=1.0f)return 0;
        const int center=static_cast<int>(fraction*viewWidth);
        int accepted=0;
        for(int i=0;i<grains;++i) {
            // Uniform area sampling across the flake's small round footprint.
            const float distance=std::sqrt(random())*r;
            const float angle=6.283185307f*random();
            const int dx=static_cast<int>(std::lround(
                std::cos(angle)*distance));
            if(depositPixel(center+dx))++accepted;
        }
        return accepted;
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
        const float fallRate=(15.0f+150.0f*vu+
                              40.0f*bassPulse)*densityScale;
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
            const float swirl=0.020f*std::sin(
                elapsed*3.2f+f.phase+f.y*7.0f);
            f.x+=delta*(f.vx+gust+swirl);
            f.y+=delta*(f.vy+0.006f*
                std::sin(elapsed*5.7f+f.phase));
            if(sweeping) {
                const float front=sweepFraction();
                if(f.x<front+0.08f)
                    f.x+=delta*(0.23f+0.18f*front);
            }
            // Snow drifting completely outside a monitor exits; the old
            // wraparound recycled edge flakes into the opposite wall.
            if(f.x>1.05f || f.x< -0.05f) {
                flakes[i]=flakes.back();
                flakes.pop_back();
                continue;
            }
            const int pixelX=std::clamp(
                static_cast<int>(f.x*viewWidth),0,viewWidth-1);
            const float snowLine=1.0f-
                 static_cast<float>(columnHeight(pixelX))/viewHeight;
            // The visible outer edge touches the pile before the sprite's
            // center does; no flake disappears mysteriously inside a drift.
            const bool landed=f.y+f.radius/viewHeight>=snowLine ||
                              f.y>1.05f;
            if(landed) {
                if(!sweeping && f.x>=0.0f && f.x<1.0f)
                    depositFlake(f.x,f.radius);
                flakes[i]=flakes.back();
                flakes.pop_back();
            }else ++i;
        }

        if(sweeping) {
            sweepTime+=delta;
            const int cleared=std::clamp(
                static_cast<int>(std::ceil(sweepFraction()*viewWidth)),
                0,viewWidth);
            std::fill(snowPixels.begin(),snowPixels.begin()+cleared,0);
            if(sweepTime>=3.2f) {
                sweeping=false;
                sweepTime=0.0f;
                std::fill(snowPixels.begin(),snowPixels.end(),0);
                ++completedSweeps;
            }
        }else if(!snowPixels.empty()) {
            // Only real deposited grains grow the snowpack. Start the
            // sweeping gust when a real peak reaches 2/3 viewport height.
            const int peak=*std::max_element(snowPixels.begin(),
                                              snowPixels.end());
            if(peak>=maxHeightFor(viewHeight))startSweep();
        }
    }
};

} // namespace spectrum
