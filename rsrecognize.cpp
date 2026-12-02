#include "rsnet.h"
#include "rsglyph.h"
#include "rsnormalize.h"
#include <filesystem>
#include <iostream>
#include <set>
namespace fs=std::filesystem;
int main(int argc,char**argv){
    if(argc!=4){std::cerr<<"Usage: rsrecognize model.pt config.txt dataset\n";return 1;}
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
