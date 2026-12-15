#include "../display.cpp"
#include <cstdio>
int main(int argc, char**) {
    using namespace genpress;
    for(int test=0;test<12;++test) {
        DisplayState state{};
        display_reset(state);
        opxy::draw::LevelsInput in{};
        in.elapsed=33; in.track=14; in.levels.available=1;
        in.levels.output_left=168000000;
        for(int i=0;i<8;i++) in.slots[i]=test>=8 ? 2147483647 : test>=4 ? 0 : (i+3)*146000000;
        in.slots[4]=(test%4)*536870912+268435456;
        for(int i=0;i<4;i++)in.shown[i]=i+4*(test%2);
        Frame f{};
        for(int i=0;i<10;i++) {
            display(state,in,f);
            if(!opxy::draw::valid(f)) return 1;
        }
        if(argc>1) {
            for(auto& n:f.nodes) std::printf("%d %d %d %d %d\n",n.x,n.y,n.scale,n.cos,n.sin);
            for(auto& t:f.texts) std::printf("%d %d %d %s\n",t.x,t.y,t.scale,t.chars);
        }
        in.reduced_motion=1;
        display(state,in,f);
        if(state.phase || state.level || !opxy::draw::valid(f))return 2;
    }
}
