#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_SYNTHESIS_H
#include <fontconfig/fontconfig.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>
#include <tuple>

struct Font { std::string file; int index; };
struct Glyph { int x, y, w, h; std::vector<unsigned char> pixels; };

int main(int argc, char **argv) {
    if (argc != 4) {
        std::cerr << "Usage: rsgen directory count seed\n";
        return 1;
    }
    unsigned count, seed;
    try {
        size_t a, b;
        auto n = std::stoul(argv[2], &a);
        auto s = std::stoul(argv[3], &b);
        if (argv[2][0]=='-' || argv[3][0]=='-' || argv[2][a] || argv[3][b] ||
            !n || n > 1000000 || s > UINT32_MAX) return 1;
        count = unsigned(n); seed = unsigned(s);
    } catch (...) { return 1; }
    FT_Library ft;
    if (FT_Init_FreeType(&ft)) return 1;
    if (!FcInit()) { FT_Done_FreeType(ft); return 1; }
    FcPattern *pattern = FcPatternCreate();
    FcObjectSet *objects = FcObjectSetBuild(FC_FILE, FC_INDEX, FC_SLANT, nullptr);
    FcFontSet *set = FcFontList(nullptr, pattern, objects);
    std::vector<Font> fonts;
    if (set) for (int i=0; i<set->nfont; ++i) {
        FcChar8 *file; int index=0, slant=0;
        if (FcPatternGetString(set->fonts[i], FC_FILE, 0, &file)!=FcResultMatch) continue;
        FcPatternGetInteger(set->fonts[i], FC_INDEX, 0, &index);
        FcPatternGetInteger(set->fonts[i], FC_SLANT, 0, &slant);
        if (slant != FC_SLANT_ROMAN) continue;
        fonts.push_back({reinterpret_cast<char*>(file),index});
    }
    if (set) FcFontSetDestroy(set);
    FcObjectSetDestroy(objects);
    FcPatternDestroy(pattern);
    FcFini();
    std::sort(fonts.begin(),fonts.end(),[](const Font &a,const Font &b){
        return std::tie(a.file,a.index)<std::tie(b.file,b.index);
    });
    fonts.erase(std::unique(fonts.begin(),fonts.end(),[](const Font &a,const Font &b){
        return a.file==b.file && a.index==b.index;
    }),fonts.end());
    const std::string alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.,?!'-:[]";
    std::vector<Font> usable;
    for (const auto &font:fonts) {
        FT_Face face;
        if (FT_New_Face(ft,font.file.c_str(),font.index,&face)) continue;
        bool ok=FT_IS_SCALABLE(face) && !FT_Select_Charmap(face,FT_ENCODING_UNICODE);
        for (unsigned char c:alphabet) if (!FT_Get_Char_Index(face,c)) ok=false;
        FT_Done_Face(face);
        if (ok) usable.push_back(font);
    }
    if (usable.empty()) { std::cerr<<"No usable fonts\n"; FT_Done_FreeType(ft); return 1; }
    std::error_code ec;
    if (!std::filesystem::create_directory(argv[1],ec)) {
        std::cerr<<"Output directory must be new\n"; FT_Done_FreeType(ft); return 1;
    }
    std::string dir=argv[1];
    std::ofstream labels(dir+"/labels.tsv"), inventory(dir+"/fonts.tsv");
    labels<<"image\tfont_id\tpixel_size\ttext\titalic_mask\n";
    for (size_t i=0;i<usable.size();++i) inventory<<i<<'\t'<<usable[i].file<<'\t'<<usable[i].index<<'\n';
    std::mt19937 rng(seed);
    auto pick=[&](unsigned n){return rng()%n;};
    unsigned made=0;
    for (unsigned attempt=0; made<count && attempt<count*100; ++attempt) {
        unsigned id=pick(usable.size()), size=18+pick(15);
        FT_Face face;
        if (FT_New_Face(ft,usable[id].file.c_str(),usable[id].index,&face)) continue;
        if (FT_Select_Charmap(face,FT_ENCODING_UNICODE) || FT_Set_Pixel_Sizes(face,0,size)) {
            FT_Done_Face(face); continue;
        }
        std::string text, mask;
        unsigned len=8+pick(25), italic_start=pick(len), italic_end=italic_start+1+pick(len-italic_start);
        unsigned mode=pick(3);
        for (unsigned i=0;i<len;++i) {
            text+= (i && i+1<len && text.back()!=' ' && pick(7)==0)?' ':alphabet[pick(alphabet.size())];
            mask+= (mode==1 || (mode==2 && i>=italic_start && i<italic_end))?'1':'0';
        }
        std::vector<Glyph> glyphs;
        int pen=0,left=0,right=0,top=0,bottom=0;
        bool ok=true;
        for (size_t i=0;i<text.size();++i) {
            if (FT_Load_Char(face,(unsigned char)text[i],FT_LOAD_DEFAULT|FT_LOAD_NO_BITMAP)) {ok=false;break;}
            if (mask[i]=='1') FT_GlyphSlot_Oblique(face->glyph);
            if (FT_Render_Glyph(face->glyph,FT_RENDER_MODE_NORMAL)) {ok=false;break;}
            auto g=face->glyph;
            auto &b=g->bitmap;
            if (b.width && b.rows && b.pixel_mode!=FT_PIXEL_MODE_GRAY) {ok=false;break;}
            Glyph v{pen+g->bitmap_left,-g->bitmap_top,int(b.width),int(b.rows),{}};
            for (int y=0;y<v.h;++y) {
                const auto *row=b.buffer+(b.pitch>=0?y*b.pitch:(v.h-1-y)*(-b.pitch));
                v.pixels.insert(v.pixels.end(),row,row+v.w);
            }
            left=std::min(left,v.x);right=std::max(right,v.x+v.w);
            top=std::min(top,v.y);bottom=std::max(bottom,v.y+v.h);
            pen+=int(g->advance.x>>6);
            glyphs.push_back(std::move(v));
        }
        FT_Done_Face(face);
        int w=std::max(right,pen)-left+4,h=bottom-top+4;
        if (!ok || w>720 || h>480 || w<5 || h<5) continue;
        std::vector<uint8_t> coverage(size_t(w)*h,0), rgba(size_t(w)*h*4,0);
        for (const auto &g:glyphs) for(int y=0;y<g.h;++y) for(int x=0;x<g.w;++x) {
            auto &p=coverage[size_t(g.y-top+2+y)*w+g.x-left+2+x];
            p=std::max(p,g.pixels[size_t(y)*g.w+x]);
        }
        bool aa=pick(2);
        int outline=1+pick(2);
        for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
            auto p=coverage[size_t(y)*w+x];
            auto *dst=&rgba[(size_t(y)*w+x)*4];
            if(p>=128 || (aa && p>=32)) {
                dst[0]=dst[1]=dst[2]=p>=128?235:145;dst[3]=255;
            } else {
                for(int dy=-outline;dy<=outline;++dy) for(int dx=-outline;dx<=outline;++dx) {
                    int xx=x+dx,yy=y+dy;
                    if(xx>=0 && xx<w && yy>=0 && yy<h && coverage[size_t(yy)*w+xx]>=128) dst[3]=255;
                }
            }
        }
        std::string name="sample_"+std::to_string(made+1)+".pam";
        std::ofstream out(dir+"/"+name,std::ios::binary);
        out<<"P7\nWIDTH "<<w<<"\nHEIGHT "<<h<<"\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n";
        out.write(reinterpret_cast<const char*>(rgba.data()),rgba.size());
        out.close();
        if(!out) {std::cerr<<"Image write failed\n";break;}
        labels<<name<<'\t'<<id<<'\t'<<size<<'\t'<<text<<'\t'<<mask<<'\n';
        ++made;
    }
    labels.close();inventory.close();
    FT_Done_FreeType(ft);
    std::cout<<"Usable fonts="<<usable.size()<<" samples="<<made<<" seed="<<seed<<'\n';
    return made==count && labels && inventory?0:1;
}
