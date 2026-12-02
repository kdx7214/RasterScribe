#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <map>
#include <cmath>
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
struct LineBounds {int top,bottom,max_width;};
using Lines=std::map<std::pair<std::string,unsigned>,LineBounds>;
inline Lines line_bounds(const std::vector<GlyphLabel>& labels) {
    Lines lines;
    for(const auto& g:labels) {
        auto p=lines.emplace(std::make_pair(g.image,g.line),LineBounds{g.y,g.y+g.h,g.w});
        auto& b=p.first->second;
        b.top=std::min(b.top,g.y);b.bottom=std::max(b.bottom,g.y+g.h);
        b.max_width=std::max(b.max_width,g.w);
    }
    return lines;
}
inline std::array<uint8_t,input_size*input_size> line_glyph_input(
        const Image& im,const GlyphLabel& g,const LineBounds& b) {
    if(g.x<0||g.y<0||g.w<=0||g.h<=0||g.x>=im.w||g.y>=im.h||
       g.w>im.w-g.x||g.h>im.h-g.y||b.top>g.y||b.bottom<g.y+g.h)
        throw std::runtime_error("Invalid line geometry: "+g.image);
    const double scale=44.0/std::max(b.bottom-b.top,b.max_width);
    const double left=(48-g.w*scale)/2;
    const double top=(48-(b.bottom-b.top)*scale)/2+(g.y-b.top)*scale;
    std::array<uint8_t,input_size*input_size> result{};
    for(int j=0;j<48;++j)for(int i=0;i<48;++i){
        int x=int(std::floor((i+0.5-left)/scale));
        int y=int(std::floor((j+0.5-top)/scale));
        if(x<0||y<0||x>=g.w||y>=g.h)continue;
        const auto* p=&im.rgba[(size_t(g.y+y)*im.w+g.x+x)*4];
        unsigned luminance=(77u*p[0]+150u*p[1]+29u*p[2])/256;
        result[j*48+i]=p[3]&&luminance>=64?255:0;
    }
    // Preserve thin foreground strokes that nearest-neighbor downsampling
    // might otherwise miss. Project every foreground source pixel as well.
    if(scale<1.0)for(int y=0;y<g.h;++y)for(int x=0;x<g.w;++x){
        const auto* p=&im.rgba[(size_t(g.y+y)*im.w+g.x+x)*4];
        unsigned luminance=(77u*p[0]+150u*p[1]+29u*p[2])/256;
        if(p[3]&&luminance>=64){
            int i=int(std::floor(left+(x+0.5)*scale));
            int j=int(std::floor(top+(y+0.5)*scale));
            if(i>=0&&i<48&&j>=0&&j<48)result[j*48+i]=255;
        }
    }
    return result;
}
}
