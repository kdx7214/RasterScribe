#include "../rsglyph.h"
#include <filesystem>
#include <iostream>
#include <set>

int main(int argc,char** argv){
    try{
        if(argc!=3)throw std::runtime_error("Usage: rswords synthetic_directory new_output_directory");
        std::string src=argv[1],dst=argv[2];
        std::ifstream in(src+"/labels.tsv");
        std::string row;
        if(!std::getline(in,row)||row!="image\tfont_id\tpixel_size\ttext\titalic_mask\titalic_font_id\temboldened\ttext_source\tlines\talignment\tprofile")
            throw std::runtime_error("Invalid caption manifest");
        struct Caption{std::string font,italic_font,profile;};
        std::map<std::string,Caption> captions;
        while(std::getline(in,row)){
            std::vector<std::string> f;
            std::istringstream s(row);
            std::string v;
            while(std::getline(s,v,'\t'))f.push_back(v);
            if(f.size()!=11||!captions.emplace(f[0],Caption{f[1],f[5],f[10]}).second)
                throw std::runtime_error("Invalid caption row");
        }
        if(in.bad())throw std::runtime_error("Caption read failed");
        auto glyphs=rs::read_labels(src);
        if(!std::filesystem::create_directory(dst))throw std::runtime_error("Output directory must be new");
        std::ofstream labels(dst+"/words.tsv");
        labels<<"image\tcaption\tfont_id\titalic_font_id\tprofile\tformat\tfirst_index\tlast_index\n";
        std::map<std::string,unsigned> counts;
        std::string loaded;
        rs::Image im;
        unsigned id=0;
        for(size_t a=0;a<glyphs.size();){
            size_t b=a+1;
            while(b<glyphs.size()&&glyphs[b].image==glyphs[a].image&&
                glyphs[b].line==glyphs[a].line&&glyphs[b].index==glyphs[b-1].index+1)++b;
            const auto& g=glyphs[a];
            const auto& c=captions.at(g.image);
            if(c.profile=="sd_vobsub"||c.profile=="hd_vobsub"){
                if(loaded!=g.image){im=rs::read_pam(src+"/"+g.image);loaded=g.image;}
                int l=im.w,t=im.h,r=0,d=0;
                bool regular=false,italic=false;
                for(size_t j=a;j<b;++j){
                    const auto& q=glyphs[j];
                    if(q.x<0||q.y<0||q.x>=im.w||q.y>=im.h||q.w>im.w-q.x||q.h>im.h-q.y)
                        throw std::runtime_error("Glyph outside caption");
                    l=std::min(l,q.x);t=std::min(t,q.y);
                    r=std::max(r,q.x+q.w);d=std::max(d,q.y+q.h);
                    regular|=q.italic==0;italic|=q.italic==1;
                }
                std::string format=regular&&italic?"mixed":italic?"italic":"regular";
                std::string name="word_"+std::to_string(++id)+".pam";
                std::ofstream out(dst+"/"+name,std::ios::binary);
                out<<"P7\nWIDTH "<<r-l<<"\nHEIGHT "<<d-t<<"\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n";
                for(int y=t;y<d;++y)
                    out.write(reinterpret_cast<const char*>(&im.rgba[(size_t(y)*im.w+l)*4]),size_t(r-l)*4);
                out.close();
                if(!out)throw std::runtime_error("Word image write failed");
                labels<<name<<'\t'<<g.image<<'\t'<<c.font<<'\t'<<c.italic_font<<'\t'<<c.profile<<'\t'<<format<<'\t'<<g.index<<'\t'<<glyphs[b-1].index<<'\n';
                ++counts[c.profile+" "+format];
            }
            a=b;
        }
        labels.close();
        if(!labels)throw std::runtime_error("Manifest write failed");
        for(const auto& p:counts)std::cout<<p.first<<": "<<p.second<<'\n';
        std::cout<<"Total word regions: "<<id<<'\n';
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
