#include "rsnet.h"
#include "rsglyph.h"
#include "rsnormalize.h"
#include <filesystem>
#include <iostream>
#include <set>
#include <codecvt>
#include <locale>
namespace fs=std::filesystem;
int main(int argc,char**argv){
    if(argc<4 || (argc>4 && std::string(argv[3])!="--images" && std::string(argv[3])!="--gaps")){std::cerr<<"Usage: rsrecognize model.pt config.txt dataset OR rsrecognize model.pt config.txt --images|--gaps image.pam ...\n";return 1;}
    try{
        std::ifstream cfg(argv[2]);
        std::string row;
        for(int i=0;i<3;++i)if(!std::getline(cfg,row))throw std::runtime_error("Invalid config");
        if(!std::getline(cfg,row)||row.rfind("architecture=cnn1 ",0)!=0)
            throw std::runtime_error("Unsupported architecture");
        bool line=false;
        std::vector<unsigned> codes;
        while(std::getline(cfg,row)){
            if(row=="preprocessing=line-v1"&&codes.empty()){line=true;continue;}
            std::istringstream in(row);
            unsigned cp;size_t idx;std::string extra;
            if(!(in>>cp>>idx)||idx!=codes.size()||cp>0x10ffff||(in>>extra))
                throw std::runtime_error("Invalid class mapping");
            codes.push_back(cp);
        }
        if(codes.empty())throw std::runtime_error("Empty vocabulary");
        torch::set_num_threads(4);
        Net model(codes.size());
        torch::load(model,std::string(argv[1]));
        model->eval();torch::NoGradGuard guard;
        if(std::string(argv[3])=="--images" || std::string(argv[3])=="--gaps"){
            bool gaps=std::string(argv[3])=="--gaps";
            if(argc<5)throw std::runtime_error("No images supplied");
            std::wstring_convert<std::codecvt_utf8<char32_t>,char32_t> utf8;
            for(int arg=4;arg<argc;++arg){
                auto im=rs::read_pam(argv[arg]);
                auto ink=[&](int x,int y){
                    const auto* p=&im.rgba[(size_t(y)*im.w+x)*4];
                    return p[3]&&(77u*p[0]+150u*p[1]+29u*p[2])/256>=64;
                };
                std::vector<int> rows(im.h);
                for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x)rows[y]+=ink(x,y);
                std::cout<<argv[arg]<<'\n';
                for(int top=0;top<im.h;){
                    if(!rows[top]){++top;continue;}
                    int bottom=top+1;
                    // Bridge small blank row gaps, e.g. detached accents.
                    int bridge=std::max(1,im.h/40);
                    for(int y=bottom;y<im.h&&y-bottom<=bridge;++y)if(rows[y])bottom=y+1;
                    std::vector<int> cols(im.w);
                    for(int x=0;x<im.w;++x)for(int y=top;y<bottom;++y)cols[x]+=ink(x,y);
                    std::vector<rs::GlyphLabel> glyphs;
                    for(int x=0;x<im.w;){
                        if(!cols[x]){++x;continue;}
                        int right=x+1;while(right<im.w&&cols[right])++right;
                        int a=bottom,b=top;
                        for(int i=x;i<right;++i)for(int y=top;y<bottom;++y)if(ink(i,y)){a=std::min(a,y);b=std::max(b,y+1);}
                        glyphs.push_back({argv[arg],0,0,0,0,x,a,right-x,b-a});
                        x=right;
                    }
                    if(!glyphs.empty()){
                        rs::LineBounds bounds{top,bottom,0};
                        for(auto& g:glyphs)bounds.max_width=std::max(bounds.max_width,g.w);
                        std::vector<uint8_t> pixels;
                        for(auto& g:glyphs){
                            auto p=line?rs::line_glyph_input(im,g,bounds):rs::glyph_input(im,g);
                            pixels.insert(pixels.end(),p.begin(),p.end());
                        }
                        auto input=torch::from_blob(pixels.data(),{int64_t(glyphs.size()),1,48,48},torch::kUInt8).to(torch::kFloat32)/255;
                        auto out=model->forward(input);
                        auto pc=out.first.argmax(1),pi=out.second.argmax(1);
                        if(gaps){
                            std::cout<<"Line height="<<bottom-top<<"\ncharacter\tx\twidth\tgap\titalic\n";
                            for(size_t i=0;i<glyphs.size();++i){
                                const auto& g=glyphs[i];
                                std::cout<<utf8.to_bytes(char32_t(codes.at(pc[i].item<int64_t>())))<<'\t'<<g.x<<'\t'<<g.w<<'\t';
                                if(i)std::cout<<g.x-glyphs[i-1].x-glyphs[i-1].w;else std::cout<<"-";
                                std::cout<<'\t'<<pi[i].item<int64_t>()<<'\n';
                            }
                        }
                        bool italic=false;
                        int prev=-1;
                        for(size_t i=0;i<glyphs.size();++i){
                            auto& g=glyphs[i];
                            if(prev>=0&&g.x-prev>=std::max(2,(2*(bottom-top)+4)/5))std::cout<<' ';
                            bool next=pi[i].item<int64_t>()!=0;
                            if(next!=italic){std::cout<<(next?"<i>":"</i>");italic=next;}
                            std::cout<<utf8.to_bytes(char32_t(codes.at(pc[i].item<int64_t>())));
                            prev=g.x+g.w;
                        }
                        if(italic)std::cout<<"</i>";
                        std::cout<<'\n';
                    }
                    top=bottom;
                }
            }
            return 0;
        }
        std::string dir=argv[3];
        auto labels=rs::read_labels(dir);
        auto lines=rs::line_bounds(labels);
        std::ifstream split(fs::path(argv[2]).parent_path()/"split.tsv");
        if(!std::getline(split,row)||row!="index\tsplit")throw std::runtime_error("Invalid split");
        std::vector<size_t> val;
        std::set<size_t> used;
        size_t idx;std::string kind;
        while(split>>idx>>kind){
            if(idx>=labels.size()||!used.insert(idx).second||(kind!="train"&&kind!="validation"))
                throw std::runtime_error("Invalid split row");
            if(kind=="validation")val.push_back(idx);
        }
        if(val.empty())throw std::runtime_error("No validation glyphs");
        rs::Image im;std::string current;
        size_t correct=0,italics=0,both=0;
        for(size_t i=0;i<val.size();i+=32){
            size_t end=std::min(i+32,val.size());
            std::vector<uint8_t> pixels;
            for(size_t j=i;j<end;++j){
                const auto& g=labels[val[j]];
                if(current!=g.image){im=rs::read_pam(dir+"/"+g.image);current=g.image;}
                auto p=line?rs::line_glyph_input(im,g,lines.at({g.image,g.line})):rs::glyph_input(im,g);
                pixels.insert(pixels.end(),p.begin(),p.end());
            }
            auto x=torch::from_blob(pixels.data(),{int64_t(end-i),1,48,48},torch::kUInt8).to(torch::kFloat32)/255;
            auto out=model->forward(x);
            auto pc=out.first.argmax(1),pi=out.second.argmax(1);
            for(size_t j=i;j<end;++j){
                const auto& g=labels[val[j]];
                bool c=codes.at(pc[j-i].item<int64_t>())==rs::normalize_codepoint(g.codepoint);
                bool t=pi[j-i].item<int64_t>()==g.italic;
                correct+=c;italics+=t;both+=c&&t;
            }
        }
        std::cout<<"Validation glyphs="<<val.size()<<" preprocessing="<<(line?"line":"glyph")
                 <<" character="<<100.0*correct/val.size()<<"% italic="<<100.0*italics/val.size()
                 <<"% both="<<100.0*both/val.size()<<"%\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
