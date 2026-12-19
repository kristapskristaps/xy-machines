#include "display.h"
namespace omniharp {
void display_reset(DisplayState& d) {
    d.header.reset();
    d.strike = 0;
    d.age = 800;
}

// Conservative advances in hundredths of an em for the player alphabet.
// Shrink only where needed, including accidentals and slash chords.
static void fit(opxy::draw::Text& t, i32 pixels, i32 room) {
    i32 width=0;
    for (u32 j=0; t.chars[j]; ++j) {
        const char ch=t.chars[j];
        if (ch=='i'||ch=='l'||ch=='j'||ch=='/'||ch==' ') width+=30;
        else if (ch=='r'||ch=='t'||ch=='f') width+=36;
        else if (ch=='W') width+=105;
        else if (ch=='M'||ch=='m'||ch=='w') width+=95;
        else if (ch=='s'||ch=='z') width+=50;
        else if (ch=='1') width+=45;
        else if (ch>='a'&&ch<='z') width+=60;
        else if (ch>='0'&&ch<='9') width+=58;
        else width+=78;
    }
    if (width*pixels*t.scale > room*100*1024)
        t.scale = room*100*1024/(width*pixels);
}

void display(DisplayState& d, const State& s, const Controls& raw,
             const opxy::draw::Input& input, Frame& f) {
    using namespace opxy::draw;
    opxy::player::Display info{};
    const Controls c=effective(s,raw);
    display(s,raw,info);
    const char* const normal[] = {"key","colour","invert","spread","genre","progression","strum","gap"};
    const char* const extra[] = {"body","oct","touch",harp(c)?"hold":"top",
                                 harp(c)?"shape":"","","","humanize"};
    if (c.shift) for (u32 i=5;i<7;++i) info.values[i][0]=0;
    page_header(d.header,input,f,c.shift ? extra : normal,info.values,4);

    // The title and value each own 60 px. The helper moves the active
    // row between slots during page changes. Fit both rows every frame.
    for (u32 slot=0; slot<16; ++slot) {
        Text& t=f.texts[slot];
        const i32 pixels = slot<4 || (slot>=8 && slot<12) ? 10 : slot<8 ? 20 : 13;
        fit(t,pixels,52);
        // Reserve room below both active baselines for g, j, p and y.
        if (slot>=4 && slot<8) {
            if (t.scale>880) t.scale=880;
            t.y-=2*unit;
        }
    }
    const u32 root = selected(s,c);
    const u32 map = mapping(c);
    const u32 pad = root ? pad_index(c,root-1) : 0;
    const u32 group = pad/8*8;
    char title[16] = {};
    if (root) {
        Controls plain = raw;
        plain.shift = 0;
        if (c.shift) display(s,plain,info);
        for (u32 i=0; i<15 && info.text[i] && info.text[i]!=' '; ++i) title[i]=info.text[i];
    } else label(title,names[choice(c.value[0],12)]);
    text(f,16,14*unit,97*unit,unit,title);
    fit(f.texts[16],26,120);
    char phrase[20]={};
    label(phrase,maps[map].name);
    if (map>=2) {
        u32 i=0;
        while(phrase[i]) ++i;
        phrase[i++]=' ';
        phrase[i++]=pad<8?'A':pad<16?'B':'+';
        phrase[i++]=' ';
        phrase[i++]=char('1'+pad%8);
        phrase[i++]='/';
        phrase[i]='8';
    } else if (!map) {
        label(phrase,pad>=12?"Song +":"Song");
    }
    text(f,17,14*unit,124*unit,unit,phrase);
    fit(f.texts[17],15,120);
    // Two rows in playing order. Show major/minor shorthand with the exact
    // voicing in the large title. Song shows the seven white keys.
    const u8 white[]={0,2,4,6,7,9,11};
    for (u32 i=0;i<8;++i) {
        char shortName[5]={};
        if (map==1) {
            if (i<s.voices) label(shortName,names[(s.previous[i]+144)%12]);
        } else if (map || i<7) {
            const u32 offset=map ? group+i : pad/12*12+white[i];
            const Chord ch=chord(c,c.lowest_key+offset);
            const char* name=names[ch.base%12];
            label(shortName,name);
            if (shapes[ch.quality].interval[1]==3 || ch.quality==Minor9 || ch.quality==Min9)
                shortName[name[1]?2:1]='m';
        }
        text(f,18+i,(13+32*(i%4))*unit,(152+33*(i/4))*unit,unit,shortName);
        fit(f.texts[18+i],15,28);
    }
    const u8 index[]={0,0,1,1,2,6,3,4,5,5,3,6};
    const u32 cursor=map ? pad%8 : index[pad%12];
    place(f,16,(root && map!=1 ? 21+32*i32(cursor%4) : -40)*unit,
          (161+33*i32(cursor/4))*unit,700,0,keep);

    const u32 key=pad%12;
    const bool black=key==1 || key==3 || key==5 || key==8 || key==10;
    place(f,17,(root ? 158+12*i32(pad)+8*i32(pad/8) : -40)*unit,
          (black?212:215)*unit,900,0,keep);

    // Physical key names stay fixed when the song is transposed.
    const char* cue = !root ? "Start on F" : pad<8 ? "B starts C#" :
                      pad<16 ? "+ starts A" : "A starts F";
    text(f,26,13*unit,215*unit,unit,map>=2 ? cue : "");
    fit(f.texts[26],13,122);

    // Time since the last note plan. Amplitude decays to exactly zero.
    // The string order is the emitted order, including downward sweeps.
    if (s.strike!=d.strike) { d.strike=s.strike; d.age=0; }
    else if (d.age<800) d.age+=clamp(input.elapsed,0,80);
    const u32 n=s.sounding<4?s.sounding:4;
    const i32 wave[]={0,4,7,8,7,4,0,-4,-7,-8,-7,-4};
    const i32 bow[]={0,5,8,9,8,5,0};
    for (u32 i=0;i<4;++i) {
        const i32 string = (s.played[i]+24-4)%24;
        const i32 x=166+12*string, y=128+string;
        const i32 age=d.age-i32(s.onset[i]);
        const bool active=i<n && age>=0;
        const i32 left=active && age<520 && !input.reduced_motion ? 520-age : 0;
        const i32 amp=left ? wave[((age/13)+3+i*5)%12]*left*(s.strength+32)/5600 : 0;
        auto& line=f.paths[i];
        line.key=u32(amp+200);
        const i32 h=62-string;
        for (i32 j=0;j<7;++j) {
            const i32 bend=amp*bow[j]*10;
            const i32 height=(j-3)*h*unit/3;
            line.points[j]={bend-600,height};
            line.points[13-j]={bend+600,height};
        }
        const bool show=active && (left || s.count || (harp(c) && input.held_notes && input.held_notes<=128));
        place(f,i,(show?x:-40)*unit,y*unit,unit,0,keep);
        place(f,12+i,(show?x:-40)*unit,(y+h-2)*unit,unit+left,0,keep);
    }
}
}
