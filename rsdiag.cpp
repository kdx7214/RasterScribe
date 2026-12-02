#include "rsnormalize.h"
#include "rsglyph.h"
#include <iomanip>
#include <set>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

static std::vector<std::string> fields(const std::string &s) {
    std::vector<std::string> out; std::istringstream in(s); std::string v;
    while(std::getline(in,v,'\t')) out.push_back(v);
    return out;
}
static std::string cp(const std::string &s) {
    unsigned long v=std::stoul(s); std::ostringstream o;
    o<<"U+"<<std::uppercase<<std::hex;
    if(v<=0xffff)o.width(4);else o.width(6);
    o.fill('0');o<<v;
    if(v>=32&&v<127)o<<" ("<<char(v)<<")";
    return o.str();
}
static void show(const std::string &title,const std::map<std::string,unsigned> &counts) {
    std::vector<std::pair<std::string,unsigned>> rows(counts.begin(),counts.end());
    std::sort(rows.begin(),rows.end(),[](const auto&a,const auto&b){return a.second>b.second;});
    std::cout<<"\n"<<title<<"\n";
    for(size_t i=0;i<std::min<size_t>(30,rows.size());++i)
        std::cout<<rows[i].second<<"\t"<<rows[i].first<<"\n";
}
int main(int argc,char **argv) {
    if(argc!=4){std::cerr<<"Usage: rsdiag dataset run_directory epoch\n";return 1;}
    try {
        const std::string dir=argv[1],run=argv[2],epoch=argv[3];
        struct Meta {std::string font,size,italic,bold;};
        std::map<std::string,Meta> meta;
        std::ifstream labels(dir+"/labels.tsv");std::string line;
        if(!std::getline(labels,line)||line!="image\tfont_id\tpixel_size\ttext\titalic_mask\titalic_font_id\temboldened\ttext_source\tlines\talignment\tprofile")
            throw std::runtime_error("Unsupported labels.tsv header");
        while(std::getline(labels,line)){
            auto f=fields(line);if(f.size()!=11)throw std::runtime_error("Malformed labels.tsv row");
            meta[f[0]]={f[1],f[2],f[4],f[6]};
        }
        if(labels.bad())throw std::runtime_error("Error reading labels.tsv");
        struct Rate {unsigned count=0, errors=0, italic_errors=0;};
        std::map<std::string,Rate> rates;
        auto glyphs=rs::read_labels(dir);
        std::ifstream split(run+"/split.tsv");
        if(!std::getline(split,line)||line!="index\tsplit")
            throw std::runtime_error("Invalid split.tsv header");
        std::set<std::pair<std::string,unsigned>> validation;
        std::set<size_t> seen;
        while(std::getline(split,line)){
            auto f=fields(line);
            if(f.size()!=2 || (f[1]!="train" && f[1]!="validation"))
                throw std::runtime_error("Invalid split row");
            size_t pos=0,i=std::stoull(f[0],&pos);
            if(pos!=f[0].size()||i>=glyphs.size()||!seen.insert(i).second)
                throw std::runtime_error("Invalid or duplicate split index");
            if(f[1]!="validation")continue;
            const auto& g=glyphs[i];
            if(!validation.emplace(g.image,g.index).second)
                throw std::runtime_error("Duplicate validation glyph");
            ++rates[meta.at(g.image).font].count;
        }
        if(split.bad()||validation.empty())throw std::runtime_error("Empty or unreadable validation split");
        std::ifstream failures(run+"/failures_"+epoch+".tsv");
        if(!std::getline(failures,line)) throw std::runtime_error("Empty failure report");
        const bool modern=line=="image\tindex\texpected_original\texpected_normalized\tpredicted\titalic_expected\titalic_predicted";
        const bool legacy=line=="image\tindex\texpected\tpredicted\titalic_expected\titalic_predicted";
        if(!modern&&!legacy)throw std::runtime_error("Unsupported failure report header");
        std::map<std::string,unsigned> pairs,fonts,sizes,styles;
        size_t total=0;
        while(std::getline(failures,line)){
            auto f=fields(line);if(f.size()!=(modern?7:6))throw std::runtime_error("Malformed failure row");
            auto m=meta.find(f[0]);if(m==meta.end())throw std::runtime_error("Missing image metadata: "+f[0]);
            if(!validation.erase({f[0],std::stoul(f[1])}))
                throw std::runtime_error("Failure not in validation split or duplicate failure");
            ++total;
            auto& rate=rates.at(m->second.font);
            if(f[modern?5:4]!=f[modern?6:5])++rate.italic_errors;
            const std::string expected=modern?f[3]:std::to_string(rs::normalize_codepoint(std::stoul(f[2])));
            const std::string predicted=modern?f[4]:std::to_string(rs::normalize_codepoint(std::stoul(f[3])));
            const std::string italic_expected=modern?f[5]:f[4];
            if(expected!=predicted){
                ++rate.errors;
                std::string pair=cp(expected)+" -> "+cp(predicted);
                ++pairs[pair];++fonts["font_id="+m->second.font+" "+pair];
                ++sizes["pixel_size="+m->second.size+" "+pair];
                ++styles["italic="+italic_expected+" emboldened="+m->second.bold+" "+pair];
            }
        }
        if(failures.bad())throw std::runtime_error("Error reading failure report");
        std::cout<<"Epoch "<<epoch<<": "<<total<<" validation glyphs with at least one error\n";
        std::vector<std::pair<std::string,Rate>> ranked(rates.begin(),rates.end());
        std::sort(ranked.begin(),ranked.end(),[](const auto& a,const auto& b){
            return uint64_t(a.second.errors)*b.second.count>uint64_t(b.second.errors)*a.second.count;
        });
        std::cout<<"\nPer-base-font validation error rates (includes italic variants)\n"
                 <<"font_id\tglyphs\tchar_errors\tchar_error_%\titalic_errors\titalic_error_%\n";
        for(const auto& p:ranked){
            const auto& v=p.second;
            std::cout<<p.first<<'\t'<<v.count<<'\t'<<v.errors<<'\t'
                     <<std::fixed<<std::setprecision(2)<<100.0*v.errors/v.count<<'\t'
                     <<v.italic_errors<<'\t'<<100.0*v.italic_errors/v.count<<'\n';
        }
        show("Character confusions",pairs);
        show("Confusions by font",fonts);
        show("Confusions by pixel size",sizes);
        show("Confusions by italic/emboldening",styles);
        return 0;
    }catch(const std::exception &e){std::cerr<<"rsdiag: "<<e.what()<<"\n";return 1;}
}
