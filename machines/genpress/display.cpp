#include "display.h"
#include "panel.h"
namespace genpress {
using opxy::i32;
using opxy::u32;
inline void display_reset(DisplayState& s) { s.header.reset(); s.phase=s.level=0; }
inline void display(DisplayState& s, const opxy::draw::LevelsInput& in, Frame& frame) {
    using namespace opxy::draw;
    const char* const names[]={"wow","flutter","drive","wear","model","squeeze","noise","dry"};
    const char* const models[]={"clean","vinyl","cass","dub"};
    char values[8][header_capacity]={};
    i32 a[8];
    for(u32 i=0;i<8;++i){
        header_amount(values[i],header_capacity,in.slots[i]);
        a[i]=clamp(in.slots[i]>>21,0,1023);
    }
    const i32 model=a[4]>>8;
    copy(values[4],header_capacity,models[model]);
    page_header(s.header,in,frame,names,values,0);
    const i32 l=in.levels.output_left>>18,r=in.levels.output_right>>18;
    const i32 peak=in.levels.available && !in.reduced_motion ? clamp(l>r?l:r,0,1024) : 0;
    s.level=peak>s.level ? peak : s.level*3/4;
    if(in.reduced_motion) s.level=s.phase=0;
    if(s.level>4) s.phase=(s.phase+2*clamp(in.elapsed,0,102))%3600;
    const i32 wobble=s.level>4 ? sine(s.phase)*a[0]/256 : 0;
    const i32 roll=s.phase+a[0]+(s.level>4?sine(s.phase*7)*a[1]/8192:0);
    const bool record=model==1;
    i32 scratch=0,dust=0,bars=0;
    static_assert(sizeof(parts)/sizeof(parts[0])+8==Frame::node_count,"node budget");
    for(u32 i=8;i<Frame::node_count;++i){
        const Part& part=parts[i-8];
        i32 x=part.x*unit,y=part.y*unit,t=0;
        bool show=true;
        switch(part.kind) {
        case 1: show=record; break;
        case 2: show=record; t=roll; x+=wobble; break;
        case 3: show=record; t=85+a[0]/5+wobble/96; break;
        case 4: show=!record; break;
        case 5: show=!record; y+=(model==3?6:0)*unit; break;
        case 6: show=!record; t=roll+a[1]; break;
        case 7: show=!record; t=roll*2-a[1]; break;
        case 8: show=a[3]>64+scratch++*128; t=300+i*71; break;
        case 9: show=a[6]>40+dust++*85; break;
        case 10: t=-530+700*a[2]/1024+clamp(s.level*(1300-a[5])/2048,0,360); break;
        case 11: show=a[5]>56+bars++*112; break;
        case 12: x+=82*a[7]; break;
        case 13: x+=22*unit*model; break;
        }
        if(!show) hide(frame,i);
        else {
            place(frame,i,x,y,unit,0,keep);
            if(t) turn(frame,i,rotation(t));
        }
    }
}
}
