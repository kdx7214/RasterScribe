#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace rs {
constexpr int input_size=48;
struct Image {
    int w=0,h=0;
    std::vector<uint8_t> rgba;
};
struct GlyphLabel {
    std::string image;
    unsigned index,codepoint,italic,line;
    int x,y,w,h;
};
inline Image read_pam(const std::string &path) {
    std::ifstream in(path,std::ios::binary);
    std::string line;
    Image im;
    int depth=0,maxval=0;
    bool end=false;
    if (!std::getline(in,line) || line!="P7") throw std::runtime_error("Invalid PAM: "+path);
    while(std::getline(in,line)) {
        if(line=="ENDHDR") {end=true;break;}
        std::istringstream row(line);
        std::string key;row>>key;
        if(key=="WIDTH") row>>im.w;
        else if(key=="HEIGHT") row>>im.h;
        else if(key=="DEPTH") row>>depth;
        else if(key=="MAXVAL") row>>maxval;
    }
    if(!end || im.w<1 || im.h<1 || im.w>16384 || im.h>16384 || depth!=4 || maxval!=255)
        throw std::runtime_error("Unsupported PAM: "+path);
    im.rgba.resize(size_t(im.w)*im.h*4);
    if(!in.read(reinterpret_cast<char*>(im.rgba.data()),im.rgba.size()))
        throw std::runtime_error("Truncated PAM: "+path);
    return im;
}
inline std::vector<GlyphLabel> read_labels(const std::string &dir) {
    std::ifstream in(dir+"/glyphs.tsv");
    std::string line;
    if(!std::getline(in,line) || line!="image\ttext_index\tcodepoint\titalic\tline\tx\ty\tw\th")
        throw std::runtime_error("Invalid glyph manifest");
    std::vector<GlyphLabel> labels;
    while(std::getline(in,line)) {
        GlyphLabel g{};
        std::istringstream row(line);
        std::string extra;
        if(!(row>>g.image>>g.index>>g.codepoint>>g.italic>>g.line>>g.x>>g.y>>g.w>>g.h) ||
           (row>>extra) || g.italic>1 || g.codepoint>0x10ffff ||
           (g.codepoint>=0xd800 && g.codepoint<=0xdfff) || g.w<=0 || g.h<=0)
            throw std::runtime_error("Invalid glyph row: "+line);
        labels.push_back(g);
    }
    if(in.bad() || labels.empty()) throw std::runtime_error("Empty or unreadable glyph manifest");
    return labels;
}
inline std::array<uint8_t,input_size*input_size> glyph_input(const Image &im,const GlyphLabel &g) {
    if(g.x<0 || g.y<0 || g.w<=0 || g.h<=0 || g.x>=im.w || g.y>=im.h ||
       g.w>im.w-g.x || g.h>im.h-g.y) throw std::runtime_error("Glyph outside image: "+g.image);
    // Include nearby outline pixels; leave a black border in the normalized input.
    int margin=std::max(2,(std::max(g.w,g.h)+7)/8);
    int x=std::max(0,g.x-margin),y=std::max(0,g.y-margin);
    int w=std::min(im.w,g.x+g.w+margin)-x,h=std::min(im.h,g.y+g.h+margin)-y;
    int longest=std::max(w,h);
    int dw=std::max(1,(w*(input_size-4)+longest/2)/longest);
    int dh=std::max(1,(h*(input_size-4)+longest/2)/longest);
    std::array<uint8_t,input_size*input_size> result{};
    for(int j=0;j<dh;++j) for(int i=0;i<dw;++i) {
        int sx=x+(2*i+1)*w/(2*dw),sy=y+(2*j+1)*h/(2*dh);
        const auto *p=&im.rgba[(size_t(sy)*im.w+sx)*4];
        // Initial bright-foreground mask: reject transparent and dark outline pixels.
        unsigned luminance=(77u*p[0]+150u*p[1]+29u*p[2])/256;
        result[(j+(input_size-dh)/2)*input_size+i+(input_size-dw)/2]=
            p[3] && luminance>=64?255:0;
    }
    return result;
}
}
