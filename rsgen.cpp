#include "rsglyph.h"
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
#include <set>
#include <codecvt>
#include <locale>

struct Font { std::string file; int index; std::string family; int weight, width, slant; };
struct Glyph { int x, y, w, h; std::vector<unsigned char> pixels; size_t text_index; };

int main(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::cerr << "Usage: rsgen directory count seed [utf8_text_file]\n";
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
    unsigned sd_threshold=128;
    if(const char* value=std::getenv("RS_SD_THRESHOLD")){
        try {
            size_t used=0;
            auto n=std::stoul(value,&used);
            if(value[0]=='-' || value[used] || n<32 || n>255)throw std::invalid_argument("threshold");
            sd_threshold=unsigned(n);
        } catch(...) {std::cerr<<"RS_SD_THRESHOLD must be 32..255\n";return 1;}
    }
    const bool targeted=std::getenv("RS_TARGETED_CORPUS")!=nullptr;
    if(targeted && argc!=5) {std::cerr<<"RS_TARGETED_CORPUS requires a corpus file\n";return 1;}
    const std::u32string alphabet=U"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.,?!'-:[]";
    const std::u32string extra=U"ÀÁÂÄÆÇÈÉÊËÌÍÎÏÑÒÓÔÖŒÙÚÛÜŸßàáâäæçèéêëìíîïñòóôöœùúûüÿ¿¡«»’“”–—…♪♫()\";/\\&%+=#@*$€£";
    const std::u32string supplemental=U"♩♬‘‐|~_<>{}•¢¥©®™§°ẞ";
    std::wstring_convert<std::codecvt_utf8<char32_t>,char32_t> utf8;
    std::vector<std::u32string> corpus;
    if (argc==5) {
        std::ifstream input(argv[4],std::ios::binary);
        if (!input) {std::cerr<<"Cannot open text corpus\n";return 1;}
        std::string row;
        size_t rejected=0,number=0;
        while (std::getline(input,row)) {
            if (++number==1 && row.compare(0,3,"\xef\xbb\xbf")==0) row.erase(0,3);
            if (!row.empty() && row.back()=='\r') row.pop_back();
            try {
                auto t=utf8.from_bytes(row);
                if (utf8.converted()!=row.size() || t.empty() || t.size()>80 ||
                    t.find_first_not_of(alphabet+extra+(targeted?supplemental:U"")+U" ")!=std::u32string::npos ||
                    t.find_first_not_of(U" ")==std::u32string::npos) {++rejected;continue;}
                corpus.push_back(std::move(t));
            } catch (const std::range_error &) {++rejected;}
        }
        if (input.bad() || corpus.empty()) {std::cerr<<"No usable corpus lines or read error\n";return 1;}
        std::cout<<"Corpus lines="<<corpus.size()<<" skipped="<<rejected<<'\n';
    }
    std::set<std::string> excluded;
    std::ifstream config("fonts.exclude");
    if (!config) {
        std::cerr<<"Cannot open fonts.exclude (run from project directory)\n";
        return 1;
    }
    std::string line;
    while (std::getline(config,line)) {
        auto first=line.find_first_not_of(" \t\r");
        if (first==std::string::npos || line[first]=='#') continue;
        excluded.insert(line.substr(first,line.find_last_not_of(" \t\r")-first+1));
    }
    if (config.bad()) return 1;
    FT_Library ft;
    if (FT_Init_FreeType(&ft)) return 1;
    if (!FcInit()) { FT_Done_FreeType(ft); return 1; }
    FcPattern *pattern = FcPatternCreate();
    FcObjectSet *objects = FcObjectSetBuild(FC_FILE, FC_INDEX, FC_SLANT, FC_FAMILY, FC_WEIGHT, FC_WIDTH, FC_SYMBOL, FC_LANG, nullptr);
    FcFontSet *set = FcFontList(nullptr, pattern, objects);
    std::vector<Font> fonts, italics;
    if (set) for (int i=0; i<set->nfont; ++i) {
        FcChar8 *file; int index=0, slant=0;
        if (FcPatternGetString(set->fonts[i], FC_FILE, 0, &file)!=FcResultMatch) continue;
        FcPatternGetInteger(set->fonts[i], FC_INDEX, 0, &index);
        FcPatternGetInteger(set->fonts[i], FC_SLANT, 0, &slant);
        FcBool symbol=FcFalse;
        FcPatternGetBool(set->fonts[i],FC_SYMBOL,0,&symbol);
        if (symbol) continue;
        FcLangSet *langs=nullptr;
        if (FcPatternGetLangSet(set->fonts[i],FC_LANG,0,&langs)!=FcResultMatch ||
            FcLangSetHasLang(langs,reinterpret_cast<const FcChar8*>("en"))==FcLangDifferentLang) continue;
        FcChar8 *family;
        if (FcPatternGetString(set->fonts[i],FC_FAMILY,0,&family)!=FcResultMatch) continue;
        if (excluded.count(reinterpret_cast<char*>(family))) continue;
        int weight=FC_WEIGHT_REGULAR,width=FC_WIDTH_NORMAL;
        FcPatternGetInteger(set->fonts[i],FC_WEIGHT,0,&weight);
        FcPatternGetInteger(set->fonts[i],FC_WIDTH,0,&width);
        Font f{reinterpret_cast<char*>(file),index,reinterpret_cast<char*>(family),weight,width,slant};
        if (slant==FC_SLANT_ROMAN) fonts.push_back(f);
        else italics.push_back(f);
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
    std::sort(italics.begin(),italics.end(),[](const Font &a,const Font &b){
        return std::tie(a.file,a.index)<std::tie(b.file,b.index);
    });
    std::vector<Font> usable;
    for (const auto &font:fonts) {
        FT_Face face;
        if (FT_New_Face(ft,font.file.c_str(),font.index,&face)) continue;
        bool ok=FT_IS_SCALABLE(face) && !FT_Select_Charmap(face,FT_ENCODING_UNICODE);
        for (char32_t c:alphabet) if (!FT_Get_Char_Index(face,c)) ok=false;
        FT_Done_Face(face);
        if (ok) usable.push_back(font);
    }
    if (usable.empty()) { std::cerr<<"No usable fonts\n"; FT_Done_FreeType(ft); return 1; }
    std::error_code ec;
    if (!std::filesystem::create_directory(argv[1],ec)) {
        std::cerr<<"Output directory must be new\n"; FT_Done_FreeType(ft); return 1;
    }
    std::string dir=argv[1];
    std::ofstream settings(dir+"/render_settings.txt");
    settings<<"sd_threshold="<<sd_threshold<<'\n';
    if(targeted) settings<<"targeted_corpus=1\n";
    settings.close();
    if(!settings)return 1;
    std::ofstream attempts(dir+"/attempts.tsv");
    attempts<<"image\tattempt\n";
    std::ofstream labels(dir+"/labels.tsv"), inventory(dir+"/fonts.tsv"), glyph_labels(dir+"/glyphs.tsv");
    glyph_labels<<"image\ttext_index\tcodepoint\titalic\tline\tx\ty\tw\th\n";
    labels<<"image\tfont_id\tpixel_size\ttext\titalic_mask\titalic_font_id\temboldened\ttext_source\tlines\talignment\tprofile\n";
    for (size_t i=0;i<usable.size();++i) inventory<<i<<'\t'<<usable[i].file<<'\t'<<usable[i].index<<'\n';
    for (size_t i=0;i<italics.size();++i) inventory<<usable.size()+i<<'\t'<<italics[i].file<<'\t'<<italics[i].index<<'\n';
    std::mt19937 rng(seed);
    auto pick=[&](unsigned n){return rng()%n;};
    unsigned made=0;
    for (unsigned attempt=0; made<count && attempt<count*100; ++attempt) {
        unsigned profile=pick(3);
        unsigned id=pick(usable.size()), size=profile==0?14+pick(27):24+pick(77);
        const char *profile_name=profile==0?"sd_vobsub":profile==1?"hd_vobsub":"pgs";
        FT_Face face;
        if (FT_New_Face(ft,usable[id].file.c_str(),usable[id].index,&face)) continue;
        if (FT_Select_Charmap(face,FT_ENCODING_UNICODE) || FT_Set_Pixel_Sizes(face,0,size)) {
            FT_Done_Face(face); continue;
        }
        std::u32string text;
        std::string mask;
        std::string source;
        unsigned category=pick(100);
        unsigned kind=targeted?3:category<10?4:category<25?5:pick(corpus.empty()?3:4);
        if (kind==5) {
            source="ambiguity";
            const std::vector<std::u32string> samples={
                U"Vv Ww Xx Zz", U"Il1i lI1i", U"Oo0 oO0 G6",
                U"Cc Ss Kk Pp", U"rn m nn mm", U"b d p q",
                U"Wait.. then...", U"Really.... Yes.", U"..and then",
                U"Wait… or wait..", U"(Hello) [Hello]", U"i j ! : ;",
                U"5S 8B 2Z 9g", U"éèêë e ÉÈÊË", U"vv Vv VV ww Ww WW"
            };
            text=samples[pick(samples.size())];
        } else if (kind==4) {
            source="music";
            char32_t note=pick(2)?U'♪':U'♫';
            const std::u32string phrase=U"Somewhere in the night";
            switch(pick(5)) {
                case 0: text+=note;break;
                case 1: text=note+std::u32string(U"\n")+phrase;break;
                case 2: text=note+std::u32string(U" ")+phrase+U" "+note;break;
                case 3: text=note+std::u32string(U"\n")+phrase+U"\nI hear your voice";break;
                default: text=phrase+U"\n"+note;break;
            }
        } else if (kind==3) {
            text=corpus[pick(corpus.size())];source=targeted?"targeted":"corpus";
        } else if (kind==2) {
            source="invented";
            const std::u32string consonants=U"bcd fghjklmnprstvwxyz";
            const std::u32string vowels=U"aeiou";
            unsigned words=2+pick(4);
            for (unsigned j=0;j<words;++j) {
                if(j) text+=U' ';
                unsigned syllables=1+pick(4);
                for(unsigned k=0;k<syllables;++k) {
                    char32_t c=consonants[pick(consonants.size())];
                    if(c==U' ') c=U'k';
                    if(k==0 && pick(3)==0) c-=32;
                    text+=c;text+=vowels[pick(vowels.size())];
                    if(pick(5)==0) text+=U'\'';
                }
            }
        } else {
            source=kind==0?"random":"multilingual";
            unsigned len=8+pick(25);
            for(unsigned i=0;i<len;++i) {
                if(i && i+1<len && text.back()!=U' ' && pick(7)==0) text+=U' ';
                else if(kind==1 && pick(5)==0) text+=extra[pick(extra.size())];
                else text+=alphabet[pick(alphabet.size())];
            }
        }
        unsigned wanted=pick(100);
        wanted=wanted<40?1:wanted<85?2:3;
        // Split at existing spaces where possible; otherwise split random text.
        for (unsigned k=1;source!="music" && !targeted && k<wanted;++k) {
            size_t start=text.find_last_of(U'\n');
            start=start==std::u32string::npos?0:start+1;
            size_t remaining=text.size()-start;
            if (remaining<4) break;
            size_t target=start+remaining/(wanted-k+1);
            size_t best=std::u32string::npos;
            for(size_t j=start+1;j+1<text.size();++j)
                if(text[j]==U' ' && (best==std::u32string::npos ||
                    std::abs(long(j)-long(target))<std::abs(long(best)-long(target)))) best=j;
            if(best!=std::u32string::npos) text[best]=U'\n';
            else if(source!="corpus" && target>start && target<text.size()) text.insert(target,1,U'\n');
            else break;
        }
        bool covered=true;
        for(char32_t c:text) if(c!=U'\n' && !FT_Get_Char_Index(face,c)) covered=false;
        if(!covered) {FT_Done_Face(face);continue;}
        unsigned len=text.size(), italic_start=pick(len), italic_end=italic_start+1+pick(len-italic_start);
        unsigned mode=pick(3);
        for(unsigned i=0;i<len;++i)
            mask+=(mode==1 || (mode==2 && i>=italic_start && i<italic_end))?'1':'0';
        FT_Face italic=nullptr;
        int italic_id=-1;
        if (mode && pick(2)) {
            int best=100000;
            for (size_t j=0;j<italics.size();++j) {
                const auto &f=italics[j];
                if (f.family!=usable[id].family) continue;
                int score=std::abs(f.weight-usable[id].weight)+std::abs(f.width-usable[id].width);
                if (score<best) {best=score;italic_id=int(j);}
            }
            if (italic_id>=0) {
                const auto &f=italics[italic_id];
                if (FT_New_Face(ft,f.file.c_str(),f.index,&italic)) italic=nullptr;
                if (italic) {
                    bool valid=FT_IS_SCALABLE(italic) && !FT_Select_Charmap(italic,FT_ENCODING_UNICODE)
                        && !FT_Set_Pixel_Sizes(italic,0,size);
                    for (char32_t c:text) if (c!=U'\n' && !FT_Get_Char_Index(italic,c)) valid=false;
                    if (!valid) {FT_Done_Face(italic);italic=nullptr;}
                }
            }
        }
        if (!italic) italic_id=-1;
        bool heavy=pick(3)==0;
        std::vector<Glyph> glyphs;
        struct Line {size_t first,last; int left,right,top,bottom;};
        std::vector<Line> lines;
        size_t first=0;
        int pen=0,left=0,right=0,top=0,bottom=0;
        auto finish_line=[&](){
            lines.push_back({first,glyphs.size(),left,std::max(right,pen),top,bottom});
            first=glyphs.size();pen=left=right=top=bottom=0;
        };
        bool ok=true;
        for (size_t i=0;i<text.size();++i) {
            if(text[i]==U'\n') {finish_line();continue;}
            FT_Face active=(mask[i]=='1' && italic)?italic:face;
            if (FT_Load_Char(active,text[i],FT_LOAD_DEFAULT|FT_LOAD_NO_BITMAP)) {ok=false;break;}
            if (mask[i]=='1' && !italic) FT_GlyphSlot_Oblique(active->glyph);
            if (heavy) FT_GlyphSlot_Embolden(active->glyph);
            if (FT_Render_Glyph(active->glyph,FT_RENDER_MODE_NORMAL)) {ok=false;break;}
            auto g=active->glyph;
            auto &b=g->bitmap;
            if (b.width && b.rows && b.pixel_mode!=FT_PIXEL_MODE_GRAY) {ok=false;break;}
            Glyph v{pen+g->bitmap_left,-g->bitmap_top,int(b.width),int(b.rows),{},i};
            for (int y=0;y<v.h;++y) {
                const auto *row=b.buffer+(b.pitch>=0?y*b.pitch:(v.h-1-y)*(-b.pitch));
                v.pixels.insert(v.pixels.end(),row,row+v.w);
            }
            left=std::min(left,v.x);right=std::max(right,v.x+v.w);
            top=std::min(top,v.y);bottom=std::max(bottom,v.y+v.h);
            pen+=int(g->advance.x>>6);
            glyphs.push_back(std::move(v));
        }
        finish_line();
        if (italic) FT_Done_Face(italic);
        FT_Done_Face(face);
        int outline=profile==0?1+pick(2):2+pick(4);
        int pad=outline+1;
        int width=0;
        for(const auto &l:lines) width=std::max(width,l.right-l.left);
        unsigned align=pick(3);
        int gap=profile==0?3+pick(6):6+pick(11), yoff=0;
        for(const auto &l:lines) {
            int spare=width-(l.right-l.left);
            int xoff=align==0?0:align==1?spare/2:spare;
            for(size_t j=l.first;j<l.last;++j) {
                glyphs[j].x+=xoff-l.left;
                glyphs[j].y+=yoff-l.top;
            }
            yoff+=l.bottom-l.top+gap;
        }
        int w=width+2*pad,h=yoff-gap+2*pad;
        left=top=0;
        if (!ok || w>(profile==0?720:1920) || h>(profile==0?480:1080) || w<5 || h<5) continue;
        std::vector<uint8_t> coverage(size_t(w)*h,0), rgba(size_t(w)*h*4,0);
        for (const auto &g:glyphs) for(int y=0;y<g.h;++y) for(int x=0;x<g.w;++x) {
            auto &p=coverage[size_t(g.y-top+pad+y)*w+g.x-left+pad+x];
            p=std::max(p,g.pixels[size_t(y)*g.w+x]);
        }
        bool aa=pick(2);
        unsigned threshold=profile==0?sd_threshold:128;
        unsigned aa_threshold=profile==0?std::max(1u,threshold/4):32;
        
        for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
            auto p=coverage[size_t(y)*w+x];
            auto *dst=&rgba[(size_t(y)*w+x)*4];
            if(profile==2) {
                unsigned edge=0;
                for(int dy=-outline;dy<=outline;++dy) for(int dx=-outline;dx<=outline;++dx) {
                    int xx=x+dx,yy=y+dy;
                    if(xx>=0 && xx<w && yy>=0 && yy<h)
                        edge=std::max(edge,unsigned(coverage[size_t(yy)*w+xx]));
                }
                // Composite white glyph over black outline, quantized to 16 levels each.
                unsigned a=(edge+8)/17*17;
                unsigned gray=edge?((unsigned(p)*255/edge+8)/17)*17:0;
                dst[0]=dst[1]=dst[2]=a?gray:0;dst[3]=a;
            } else if(p>=threshold || (aa && p>=aa_threshold)) {
                dst[0]=dst[1]=dst[2]=p>=threshold?235:145;dst[3]=255;
            } else {
                for(int dy=-outline;dy<=outline;++dy) for(int dx=-outline;dx<=outline;++dx) {
                    int xx=x+dx,yy=y+dy;
                    if(xx>=0 && xx<w && yy>=0 && yy<h && coverage[size_t(yy)*w+xx]>=threshold) dst[3]=255;
                }
            }
        }
        std::string name="sample_"+std::to_string(made+1)+".pam";
        std::vector<rs::GlyphLabel> checked;
        for(size_t li=0;li<lines.size();++li){
            for(size_t j=lines[li].first;j<lines[li].last;++j){
                const auto& g=glyphs[j];
                if(text[g.text_index]==U' ')continue;
                if(g.w<=0||g.h<=0){ok=false;break;}
                checked.push_back({name,unsigned(g.text_index),unsigned(text[g.text_index]),
                    unsigned(mask[g.text_index]=='1'),unsigned(li),g.x+pad,g.y+pad,g.w,g.h});
            }
            if(!ok)break;
        }
        if(!ok||checked.empty())continue;
        rs::Image rendered{w,h,std::move(rgba)};
        const auto bounds=rs::line_bounds(checked);
        for(const auto& g:checked){
            const auto p=rs::line_glyph_input(rendered,g,bounds.at({g.image,g.line}));
            if(std::none_of(p.begin(),p.end(),[](uint8_t v){return v!=0;})){
                ok=false;break;
            }
        }
        if(!ok)continue;
        rgba=std::move(rendered.rgba);
        std::ofstream out(dir+"/"+name,std::ios::binary);
        out<<"P7\nWIDTH "<<w<<"\nHEIGHT "<<h<<"\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n";
        out.write(reinterpret_cast<const char*>(rgba.data()),rgba.size());
        out.close();
        if(!out) {std::cerr<<"Image write failed\n";break;}
        std::string encoded;
        for(char32_t c:text) {
            if(c==U'\n') encoded+="\\n";
            else encoded+=utf8.to_bytes(c);
        }
        labels<<name<<'\t'<<id<<'\t'<<size<<'\t'<<encoded<<'\t'<<mask<<'\t'<<(italic_id<0?-1:static_cast<int>(usable.size())+italic_id)<<'\t'<<heavy<<'\t'<<source<<'\t'<<lines.size()<<'\t'<<(align==0?"left":align==1?"center":"right")<<'\t'<<profile_name<<'\n';
        for (size_t line_index=0;line_index<lines.size();++line_index) {
            const auto &l=lines[line_index];
            for(size_t j=l.first;j<l.last;++j) {
                const auto &g=glyphs[j];
                if(g.w<=0 || g.h<=0 || text[g.text_index]==U' ') continue;
                glyph_labels<<name<<'\t'<<g.text_index<<'\t'<<uint32_t(text[g.text_index])<<'\t'<<mask[g.text_index]<<'\t'<<line_index<<'\t'<<g.x+pad<<'\t'<<g.y+pad<<'\t'<<g.w<<'\t'<<g.h<<'\n';
            }
        }
        attempts<<name<<'\t'<<attempt<<'\n';
        ++made;
    }
    labels.close();inventory.close();glyph_labels.close();attempts.close();
    FT_Done_FreeType(ft);
    std::cout<<"Usable fonts="<<usable.size()<<" samples="<<made<<" seed="<<seed<<'\n';
    return made==count && labels && inventory && glyph_labels && attempts?0:1;
}
